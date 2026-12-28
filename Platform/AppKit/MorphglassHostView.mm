//
//  Created by ktiays on 2026/9/19.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#import "Platform/AppKit/include/MorphglassHostView.h"
#import <QuartzCore/CAMetalLayer.h>
#import <QuartzCore/CADisplayLink.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#import <os/log.h>
#include "Source/Application/Internal/GlobalState.h"
#include "Source/Application/Internal/LocalFile.h"
#include "Metal/LayerRenderer.h"
#include "Metal/RenderThread.h"
#include "Morphglass/Application/Application.h"
#include "Morphglass/Application/Pasteboard.h"
#include "Metal/RenderContext.h"
#include "Rendering/FrameMetrics.h"
#include "Platform/Apple/Accessibility/AccessibilityBridge.h"
#include "Platform/Apple/Presentation/FrameMetricsLog.h"
#include "Platform/Apple/Presentation/LayerOutput.h"
#include "Platform/Apple/Presentation/RenderThreadLayerOutput.h"
#include "Platform/Apple/Presentation/Signposts.h"
#include "Platform/Apple/Text/TextInputBridge.h"
#include "Platform/AppKit/Internal/TextInputClient.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace {

using morphglass::detail::FrameStatistics;
using morphglass::detail::installFrameMetricsHandler;
using morphglass::detail::LayerOutput;
using morphglass::detail::PresentationLog;
using morphglass::detail::RenderThreadLayerOutput;
using morphglass::detail::showsVideosApart;
using morphglass::detail::signpostLog;
using morphglass::detail::usesMinimumPresentationDuration;
using morphglass::detail::usesRenderThread;

void applyOpacityCullThreshold(lightmorph::metal::LayerRenderer &renderer) {
    if (const char *epsilon = getenv("MORPHGLASS_OPACITY_CULL_EPSILON")) {
        // Optional threshold override; the default exact-zero cull preserves spring tails
        // verbatim and only skips invisible layers.
        renderer.setOpacityCullThreshold(atof(epsilon));
    }
}

// Reads the Liquid Glass slider of macOS 27's settings, clear (0) to tinted (1), from AppKit's private
// NSGlassTintAmount default; no public API gives it. The default is missing on earlier systems.
void refreshGlassTintAmount() {
    using morphglass::detail::GlobalState;
    double amount = GlobalState::defaultGlassTintAmount;
    const id value = [NSUserDefaults.standardUserDefaults objectForKey:@"NSGlassTintAmount"];
    // A launch argument sets the default as a string.
    if ([value isKindOfClass:NSNumber.class] || [value isKindOfClass:NSString.class]) {
        amount = [value doubleValue];
    }
    if (!(amount >= 0 && amount <= 1)) {
        amount = GlobalState::defaultGlassTintAmount;
    }
    GlobalState::shared().setGlassTintAmount(amount);
}

// Follows the amount for every host view of the process: now, and when the app becomes active, as the
// slider may have moved in System Settings.
void installGlassTintBridge() {
    static dispatch_once_t once;
    dispatch_once(&once, ^{
      [NSNotificationCenter.defaultCenter addObserverForName:NSApplicationDidBecomeActiveNotification
                                                      object:nil
                                                       queue:NSOperationQueue.mainQueue
                                                  usingBlock:^(NSNotification *) {
                                                    refreshGlassTintAmount();
                                                  }];
      refreshGlassTintAmount();
    });
}

// A panel hangs from the window in use, as those of SwiftUI do.
void show(NSSavePanel *panel, void (^completion)(NSModalResponse)) {
    if (NSWindow *window = NSApp.keyWindow) {
        [panel beginSheetModalForWindow:window completionHandler:completion];
    } else {
        [panel beginWithCompletionHandler:completion];
    }
}

void openFiles(
    const morphglass::FilePicker::Options &options, morphglass::FilePicker::OpenCompletion completion
) {
    NSOpenPanel *panel = [NSOpenPanel openPanel];
    panel.allowsMultipleSelection = options.allowsMultipleSelection;
    NSMutableArray<UTType *> *types = [NSMutableArray array];
    for (const auto &extension : options.extensions) {
        if (UTType *type = [UTType typeWithFilenameExtension:@(extension.c_str()) ?: @""]) {
            [types addObject:type];
        }
    }
    // Without any, all files can be chosen.
    panel.allowedContentTypes = types;
    show(panel, ^(NSModalResponse response) {
      std::vector<morphglass::PickedFile> files;
      for (NSURL *url in response == NSModalResponseOK ? panel.URLs : @[]) {
          files.push_back(morphglass::detail::localFile(url.fileSystemRepresentation));
      }
      completion(std::move(files));
    });
}

void saveFile(
    const std::string &name, std::vector<uint8_t> contents, morphglass::FilePicker::SaveCompletion completion
) {
    NSSavePanel *panel = [NSSavePanel savePanel];
    panel.nameFieldStringValue = @(name.c_str()) ?: @"";
    show(panel, ^(NSModalResponse response) {
      completion(
          response == NSModalResponseOK && panel.URL &&
          morphglass::detail::writeLocalFile(panel.URL.fileSystemRepresentation, contents)
      );
    });
}

// The Mac's pasteboard, its panels, and what opens its addresses.
void connectToSystem() {
    static dispatch_once_t once;
    dispatch_once(&once, ^{
      morphglass::Application::setURLOpener([](const std::string &url) {
          NSURL *address = [NSURL URLWithString:@(url.c_str()) ?: @""];
          return address && [NSWorkspace.sharedWorkspace openURL:address];
      });
      morphglass::Pasteboard::general().setSystem(
          [](const std::string &text) {
              [NSPasteboard.generalPasteboard clearContents];
              [NSPasteboard.generalPasteboard setString:@(text.c_str()) ?: @""
                                                forType:NSPasteboardTypeString];
          },
          [](const morphglass::Pasteboard::Completion &completion) {
              NSString *text = [NSPasteboard.generalPasteboard stringForType:NSPasteboardTypeString];
              completion(text.UTF8String ?: "");
          },
          [] {
              return
                  [NSPasteboard.generalPasteboard availableTypeFromArray:@[ NSPasteboardTypeString ]] != nil;
          }
      );
      morphglass::FilePicker::setSystem(openFiles, saveFile);
    });
}

uint32_t modifiers(NSEventModifierFlags flags) {
    uint32_t result = 0;
    if (flags & NSEventModifierFlagShift) {
        result |= morphglass::Shift;
    }
    if (flags & NSEventModifierFlagControl) {
        result |= morphglass::ControlModifier;
    }
    if (flags & NSEventModifierFlagOption) {
        result |= morphglass::Option;
    }
    if (flags & NSEventModifierFlagCommand) {
        result |= morphglass::Command;
    }
    if (flags & NSEventModifierFlagCapsLock) {
        result |= morphglass::CapsLock;
    }
    return result;
}

// AppKit's gesture phase as the HID phase UIKit's scroll and transform events read: MayBegin (fingers rest
// on the trackpad), Began, Changed (and Stationary), Ended, Cancelled; None for an unphased event.
morphglass::InputPhase phase(NSEventPhase value) {
    if (value & NSEventPhaseCancelled) {
        return morphglass::InputPhase::Cancelled;
    }
    if (value & NSEventPhaseEnded) {
        return morphglass::InputPhase::Ended;
    }
    if (value & NSEventPhaseBegan) {
        return morphglass::InputPhase::Began;
    }
    if (value & NSEventPhaseMayBegin) {
        return morphglass::InputPhase::MayBegin;
    }
    if (value & (NSEventPhaseChanged | NSEventPhaseStationary)) {
        return morphglass::InputPhase::Changed;
    }
    return morphglass::InputPhase::None;
}

constexpr double pointsPerWheelLine = 10;

// Whether VoiceOver runs, which NSWorkspace tells to its observers.
NSString *const voiceOverKey = @"voiceOverEnabled";
int voiceOverContext = 0;

// An unphased scroll sequence (a mouse wheel, or an old device's precise deltas) ends once no scroll has
// come for this long, a Morphglass choice: AppKit reports no end for it, and UIKit's scroll events need one.
constexpr NSTimeInterval unphasedScrollPause = 0.12;

morphglass::Key keyForEvent(NSEvent *event) {
    switch (event.keyCode) {
        case 53:
            return morphglass::Key::Escape;
        case 36:
            return morphglass::Key::Return;
        case 49:
            return morphglass::Key::Space;
        case 48:
            return morphglass::Key::Tab;
        case 123:
            return morphglass::Key::Left;
        case 124:
            return morphglass::Key::Right;
        case 125:
            return morphglass::Key::Down;
        case 126:
            return morphglass::Key::Up;
        case 51:
            return morphglass::Key::Delete;
        case 117:
            return morphglass::Key::ForwardDelete;
        case 115:
            return morphglass::Key::Home;
        case 119:
            return morphglass::Key::End;
        default:
            return morphglass::Key::Unknown;
    }
}

} // namespace

@interface MorphglassDisplayLinkTarget : NSObject
@property(nonatomic, weak) MorphglassHostView *view;
- (void)displayLinkDidFire:(CADisplayLink *)link;
@end

@interface MorphglassHostView () <NSUserInterfaceValidations>
- (void)displayLinkDidFire:(CADisplayLink *)link;
- (void)_frameDidComplete;
- (void)_drawableDidBecomeReady;
- (void)_wakeDisplayLink;
- (void)_setDisplayLinkPaused:(BOOL)paused;
- (void)_trimIdleResources;
- (void)_updateFrameRatePreference;
- (BOOL)_needsRedraw;
- (void)_updateRenderThreadSuspension;
@end

@implementation MorphglassDisplayLinkTarget

- (void)displayLinkDidFire:(CADisplayLink *)link {
    [self.view displayLinkDidFire:link];
}

@end

@implementation MorphglassHostView {
    id<MTLDevice> _device;
    std::shared_ptr<morphglass::View> _root;
    std::shared_ptr<morphglass::WindowScene> _windowScene;
    std::shared_ptr<morphglass::Window> _contentWindow;
    std::shared_ptr<morphglass::EventDispatcher> _dispatcher;
    std::unique_ptr<lightmorph::metal::LayerRenderer> _renderer;
    std::shared_ptr<LayerOutput> _output;
    // Set instead of the renderer and its output under MORPHGLASS_RENDER_THREAD=1.
    std::unique_ptr<lightmorph::metal::RenderThread> _renderThread;
    std::shared_ptr<RenderThreadLayerOutput> _threadOutput;
    std::shared_ptr<FrameStatistics> _statistics;
    std::shared_ptr<PresentationLog> _presentationLog;
    CADisplayLink *_displayLink;
    dispatch_source_t _memoryPressure;
    NSTrackingArea *_trackingArea;
    uint64_t _nextPointer;
    uint64_t _mousePointer;
    uint32_t _buttons;
    // Whether the mouse press in progress is delivered as a touch (Morphglass design).
    BOOL _mouseSimulatesTouch;
    BOOL _cancelsInputOnDeactivation;
    BOOL _prefersMaximumRefreshRate;
    double _fixedFrameInterval;
    std::shared_ptr<double> _fixedClock;
    // Counts the waits for a timer, so that only the last one wakes the display link.
    uint64_t _timerWake;
    // The unphased scroll sequence in progress, whose end the pause timer sends.
    BOOL _unphasedScrolling;
    morphglass::ScrollFrame _lastUnphasedScroll;
    // Whether fingers rest on the trackpad in a phased scroll (MayBegin, Began or Changed), which tracks the
    // pointer as a pressed button does.
    BOOL _scrollTracking;
    BOOL _drawsPointer;
    MorphglassTextInputClient *_textInput;
    std::shared_ptr<morphglass::detail::AccessibilityBridge> _accessibility;
}

- (instancetype)initWithFrame:(NSRect)frame rootView:(std::shared_ptr<morphglass::View>)root {
    return [self _initWithFrame:frame rootView:std::move(root) rootViewController:nullptr];
}

- (instancetype)initWithFrame:(NSRect)frame
           rootViewController:(std::shared_ptr<morphglass::ViewController>)controller {
    return [self _initWithFrame:frame rootView:nullptr rootViewController:std::move(controller)];
}

- (instancetype)_initWithFrame:(NSRect)frame
                      rootView:(std::shared_ptr<morphglass::View>)root
            rootViewController:(std::shared_ptr<morphglass::ViewController>)controller {
    self = [super initWithFrame:frame];
    if (self) {
        _cancelsInputOnDeactivation = YES;
        _windowScene = std::make_shared<morphglass::WindowScene>();
        _textInput = [[MorphglassTextInputClient alloc] initWithView:self scene:_windowScene];
        connectToSystem();
        _accessibility = std::make_shared<morphglass::detail::AccessibilityBridge>(self, _windowScene);
        _windowScene->setAccessibilityAnnouncementHandler(
            [accessibility = std::weak_ptr(_accessibility)](const std::string &announcement) {
                if (const auto bridge = accessibility.lock()) {
                    bridge->announce(announcement);
                }
            }
        );
        // The host's layer is opaque: what no window covers shows black, and backdrops capture that
        // black (see the UIKit host).
        _windowScene->layer()->setBackgroundColor({0, 0, 0, 1});
        // Event handling measures time with the clock touches and display links share.
        _windowScene->setMediaTimeSource([] { return CACurrentMediaTime(); });
        // The scene's content asks for the drawn pointer (WindowScene::setPrefersDrawnPointer); the mouse
        // always hovers, so the view draws it whenever asked.
        __weak MorphglassHostView *pointerOwner = self;
        _windowScene->setDrawnPointerRequestHandler([pointerOwner](bool prefers) {
            pointerOwner.drawsPointer = prefers;
        });
        if (const char *interval = getenv("MORPHGLASS_FIXED_FRAME_INTERVAL")) {
            // Measurement only: each display link tick advances the clock by this many seconds
            // whenever it fires, so a playback's states depend on the tick count alone and two
            // runs render the same frames (compared with LIGHTMORPH_FRAME_DIGEST=1). Animations run
            // slower than real time when ticks are missed.
            _fixedFrameInterval = atof(interval);
        }
        if (_fixedFrameInterval > 0) {
            // A common epoch also keeps animation-time subtraction identical across runs.
            _fixedClock = std::make_shared<double>(1.0);
            _windowScene->setMediaTimeSource([clock = _fixedClock] { return *clock; });
        }
        installGlassTintBridge();
        _contentWindow = std::make_shared<morphglass::Window>();
        if (controller) {
            _contentWindow->setRootViewController(controller);
            _root = controller->view();
        } else {
            _root = std::move(root);
            _contentWindow->addSubview(_root);
        }
        _windowScene->addWindow(_contentWindow);
        [self _updateTraitCollection];
        _contentWindow->makeKeyAndVisible();
        _dispatcher = _contentWindow->eventDispatcher();
        id<MTLDevice> device = MTLCreateSystemDefaultDevice();
        if (!device) {
            return nil;
        }
        _device = device;
        self.wantsLayer = YES;
        auto layer = [self.layer isKindOfClass:CAMetalLayer.class] ? (CAMetalLayer *)self.layer : nil;
        layer.device = device;
        // Springs run at 60 Hz by default; the panel maximum costs proportionally more CPU and
        // GPU for the same trajectory end states. MORPHGLASS_MAX_REFRESH=1 restores the maximum.
        _prefersMaximumRefreshRate = getenv("MORPHGLASS_MAX_REFRESH") != nullptr;
        if (getenv("MORPHGLASS_FRAME_STATS")) {
            _statistics = std::make_shared<FrameStatistics>();
            _statistics->device = device;
        }
        __weak MorphglassHostView *weakSelf = self;
        if (usesRenderThread()) {
            _threadOutput = std::make_shared<RenderThreadLayerOutput>(layer, _statistics);
            auto output = std::static_pointer_cast<lightmorph::metal::RenderOutput>(_threadOutput);
            auto samples = _statistics ? _statistics->completedFrames : nullptr;
            _renderThread = std::make_unique<lightmorph::metal::RenderThread>(
                device, [output, samples](lightmorph::metal::LayerRenderer &renderer) {
                    applyOpacityCullThreshold(renderer);
                    installFrameMetricsHandler(renderer, samples, false);
                    renderer.setOutput(output);
                }
            );
            if (PresentationLog::isEnabled()) {
                _presentationLog = std::make_shared<PresentationLog>();
            }
            lightmorph::metal::RenderThread *thread = _renderThread.get();
            const auto drawnCommitVersion = [thread] { return thread->appliedCommitVersion(); };
            _threadOutput->setWaker(_renderThread->waker());
            if (_presentationLog) {
                _threadOutput->setPresentationLog(_presentationLog, drawnCommitVersion);
            }
            _renderThread->setCommitRequestHandler([weakSelf] {
                MorphglassHostView *view = weakSelf;
                if (view) {
                    view.needsDisplay = YES;
                    [view _wakeDisplayLink];
                }
            });
            _renderThread->setNotificationHandler([weakSelf] {
                // Render thread: the preparation states it found reach the model on the main thread.
                dispatch_async(dispatch_get_main_queue(), ^{
                  MorphglassHostView *view = weakSelf;
                  if (view && view->_renderThread) {
                      view->_renderThread->processNotifications();
                  }
                });
            });
            _renderThread->setLayer(_windowScene->layer());
        } else {
            _renderer = std::make_unique<lightmorph::metal::LayerRenderer>(device);
            _output = std::make_shared<LayerOutput>(layer);
            if (_statistics) {
                _output->setStatistics(_statistics);
            }
            if (PresentationLog::isEnabled()) {
                _presentationLog = std::make_shared<PresentationLog>();
                _output->setPresentationLog(_presentationLog);
            }
            applyOpacityCullThreshold(*_renderer);
            installFrameMetricsHandler(
                *_renderer, _statistics ? _statistics->completedFrames : nullptr, false
            );
            _renderer->setOutput(_output);
            if (showsVideosApart()) {
                // Nothing tells the layer's colors: the display takes them as its own.
                _output->showVideosApart(*_renderer, [weakSelf] {
                    return weakSelf.window.screen.colorSpace.CGColorSpace;
                });
            }
            _renderer->setLayer(_windowScene->layer());
            _renderer->setRedrawHandler([weakSelf] {
                // The host display callback advances animations independently of invalidation.
                MorphglassHostView *view = weakSelf;
                if (view) {
                    view.needsDisplay = YES;
                    [view _wakeDisplayLink];
                }
            });
            _renderer->setFrameCompletionHandler([weakSelf] {
                // Arbitrary thread: the renderer's state is only touched on the main thread.
                dispatch_async(dispatch_get_main_queue(), ^{
                  MorphglassHostView *view = weakSelf;
                  if (view) {
                      [view _frameDidComplete];
                  }
                });
            });
        }
        [NSNotificationCenter.defaultCenter addObserver:self
                                               selector:@selector(_cancelForNotification:)
                                                   name:NSApplicationDidResignActiveNotification
                                                 object:nil];
        NSWorkspace *workspace = NSWorkspace.sharedWorkspace;
        [workspace.notificationCenter addObserver:self
                                         selector:@selector(_updateTraitCollection)
                                             name:NSWorkspaceAccessibilityDisplayOptionsDidChangeNotification
                                           object:nil];
        [workspace addObserver:self forKeyPath:voiceOverKey options:0 context:&voiceOverContext];
        // Under memory pressure the renderer drops its transient pool, raster cache and decoded
        // image textures between frames and redraws from the model.
        _memoryPressure = dispatch_source_create(
            DISPATCH_SOURCE_TYPE_MEMORYPRESSURE,
            0,
            DISPATCH_MEMORYPRESSURE_WARN | DISPATCH_MEMORYPRESSURE_CRITICAL,
            dispatch_get_main_queue()
        );
        dispatch_source_set_event_handler(_memoryPressure, ^{
          MorphglassHostView *view = weakSelf;
          if (view) {
              os_signpost_event_emit(
                  signpostLog(),
                  OS_SIGNPOST_ID_EXCLUSIVE,
                  "Memory Warning",
                  "footprint=%llu",
                  (unsigned long long)FrameStatistics::physicalFootprint()
              );
              [view releaseTransientResources];
          }
        });
        dispatch_resume(_memoryPressure);
        [self _updateSize];
    }
    return self;
}

- (void)_trimIdleResources {
    if (_renderThread) {
        _renderThread->perform([](lightmorph::metal::LayerRenderer &renderer) {
            renderer.trimIdleResources();
        });
    } else if (_renderer) {
        _renderer->trimIdleResources();
    }
}

- (void)releaseTransientResources {
    if (_renderThread) {
        _renderThread->perform([](lightmorph::metal::LayerRenderer &renderer) {
            renderer.releaseTransientResources();
        });
        return;
    }
    if (!_renderer) {
        return;
    }
    _renderer->releaseTransientResources();
    [self _wakeDisplayLink];
}

// Whether a frame is due: in render-thread mode, whether the model changed since the last commit.
- (BOOL)_needsRedraw {
    if (_renderThread) {
        return _renderThread->needsCommit();
    }
    return _renderer && _renderer->needsRedraw();
}

// A render thread encodes nothing while the view is hidden or has no window; it still applies
// commits and completes its frames.
- (void)_updateRenderThreadSuspension {
    if (!_renderThread) {
        return;
    }
    const BOOL visible = self.window && !self.hiddenOrHasHiddenAncestor;
    _renderThread->setSuspended(!visible);
    if (!visible) {
        _threadOutput->discard();
    }
}

- (CALayer *)makeBackingLayer {
    CAMetalLayer *layer = [CAMetalLayer layer];
    layer.pixelFormat = MTLPixelFormatBGRA8Unorm;
    // Keep framebufferOnly enabled by default so Apple GPUs retain framebuffer-only optimizations;
    // set MORPHGLASS_SAMPLEABLE_DRAWABLE=1 to let backdrops sample the drawable directly.
    layer.framebufferOnly = getenv("MORPHGLASS_SAMPLEABLE_DRAWABLE") == nullptr;
    layer.opaque = YES;
    layer.presentsWithTransaction = NO;
    return layer;
}

- (BOOL)isFlipped {
    return YES;
}

- (BOOL)acceptsFirstResponder {
    return YES;
}

- (BOOL)acceptsFirstMouse:(NSEvent *)event {
    return YES;
}

- (BOOL)wantsUpdateLayer {
    return YES;
}

- (void)updateLayer {
    [self renderIfNeeded];
}

- (std::shared_ptr<morphglass::View>)rootView {
    return _root;
}

- (id<MTLDevice>)device {
    return _device;
}

- (std::shared_ptr<morphglass::WindowScene>)windowScene {
    return _windowScene;
}

- (std::shared_ptr<morphglass::Window>)contentWindow {
    return _contentWindow;
}

- (std::shared_ptr<morphglass::EventDispatcher>)eventDispatcher {
    return _dispatcher;
}

- (NSUInteger)presentedFrameCount {
    if (_threadOutput) {
        return _threadOutput->presentedFrames();
    }
    return _output ? _output->presentedFrames_ : 0;
}

- (void)viewWillMoveToWindow:(NSWindow *)window {
    [self cancelInput];
    if (_output) {
        _output->discard();
    }
    if (_renderThread && !window) {
        _renderThread->setSuspended(true);
        _threadOutput->discard();
    }
    [_displayLink invalidate];
    _displayLink = nil;
    if (_presentationLog) {
        _presentationLog->closeInterval();
    }
    if (self.window) {
        for (NSNotificationName name in
             @[ NSWindowDidResignKeyNotification, NSWindowDidBecomeKeyNotification ]) {
            [NSNotificationCenter.defaultCenter removeObserver:self name:name object:self.window];
        }
    }
    [super viewWillMoveToWindow:window];
}

- (void)viewDidMoveToWindow {
    [super viewDidMoveToWindow];
    if (self.window) {
        self.window.acceptsMouseMovedEvents = YES;
        [NSNotificationCenter.defaultCenter addObserver:self
                                               selector:@selector(_cancelForNotification:)
                                                   name:NSWindowDidResignKeyNotification
                                                 object:self.window];
        [NSNotificationCenter.defaultCenter addObserver:self
                                               selector:@selector(_wakeDisplayLink)
                                                   name:NSWindowDidBecomeKeyNotification
                                                 object:self.window];
        MorphglassDisplayLinkTarget *target = [MorphglassDisplayLinkTarget new];
        target.view = self;
        _displayLink = [self displayLinkWithTarget:target selector:@selector(displayLinkDidFire:)];
        [self _updateFrameRatePreference];
        [_displayLink addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
        if (_presentationLog) {
            _presentationLog->openInterval();
        }
        [self _updateSize];
    }
    [_textInput update];
    [self _updateRenderThreadSuspension];
}

- (void)viewDidHide {
    [super viewDidHide];
    if (_output) {
        _output->discard();
    }
    [self _updateRenderThreadSuspension];
}

- (void)viewDidUnhide {
    [super viewDidUnhide];
    [self _updateRenderThreadSuspension];
    [self _wakeDisplayLink];
}

- (void)dealloc {
    if (_memoryPressure) {
        dispatch_source_cancel(_memoryPressure);
    }
    [_displayLink invalidate];
    [NSNotificationCenter.defaultCenter removeObserver:self];
    [NSWorkspace.sharedWorkspace.notificationCenter removeObserver:self];
    [NSWorkspace.sharedWorkspace removeObserver:self forKeyPath:voiceOverKey context:&voiceOverContext];
    // Waits for the render thread to finish its frame, drain the frames in flight and destroy
    // its renderer.
    _renderThread.reset();
    if (_threadOutput) {
        _threadOutput->discard();
    }
    if (_renderer) {
        _renderer->setFrameCompletionHandler({});
        _renderer->setRedrawHandler({});
        _renderer->setOutput(nullptr);
    }
    if (_output) {
        _output->discard();
    }
}

- (void)_frameDidComplete {
    if (!_renderer) {
        return;
    }
    // Outcomes are applied even while hidden or idle; only rendering depends on visibility.
    _renderer->processCompletedFrames();
    if (_renderer->needsRedraw()) {
        [self _wakeDisplayLink];
        [self renderIfNeeded];
    }
}

// The link runs only while something can change: it pauses after a tick that finds no pending
// redraw and no pending update, and every source of change wakes it again.
- (void)_wakeDisplayLink {
    if (_displayLink.paused) {
        [self _setDisplayLinkPaused:NO];
    }
}

// Whether something changes with every frame. A fixed clock only moves with the frames, so its timers need
// them.
- (BOOL)_updatesEveryFrame {
    return _fixedClock ? _windowScene->hasPendingUpdates() : _windowScene->hasPendingUpdatesBesidesTimers();
}

// While only a timer is due, the paused display link sleeps until then. When nothing has moved for a while,
// what the last animation needed goes back to the system.
- (void)_wakeForTimer {
    const uint64_t wake = ++_timerWake;
    const auto date = _windowScene->pendingTimerDate();
    constexpr double settlingTime = 2;
    const double delay = date ? std::max(0.0, *date - CACurrentMediaTime()) : settlingTime;
    __weak MorphglassHostView *weakSelf = self;
    dispatch_after(
        dispatch_time(DISPATCH_TIME_NOW, static_cast<int64_t>(delay * NSEC_PER_SEC)),
        dispatch_get_main_queue(),
        ^{
          MorphglassHostView *view = weakSelf;
          // A later pause waits for a timer of its own.
          if (!view || view->_timerWake != wake) {
              return;
          }
          if (date) {
              [view _wakeDisplayLink];
          } else if (view->_displayLink.paused) {
              [view _trimIdleResources];
          }
        }
    );
}

// Every pause and resume goes through here so the presentation log's update-required intervals
// follow the host's state, including while the main thread is blocked and no tick arrives.
- (void)_setDisplayLinkPaused:(BOOL)paused {
    _displayLink.paused = paused;
    if (!_presentationLog) {
        return;
    }
    if (paused) {
        _presentationLog->closeInterval();
    } else {
        _presentationLog->openInterval();
    }
}

- (BOOL)isDisplayLinkPaused {
    return _displayLink == nil || _displayLink.paused;
}

- (void)_updateFrameRatePreference {
    if (!_displayLink || !self.window) {
        return;
    }
    const float maximum = std::max<NSInteger>(1, self.window.screen.maximumFramesPerSecond);
    if (_windowScene) {
        _windowScene->setMaximumFramesPerSecond(static_cast<int>(maximum));
    }
    // Pointer tracking (a pressed button, or fingers scrolling on the trackpad) keeps the panel maximum so
    // drags stay latency-free and the content follows every trackpad event; animations that run on their
    // own prefer 60 Hz unless the host asked for the maximum.
    const bool tracking = _buttons || _scrollTracking;
    const float preferred = (_prefersMaximumRefreshRate || tracking) ? maximum : std::min<float>(60, maximum);
    if (_presentationLog) {
        using Preference = PresentationLog::RefreshPreference;
        _presentationLog->setRefreshPreference(
            tracking ? Preference::pointer
                     : (_prefersMaximumRefreshRate ? Preference::maximum : Preference::spring60),
            preferred
        );
    }
    if (usesMinimumPresentationDuration()) {
        // One refresh of the preferred rate between presented drawables (a measurement switch).
        const double minimumDuration = 1.0 / preferred;
        if (_output) {
            _output->setMinimumPresentationDuration(minimumDuration);
        }
        if (_threadOutput) {
            _threadOutput->setMinimumPresentationDuration(minimumDuration);
        }
    }
    const CAFrameRateRange range =
        CAFrameRateRangeMake(std::min<float>(preferred, maximum), maximum, preferred);
    if (_displayLink.preferredFrameRateRange.minimum != range.minimum ||
        _displayLink.preferredFrameRateRange.maximum != range.maximum ||
        _displayLink.preferredFrameRateRange.preferred != range.preferred) {
        _displayLink.preferredFrameRateRange = range;
    }
}

// The drawable arrived. Render now if a frame is due, keep it for the next tick while updates are
// still pending, and release it otherwise so the layer's pool is not starved while idle.
- (void)_drawableDidBecomeReady {
    if (!_renderer || !_output) {
        return;
    }
    if (!self.window || self.hiddenOrHasHiddenAncestor) {
        _output->discard();
        return;
    }
    if (_renderer->needsRedraw() && _renderer->canSubmitFrame()) {
        [self renderIfNeeded];
        return;
    }
    if ([self _updatesEveryFrame]) {
        return;
    }
    _output->discard();
}

- (void)_cancelForNotification:(NSNotification *)notification {
    [_textInput update];
    if (_cancelsInputOnDeactivation) {
        [self cancelInput];
    }
}

- (BOOL)cancelsInputOnDeactivation {
    return _cancelsInputOnDeactivation;
}

- (void)setCancelsInputOnDeactivation:(BOOL)cancels {
    _cancelsInputOnDeactivation = cancels;
}

- (void)cancelInput {
    _buttons = 0;
    _scrollTracking = NO;
    if (_windowScene) {
        _windowScene->cancelAllPointers();
    }
}

- (BOOL)resignFirstResponder {
    [self cancelInput];
    [self _wakeDisplayLink];
    return [super resignFirstResponder];
}

- (void)setFrameSize:(NSSize)size {
    [super setFrameSize:size];
    [self _updateSize];
}

- (void)viewDidChangeBackingProperties {
    [super viewDidChangeBackingProperties];
    [self _updateSize];
}

- (void)viewDidChangeEffectiveAppearance {
    [super viewDidChangeEffectiveAppearance];
    [self _updateTraitCollection];
}

- (void)observeValueForKeyPath:(NSString *)keyPath
                      ofObject:(id)object
                        change:(NSDictionary<NSKeyValueChangeKey, id> *)change
                       context:(void *)context {
    if (context == &voiceOverContext) {
        __weak MorphglassHostView *weakSelf = self;
        dispatch_async(dispatch_get_main_queue(), ^{
          [weakSelf _updateTraitCollection];
        });
    } else {
        [super observeValueForKeyPath:keyPath ofObject:object change:change context:context];
    }
}

// MARK: Accessibility

- (NSArray *)accessibilityChildren {
    return _accessibility ? _accessibility->elements() : [super accessibilityChildren];
}

- (id)accessibilityFocusedUIElement {
    return (_accessibility ? _accessibility->focusedElement() : nil) ?: [super accessibilityFocusedUIElement];
}

- (id)accessibilityHitTest:(NSPoint)point {
    if (!_accessibility || !self.window) {
        return [super accessibilityHitTest:point];
    }
    const NSPoint place = [self convertPoint:[self.window convertPointFromScreen:point] fromView:nil];
    return _accessibility->elementAt({place.x, place.y}) ?: [super accessibilityHitTest:point];
}

// The scene's traits follow the view's effective appearance, which includes the increased
// contrast setting, and its window's backing scale.
- (void)_updateTraitCollection {
    if (!_windowScene) {
        return;
    }
    NSAppearanceName name = [self.effectiveAppearance bestMatchFromAppearancesWithNames:@[
        NSAppearanceNameAqua,
        NSAppearanceNameDarkAqua,
        NSAppearanceNameAccessibilityHighContrastAqua,
        NSAppearanceNameAccessibilityHighContrastDarkAqua
    ]];
    const BOOL dark = [name isEqualToString:NSAppearanceNameDarkAqua] ||
                      [name isEqualToString:NSAppearanceNameAccessibilityHighContrastDarkAqua];
    const BOOL highContrast = [name isEqualToString:NSAppearanceNameAccessibilityHighContrastAqua] ||
                              [name isEqualToString:NSAppearanceNameAccessibilityHighContrastDarkAqua];
    const double scale = self.window.backingScaleFactor ?: NSScreen.mainScreen.backingScaleFactor;
    morphglass::TraitCollection traits;
    traits.userInterfaceStyle =
        dark ? morphglass::UserInterfaceStyle::Dark : morphglass::UserInterfaceStyle::Light;
    traits.userInterfaceLevel = morphglass::UserInterfaceLevel::Base;
    traits.accessibilityContrast =
        highContrast ? morphglass::AccessibilityContrast::High : morphglass::AccessibilityContrast::Normal;
    traits.displayScale = scale > 0 ? scale : 1;
    // A Mac window is regular in both dimensions and has no Dynamic Type setting.
    traits.horizontalSizeClass = morphglass::UserInterfaceSizeClass::Regular;
    traits.verticalSizeClass = morphglass::UserInterfaceSizeClass::Regular;
    traits.userInterfaceIdiom = morphglass::UserInterfaceIdiom::Mac;
    traits.preferredContentSizeCategory = morphglass::ContentSizeCategory::Large;
    traits.legibilityWeight = morphglass::LegibilityWeight::Regular;
    traits.accessibilityVoiceOverEnabled = NSWorkspace.sharedWorkspace.voiceOverEnabled;
    traits.accessibilityReduceMotion = NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceMotion;
    traits.accessibilityReduceTransparency =
        NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceTransparency;
    traits.layoutDirection = self.userInterfaceLayoutDirection == NSUserInterfaceLayoutDirectionRightToLeft
                                 ? morphglass::TraitEnvironmentLayoutDirection::RightToLeft
                                 : morphglass::TraitEnvironmentLayoutDirection::LeftToRight;
    try {
        // Morphglass's application-wide direction is NSApp's, as UIKit's is UIApplication's. This host's
        // scene stands for UIKit's most active window scene, the base fallback environment: views created
        // outside a window start with its traits.
        morphglass::Application::setUserInterfaceLayoutDirection(
            NSApp.userInterfaceLayoutDirection == NSUserInterfaceLayoutDirectionRightToLeft
                ? morphglass::UserInterfaceLayoutDirection::RightToLeft
                : morphglass::UserInterfaceLayoutDirection::LeftToRight
        );
        morphglass::Application::setBaseFallbackTraitCollection(traits);
        _windowScene->setTraitCollection(traits);
    } catch (const std::exception &error) {
        os_log_error(OS_LOG_DEFAULT, "Morphglass trait update failed: %{public}s", error.what());
        return;
    }
    if (_renderer || _renderThread) {
        [self _wakeDisplayLink];
    }
}

- (void)_updateSize {
    if ((!_renderer && !_renderThread) || !_root) {
        return;
    }
    [self _updateTraitCollection];
    const double scale = self.window.backingScaleFactor ?: NSScreen.mainScreen.backingScaleFactor;
    self.layer.contentsScale = scale > 0 ? scale : 1;
    const double renderScale = self.layer.contentsScale;
    if (_renderThread) {
        _renderThread->perform([renderScale](lightmorph::metal::LayerRenderer &renderer) {
            renderer.setRenderScale(renderScale);
        });
    } else {
        _renderer->setRenderScale(renderScale);
    }
    const lightmorph::Rect bounds{
        0, 0, std::max(0.0, self.bounds.size.width), std::max(0.0, self.bounds.size.height)
    };
    _root->setFrame(bounds);
    _contentWindow->setFrame(bounds);
    _windowScene->setBounds(bounds);
    if (_renderer) {
        _renderer->setNeedsRedraw();
    }
    [self _wakeDisplayLink];
}

- (void)displayLinkDidFire:(CADisplayLink *)link {
    if (!self.window || self.hiddenOrHasHiddenAncestor) {
        return;
    }
    [self _updateFrameRatePreference];
    os_signpost_interval_begin(
        signpostLog(),
        OS_SIGNPOST_ID_EXCLUSIVE,
        "Tick",
        "timestamp=%.6f target=%.6f buttons=%u",
        link.timestamp,
        link.targetTimestamp,
        (unsigned)_buttons
    );
    const double tickStart = _statistics ? CACurrentMediaTime() : 0;
    if (_statistics) {
        ++_statistics->ticks;
        if (_statistics->lastTickEnd > 0) {
            _statistics->maxGapSeconds =
                std::max(_statistics->maxGapSeconds, tickStart - _statistics->lastTickEnd);
        }
    }
    if (_renderThread) {
        _renderThread->processNotifications();
    } else {
        _renderer->processCompletedFrames();
    }
    if (_presentationLog) {
        _presentationLog->beginUpdate(
            PresentationLog::UpdateKind::tick,
            link.timestamp,
            link.targetTimestamp,
            [self _needsRedraw] || [self _updatesEveryFrame]
        );
    }
    try {
        os_signpost_interval_begin(signpostLog(), OS_SIGNPOST_ID_EXCLUSIVE, "Update");
        if (_fixedClock) {
            *_fixedClock += _fixedFrameInterval;
            _windowScene->update(morphglass::UpdateInfo{*_fixedClock, *_fixedClock + _fixedFrameInterval});
        } else {
            _windowScene->update(morphglass::UpdateInfo{link.timestamp, link.targetTimestamp});
        }
        [_textInput update];
        os_signpost_interval_end(signpostLog(), OS_SIGNPOST_ID_EXCLUSIVE, "Update");
        if (_statistics) {
            _statistics->updateSeconds += CACurrentMediaTime() - tickStart;
        }
        [self renderIfNeeded];
    } catch (const std::exception &error) {
        os_log_error(OS_LOG_DEFAULT, "Morphglass display update failed: %{public}s", error.what());
    }
    // Nothing pending and nothing requested: stop ticking until an event, a redraw request, a
    // frame completion or a resize wakes the link. Frames in flight complete through their own
    // callback.
    if (![self _needsRedraw] && ![self _updatesEveryFrame]) {
        [self _setDisplayLinkPaused:YES];
        [self _wakeForTimer];
        if (_threadOutput) {
            _threadOutput->releaseHeldDrawable();
        }
        if (_statistics) {
            ++_statistics->pausedTicks;
        }
    }
    if (_statistics) {
        const double tickEnd = CACurrentMediaTime();
        const double duration = tickEnd - tickStart;
        _statistics->maxTickSeconds = std::max(_statistics->maxTickSeconds, duration);
        if (duration > 0.033) {
            ++_statistics->ticksOver33;
        }
        _statistics->lastTickEnd = tickEnd;
        _statistics->flushIfDue(tickEnd);
    }
    os_signpost_interval_end(signpostLog(), OS_SIGNPOST_ID_EXCLUSIVE, "Tick");
}

- (void)renderIfNeeded {
    if ((!_renderer && !_renderThread) || !self.window || self.hiddenOrHasHiddenAncestor ||
        NSIsEmptyRect(self.bounds)) {
        return;
    }
    // Input callbacks and asynchronous drawable delivery can render between display-link
    // updates. Complete deferred layout before inspecting invalidation or submitting layers.
    os_signpost_interval_begin(signpostLog(), OS_SIGNPOST_ID_EXCLUSIVE, "Layout");
    try {
        const auto windows = _windowScene->windows();
        for (const auto &window : windows) {
            if (window->windowScene() == _windowScene) {
                window->layoutIfNeeded();
            }
        }
    } catch (const std::exception &error) {
        os_signpost_interval_end(signpostLog(), OS_SIGNPOST_ID_EXCLUSIVE, "Layout");
        os_log_error(OS_LOG_DEFAULT, "Morphglass layout failed: %{public}s", error.what());
        return;
    }
    os_signpost_interval_end(signpostLog(), OS_SIGNPOST_ID_EXCLUSIVE, "Layout");
    _accessibility->update();
    if (_renderThread) {
        // The render thread draws; this thread only posts what changed. `renderMs` is the time
        // spent building the commit.
        if (!_renderThread->needsCommit()) {
            if (_statistics) {
                ++_statistics->skippedNoRedraw;
            }
            if (_presentationLog) {
                _presentationLog->skip(PresentationLog::SkipReason::noRedraw);
            }
            return;
        }
        const double commitStart = _statistics ? CACurrentMediaTime() : 0;
        os_signpost_interval_begin(signpostLog(), OS_SIGNPOST_ID_EXCLUSIVE, "Commit");
        uint64_t version = 0;
        try {
            version = _renderThread->commitIfNeeded();
            if (_presentationLog) {
                _presentationLog->noteCommit(version);
            }
        } catch (const std::exception &error) {
            os_log_error(OS_LOG_DEFAULT, "Morphglass commit failed: %{public}s", error.what());
        }
        os_signpost_interval_end(signpostLog(), OS_SIGNPOST_ID_EXCLUSIVE, "Commit", "version=%llu", version);
        if (_statistics) {
            _statistics->renderSeconds += CACurrentMediaTime() - commitStart;
        }
        return;
    }
    if (!_renderer->needsRedraw()) {
        if (_statistics) {
            ++_statistics->skippedNoRedraw;
        }
        if (_presentationLog) {
            _presentationLog->skip(PresentationLog::SkipReason::noRedraw);
        }
        if (![self _updatesEveryFrame]) {
            // A drawable kept for an animation that ended goes back to the pool.
            _output->discard();
        }
        return;
    }
    if (!_renderer->canSubmitFrame()) {
        // Frames in flight are at the limit: do not acquire a drawable that would wait for a slot.
        os_signpost_event_emit(signpostLog(), OS_SIGNPOST_ID_EXCLUSIVE, "Frame Deferred", "reason=inFlight");
        if (_statistics) {
            ++_statistics->deferredInFlight;
        }
        if (_presentationLog) {
            _presentationLog->skip(PresentationLog::SkipReason::inFlight);
        }
        return;
    }
    const auto size = _windowScene->layer()->bounds().size;
    const CGSize pixels = CGSizeMake(
        std::ceil(size.width * self.layer.contentsScale), std::ceil(size.height * self.layer.contentsScale)
    );
    __weak MorphglassHostView *weakSelf = self;
    const auto ready = [weakSelf] {
        MorphglassHostView *view = weakSelf;
        if (view) {
            [view _drawableDidBecomeReady];
        }
    };
    if (!_output->prepare(pixels, ready)) {
        os_signpost_event_emit(
            signpostLog(), OS_SIGNPOST_ID_EXCLUSIVE, "Frame Deferred", "reason=noDrawable"
        );
        if (_statistics) {
            ++_statistics->deferredNoDrawable;
        }
        if (_presentationLog) {
            _presentationLog->skip(PresentationLog::SkipReason::noDrawable);
        }
        return;
    }
    const double renderStart = _statistics ? CACurrentMediaTime() : 0;
    os_signpost_interval_begin(signpostLog(), OS_SIGNPOST_ID_EXCLUSIVE, "Render");
    try {
        _renderer->renderIfNeeded();
    } catch (const std::exception &error) {
        os_log_error(OS_LOG_DEFAULT, "Morphglass frame failed: %{public}s", error.what());
    }
    os_signpost_interval_end(signpostLog(), OS_SIGNPOST_ID_EXCLUSIVE, "Render");
    if (_statistics) {
        _statistics->renderSeconds += CACurrentMediaTime() - renderStart;
    }
    // Request the next drawable while an animation continues so the next tick finds it ready.
    if ([self _updatesEveryFrame] && _renderer->canSubmitFrame()) {
        _output->prepare(pixels, ready);
    }
}

// Morphglass design: while Morphglass draws the pointer (WindowScene::setDrawsPointer), the view's cursor
// rectangle shows an invisible cursor, so the system cursor is hidden over the view and only the drawn
// pointer shows. Cursor rectangles keep the cursor hidden however the mouse moves, which +[NSCursor
// setHiddenUntilMouseMoves:] does not.
+ (NSCursor *)_invisibleCursor {
    static NSCursor *cursor = [] {
        NSImage *image = [[NSImage alloc] initWithSize:NSMakeSize(1, 1)];
        [image lockFocus];
        [NSColor.clearColor set];
        NSRectFill(NSMakeRect(0, 0, 1, 1));
        [image unlockFocus];
        return [[NSCursor alloc] initWithImage:image hotSpot:NSZeroPoint];
    }();
    return cursor;
}

- (BOOL)drawsPointer {
    return _drawsPointer;
}

- (void)setDrawsPointer:(BOOL)drawsPointer {
    if (_drawsPointer == drawsPointer) {
        return;
    }
    _drawsPointer = drawsPointer;
    _windowScene->setDrawsPointer(drawsPointer);
    [self.window invalidateCursorRectsForView:self];
    [self _wakeDisplayLink];
}

- (void)resetCursorRects {
    [super resetCursorRects];
    if (_drawsPointer) {
        [self addCursorRect:self.visibleRect cursor:[MorphglassHostView _invisibleCursor]];
    }
}

- (void)updateTrackingAreas {
    [super updateTrackingAreas];
    if (_trackingArea) {
        [self removeTrackingArea:_trackingArea];
    }
    _trackingArea =
        [[NSTrackingArea alloc] initWithRect:NSZeroRect
                                     options:NSTrackingMouseEnteredAndExited | NSTrackingMouseMoved |
                                             NSTrackingActiveInKeyWindow | NSTrackingInVisibleRect
                                       owner:self
                                    userInfo:nil];
    [self addTrackingArea:_trackingArea];
}

- (lightmorph::Point)_location:(NSEvent *)event {
    NSPoint point = [self convertPoint:event.locationInWindow fromView:nil];
    return {point.x, point.y};
}

- (void)_pointer:(NSEvent *)event down:(BOOL)down up:(BOOL)up {
    [self _wakeDisplayLink];
    const uint32_t button = uint32_t(1) << std::min<NSInteger>(event.buttonNumber, 31);
    morphglass::PointerPhase pointerPhase = morphglass::PointerPhase::Moved;
    if (down) {
        [self.window makeFirstResponder:self];
        if (!_buttons) {
            _mousePointer = ++_nextPointer;
            pointerPhase = morphglass::PointerPhase::Began;
            // Morphglass design: while Morphglass does not draw the pointer, a primary-button press is a
            // touch, so click-and-drag scrolls and drags as a finger does; other buttons stay pointer
            // presses.
            _mouseSimulatesTouch = !_drawsPointer && event.buttonNumber == 0;
        }
        _buttons |= button;
    } else if (up) {
        if (!_buttons) {
            return;
        }
        _buttons &= ~button;
        if (!_buttons) {
            pointerPhase = morphglass::PointerPhase::Ended;
        }
    } else if (!_buttons) {
        return;
    }
    os_signpost_event_emit(
        signpostLog(),
        OS_SIGNPOST_ID_EXCLUSIVE,
        "Pointer",
        "pointer=%llu phase=%{public}s timestamp=%.6f",
        (unsigned long long)_mousePointer,
        morphglass::detail::pointerPhaseName(pointerPhase),
        event.timestamp
    );
    if (_presentationLog) {
        // A mouse event renders its effect at once, outside a display-link tick.
        _presentationLog->noteInput(event.timestamp);
        _presentationLog->beginUpdate(
            PresentationLog::UpdateKind::input,
            _displayLink.timestamp,
            _displayLink.targetTimestamp,
            [self _needsRedraw] || [self _updatesEveryFrame]
        );
    }
    // The mouse is one contact: each mouse event is a digitizer frame of that contact alone.
    morphglass::TouchContact contact;
    contact.identifier = _mousePointer;
    contact.phase = pointerPhase;
    contact.location = [self _location:event];
    contact.kind = _mouseSimulatesTouch ? morphglass::PointerKind::Touch : morphglass::PointerKind::Mouse;
    contact.pressure = event.pressure;
    if (!_mouseSimulatesTouch) {
        contact.pathIndex = 0;
    }
    // _buttons keeps bit n for NSEvent button number n, which is UIKit's button number n + 1. A press
    // simulating a touch carries no buttons.
    _windowScene->sendEvent(
        morphglass::TouchesFrame{
            event.timestamp,
            {contact},
            static_cast<morphglass::EventButtonMask>(_mouseSimulatesTouch ? 0 : _buttons),
            static_cast<morphglass::KeyModifierFlags>(modifiers(event.modifierFlags))
        }
    );
    [self renderIfNeeded];
}

- (void)mouseDown:(NSEvent *)event {
    [self _pointer:event down:YES up:NO];
}

- (void)mouseDragged:(NSEvent *)event {
    [self _pointer:event down:NO up:NO];
}

- (void)mouseUp:(NSEvent *)event {
    [self _pointer:event down:NO up:YES];
    [self _resumeHover:event];
}

// A mouse whose button is released hovers again where it is, as a pointer hovers once its touch ends: the
// pointer interactions ask for their regions there, after the control that ended the touch updated (a
// segmented control's new selection), without waiting for the mouse to move.
- (void)_resumeHover:(NSEvent *)event {
    if (NSEvent.pressedMouseButtons != 0) {
        return;
    }
    _windowScene->dispatchHover(
        {[self _location:event], false, modifiers(event.modifierFlags), event.timestamp}
    );
}

- (void)rightMouseDown:(NSEvent *)event {
    [self _pointer:event down:YES up:NO];
}

- (void)rightMouseDragged:(NSEvent *)event {
    [self _pointer:event down:NO up:NO];
}

- (void)rightMouseUp:(NSEvent *)event {
    [self _pointer:event down:NO up:YES];
    [self _resumeHover:event];
}

- (void)otherMouseDown:(NSEvent *)event {
    [self _pointer:event down:YES up:NO];
}

- (void)otherMouseDragged:(NSEvent *)event {
    [self _pointer:event down:NO up:NO];
}

- (void)otherMouseUp:(NSEvent *)event {
    [self _pointer:event down:NO up:YES];
    [self _resumeHover:event];
}

// A scroll becomes the window's scroll event (UIScrollEvent). A precise scroll is continuous, a trackpad's
// (AppKit does not say which precise device it is); a wheel's is discrete, a low-resolution mouse without
// a touch surface. The fingers' phases pass through, MayBegin included. Events with a momentum phase are
// dropped: UIKit follows no system momentum, and its scroll view decelerates by itself from the drag's
// velocity. An unphased sequence begins with its first event, changes with the next ones and ends after a
// pause (unphasedScrollPause).
- (void)scrollWheel:(NSEvent *)event {
    [self _wakeDisplayLink];
    if (event.momentumPhase != NSEventPhaseNone) {
        return;
    }
    const bool precise = event.hasPreciseScrollingDeltas;
    const double scale = precise ? 1 : pointsPerWheelLine;
    morphglass::ScrollFrame frame;
    frame.location = [self _location:event];
    frame.delta = {event.scrollingDeltaX * scale, event.scrollingDeltaY * scale};
    frame.timestamp = event.timestamp;
    frame.source = precise ? morphglass::ScrollSource::Trackpad : morphglass::ScrollSource::Mouse;
    frame.hasDigitizerSurface = precise;
    frame.directionInvertedFromDevice = event.isDirectionInvertedFromDevice;
    frame.modifiers = modifiers(event.modifierFlags);
    frame.phase = phase(event.phase);
    const BOOL scrollTracking = frame.phase == morphglass::InputPhase::MayBegin ||
                                frame.phase == morphglass::InputPhase::Began ||
                                frame.phase == morphglass::InputPhase::Changed;
    if (scrollTracking != _scrollTracking) {
        _scrollTracking = scrollTracking;
        [self _updateFrameRatePreference];
    }
    if (frame.phase == morphglass::InputPhase::None) {
        [NSObject cancelPreviousPerformRequestsWithTarget:self
                                                 selector:@selector(_endUnphasedScroll)
                                                   object:nil];
        frame.phase = _unphasedScrolling ? morphglass::InputPhase::Changed : morphglass::InputPhase::Began;
        _unphasedScrolling = YES;
        _lastUnphasedScroll = frame;
        [self performSelector:@selector(_endUnphasedScroll) withObject:nil afterDelay:unphasedScrollPause];
    } else if (_unphasedScrolling) {
        [NSObject cancelPreviousPerformRequestsWithTarget:self
                                                 selector:@selector(_endUnphasedScroll)
                                                   object:nil];
        [self _endUnphasedScroll];
    }
    _windowScene->dispatchScroll(frame);
}

- (void)_endUnphasedScroll {
    if (!_unphasedScrolling) {
        return;
    }
    _unphasedScrolling = NO;
    [self _wakeDisplayLink];
    auto end = _lastUnphasedScroll;
    end.delta = {};
    end.nonAcceleratedDelta.reset();
    end.phase = morphglass::InputPhase::Ended;
    end.timestamp = NSProcessInfo.processInfo.systemUptime;
    _windowScene->dispatchScroll(end);
}

- (void)mouseMoved:(NSEvent *)event {
    [self _wakeDisplayLink];
    _windowScene->dispatchHover(
        {[self _location:event], false, modifiers(event.modifierFlags), event.timestamp}
    );
}

- (void)mouseEntered:(NSEvent *)event {
    [self mouseMoved:event];
}

- (void)mouseExited:(NSEvent *)event {
    [self _wakeDisplayLink];
    _windowScene->dispatchHover(
        {[self _location:event], true, modifiers(event.modifierFlags), event.timestamp}
    );
}

- (NSTextInputContext *)inputContext {
    return _textInput.context;
}

- (void)keyDown:(NSEvent *)event {
    [self _wakeDisplayLink];
    if ([_textInput takesKey:event]) {
        return;
    }
    if (keyForEvent(event) == morphglass::Key::Escape) {
        [self cancelInput];
    }
    if (!_windowScene->dispatchKey(
            {keyForEvent(event),
             true,
             bool(event.isARepeat),
             modifiers(event.modifierFlags),
             event.characters.UTF8String ?: ""}
        )) {
        [super keyDown:event];
    }
}

- (void)keyUp:(NSEvent *)event {
    [self _wakeDisplayLink];
    if (!_windowScene->dispatchKey(
            {keyForEvent(event),
             false,
             false,
             modifiers(event.modifierFlags),
             event.characters.UTF8String ?: ""}
        )) {
        [super keyUp:event];
    }
}

// MARK: The menu bar's Edit menu

- (void)cut:(id)sender {
    [self _edit:"cut"];
}

- (void)copy:(id)sender {
    [self _edit:"copy"];
}

- (void)paste:(id)sender {
    [self _edit:"paste"];
}

- (void)selectAll:(id)sender {
    [self _edit:"selectAll"];
}

- (void)undo:(id)sender {
    [self _edit:"undo"];
}

- (void)redo:(id)sender {
    [self _edit:"redo"];
}

- (void)_edit:(const char *)action {
    [self _wakeDisplayLink];
    morphglass::detail::performEditingAction(*_windowScene, action);
}

- (BOOL)validateUserInterfaceItem:(id<NSValidatedUserInterfaceItem>)item {
    // The names of these actions are the selectors without their colon.
    NSString *action = NSStringFromSelector(item.action);
    if (![@[ @"cut:", @"copy:", @"paste:", @"selectAll:", @"undo:", @"redo:" ] containsObject:action]) {
        return YES;
    }
    const std::string name = [action substringToIndex:action.length - 1].UTF8String;
    return morphglass::detail::responderFor(*_windowScene, name) != nullptr;
}

// A trackpad pinch becomes the scale component of the window's transform event (UITransformEvent), whose
// accumulated value AppKit's magnification adds to.
- (void)magnifyWithEvent:(NSEvent *)event {
    [self _wakeDisplayLink];
    morphglass::TransformFrame frame;
    frame.location = [self _location:event];
    frame.timestamp = event.timestamp;
    frame.scalePhase = phase(event.phase);
    frame.scaleDelta = event.magnification;
    frame.modifiers = modifiers(event.modifierFlags);
    _windowScene->dispatchTransform(frame);
}

// A trackpad rotation becomes the rotation component, in radians, counterclockwise positive as AppKit's
// degrees are.
- (void)rotateWithEvent:(NSEvent *)event {
    [self _wakeDisplayLink];
    morphglass::TransformFrame frame;
    frame.location = [self _location:event];
    frame.timestamp = event.timestamp;
    frame.rotationPhase = phase(event.phase);
    frame.rotationDelta = event.rotation * M_PI / 180.0;
    frame.modifiers = modifiers(event.modifierFlags);
    _windowScene->dispatchTransform(frame);
}

@end
