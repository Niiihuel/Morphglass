//
//  Created by ktiays on 2026/9/22.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#import "Platform/UIKit/include/MorphglassHostView.h"
#import <QuartzCore/CAMetalLayer.h>
#import <dlfcn.h>
#import <objc/message.h>
#import <os/log.h>
#include "Platform/Apple/Accessibility/AccessibilityBridge.h"
#include "Platform/Apple/Presentation/FrameMetricsLog.h"
#include "Platform/Apple/Presentation/LayerOutput.h"
#include "Platform/Apple/Presentation/RenderThreadLayerOutput.h"
#include "Platform/Apple/Presentation/Signposts.h"
#include "Platform/Apple/Text/TextInputBridge.h"
#include "Platform/UIKit/Internal/TextInputView.h"
#include "Platform/UIKit/Internal/TouchFrameBuilder.h"
#if !TARGET_OS_TV
#include "Platform/UIKit/Internal/SystemFilePicker.h"
#include "Platform/UIKit/Internal/UIKitFeedbackPerformer.h"
#endif
#include "Metal/LayerRenderer.h"
#include "Metal/RenderThread.h"
#include "Source/Application/Internal/GlobalState.h"
#include "Morphglass/Application/Application.h"
#include "Morphglass/Application/Pasteboard.h"
#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

using morphglass::detail::FrameStatistics;
using morphglass::detail::installFrameMetricsHandler;
using morphglass::detail::LayerOutput;
using morphglass::detail::PresentationLog;
using morphglass::detail::RenderThreadLayerOutput;
using morphglass::detail::showsVideosApart;
using morphglass::detail::signpostLog;
using morphglass::detail::usesMinimumPresentationDuration;
using morphglass::detail::usesRenderThread;

namespace {
morphglass::UserInterfaceSizeClass sizeClass(UIUserInterfaceSizeClass sizeClass) {
    switch (sizeClass) {
        case UIUserInterfaceSizeClassCompact:
            return morphglass::UserInterfaceSizeClass::Compact;
        case UIUserInterfaceSizeClassRegular:
            return morphglass::UserInterfaceSizeClass::Regular;
        default:
            return morphglass::UserInterfaceSizeClass::Unspecified;
    }
}

// Reads the Liquid Glass slider of iOS 27's settings, clear (0) to tinted (1), from UIKit's private
// UIViewGlassGetTintAmount; no public API gives it. The function is missing on earlier systems.
void refreshGlassTintAmount() {
    using morphglass::detail::GlobalState;
    using GetTintAmount = NSNumber *(*)(void);
    static const auto getTintAmount =
        reinterpret_cast<GetTintAmount>(dlsym(RTLD_DEFAULT, "UIViewGlassGetTintAmount"));
    NSNumber *const value = getTintAmount ? getTintAmount() : nil;
    double amount = value ? value.doubleValue : GlobalState::defaultGlassTintAmount;
    if (!(amount >= 0 && amount <= 1)) {
        amount = GlobalState::defaultGlassTintAmount;
    }
    GlobalState::shared().setGlassTintAmount(amount);
}

// Follows the amount for every host view of the process.
void installGlassTintBridge() {
    static dispatch_once_t once;
    dispatch_once(&once, ^{
      const auto name = static_cast<NSString * __unsafe_unretained *>(
          dlsym(RTLD_DEFAULT, "UIViewGlassTintAmountDidChangeNotification")
      );
      if (name && *name) {
          [NSNotificationCenter.defaultCenter addObserverForName:*name
                                                          object:nil
                                                           queue:NSOperationQueue.mainQueue
                                                      usingBlock:^(NSNotification *) {
                                                        refreshGlassTintAmount();
                                                      }];
      }
      // Besides the first value, this call is what makes UIKit post the notification: until the first
      // UIViewGlassGetTintAmount, UIKit doesn't listen for the system's changes in an app without native
      // glass.
      refreshGlassTintAmount();
    });
}

morphglass::ContentSizeCategory contentSizeCategory(UIContentSizeCategory category) {
    using morphglass::ContentSizeCategory;
    static NSDictionary<UIContentSizeCategory, NSNumber *> *categories = @{
        UIContentSizeCategoryExtraSmall : @(int(ContentSizeCategory::ExtraSmall)),
        UIContentSizeCategorySmall : @(int(ContentSizeCategory::Small)),
        UIContentSizeCategoryMedium : @(int(ContentSizeCategory::Medium)),
        UIContentSizeCategoryLarge : @(int(ContentSizeCategory::Large)),
        UIContentSizeCategoryExtraLarge : @(int(ContentSizeCategory::ExtraLarge)),
        UIContentSizeCategoryExtraExtraLarge : @(int(ContentSizeCategory::ExtraExtraLarge)),
        UIContentSizeCategoryExtraExtraExtraLarge : @(int(ContentSizeCategory::ExtraExtraExtraLarge)),
        UIContentSizeCategoryAccessibilityMedium : @(int(ContentSizeCategory::AccessibilityMedium)),
        UIContentSizeCategoryAccessibilityLarge : @(int(ContentSizeCategory::AccessibilityLarge)),
        UIContentSizeCategoryAccessibilityExtraLarge : @(int(ContentSizeCategory::AccessibilityExtraLarge)),
        UIContentSizeCategoryAccessibilityExtraExtraLarge :
            @(int(ContentSizeCategory::AccessibilityExtraExtraLarge)),
        UIContentSizeCategoryAccessibilityExtraExtraExtraLarge :
            @(int(ContentSizeCategory::AccessibilityExtraExtraExtraLarge)),
    };
    NSNumber *value = category ? categories[category] : nil;
    return value ? ContentSizeCategory(value.intValue) : ContentSizeCategory::Unspecified;
}

// UIKeyModifierFlags as Morphglass's KeyModifierFlags.
morphglass::KeyModifierFlags keyModifierFlags(UIKeyModifierFlags flags) {
    auto modifierFlags = morphglass::KeyModifierFlags::None;
    if (flags & UIKeyModifierAlphaShift) {
        modifierFlags = modifierFlags | morphglass::KeyModifierFlags::AlphaShift;
    }
    if (flags & UIKeyModifierShift) {
        modifierFlags = modifierFlags | morphglass::KeyModifierFlags::Shift;
    }
    if (flags & UIKeyModifierControl) {
        modifierFlags = modifierFlags | morphglass::KeyModifierFlags::Control;
    }
    if (flags & UIKeyModifierAlternate) {
        modifierFlags = modifierFlags | morphglass::KeyModifierFlags::Alternate;
    }
    if (flags & UIKeyModifierCommand) {
        modifierFlags = modifierFlags | morphglass::KeyModifierFlags::Command;
    }
    if (flags & UIKeyModifierNumericPad) {
        modifierFlags = modifierFlags | morphglass::KeyModifierFlags::NumericPad;
    }
    return modifierFlags;
}

// UITouchType as Morphglass's touch type: a pointer's touch (UITouchTypeIndirectPointer, delivered with
// UIApplicationSupportsIndirectInputEvents) is IndirectPointer, a pencil Pen, and any other a direct
// touch.
morphglass::PointerKind pointerKind(UITouchType type) {
    switch (type) {
        case UITouchTypeIndirectPointer:
            return morphglass::PointerKind::IndirectPointer;
        case UITouchTypePencil:
            return morphglass::PointerKind::Pen;
        default:
            return morphglass::PointerKind::Touch;
    }
}

#if !TARGET_OS_TV
// A UIKit recognizer's state as the HID phase of the input it reports.
morphglass::InputPhase inputPhase(UIGestureRecognizerState state) {
    switch (state) {
        case UIGestureRecognizerStateBegan:
            return morphglass::InputPhase::Began;
        case UIGestureRecognizerStateChanged:
            return morphglass::InputPhase::Changed;
        case UIGestureRecognizerStateEnded:
            return morphglass::InputPhase::Ended;
        case UIGestureRecognizerStateCancelled:
        case UIGestureRecognizerStateFailed:
            return morphglass::InputPhase::Cancelled;
        default:
            return morphglass::InputPhase::None;
    }
}
#endif

// The phone's pasteboard, and what opens its addresses. A television has only the second.
void connectToSystem() {
    static dispatch_once_t once;
    dispatch_once(&once, ^{
      morphglass::Application::setURLOpener([](const std::string &url) {
          NSURL *address = [NSURL URLWithString:@(url.c_str()) ?: @""];
          if (!address) {
              return false;
          }
          [UIApplication.sharedApplication openURL:address options:@{} completionHandler:nil];
          return true;
      });
#if !TARGET_OS_TV
      morphglass::Pasteboard::general().setSystem(
          [](const std::string &text) { UIPasteboard.generalPasteboard.string = @(text.c_str()); },
          [](morphglass::Pasteboard::Completion completion) {
              // The system may ask the user whether the app may paste, and the answer takes its time.
              for (NSItemProvider *item in UIPasteboard.generalPasteboard.itemProviders) {
                  if (![item canLoadObjectOfClass:NSString.class]) {
                      continue;
                  }
                  [item loadObjectOfClass:NSString.class
                        completionHandler:^(id<NSItemProviderReading> text, NSError *) {
                          dispatch_async(dispatch_get_main_queue(), ^{
                            completion(static_cast<NSString *>(text).UTF8String ?: "");
                          });
                        }];
                  return;
              }
              completion({});
          },
          [] { return static_cast<bool>(UIPasteboard.generalPasteboard.hasStrings); }
      );
      morphglass::detail::connectFilePicker();
#endif
    });
}

morphglass::Key keyFor(UIKeyboardHIDUsage usage) {
    switch (usage) {
        case UIKeyboardHIDUsageKeyboardEscape:
            return morphglass::Key::Escape;
        case UIKeyboardHIDUsageKeyboardReturnOrEnter:
        case UIKeyboardHIDUsageKeypadEnter:
            return morphglass::Key::Return;
        case UIKeyboardHIDUsageKeyboardSpacebar:
            return morphglass::Key::Space;
        case UIKeyboardHIDUsageKeyboardTab:
            return morphglass::Key::Tab;
        case UIKeyboardHIDUsageKeyboardLeftArrow:
            return morphglass::Key::Left;
        case UIKeyboardHIDUsageKeyboardRightArrow:
            return morphglass::Key::Right;
        case UIKeyboardHIDUsageKeyboardUpArrow:
            return morphglass::Key::Up;
        case UIKeyboardHIDUsageKeyboardDownArrow:
            return morphglass::Key::Down;
        case UIKeyboardHIDUsageKeyboardDeleteOrBackspace:
            return morphglass::Key::Delete;
        case UIKeyboardHIDUsageKeyboardDeleteForward:
            return morphglass::Key::ForwardDelete;
        case UIKeyboardHIDUsageKeyboardHome:
            return morphglass::Key::Home;
        case UIKeyboardHIDUsageKeyboardEnd:
            return morphglass::Key::End;
        case UIKeyboardHIDUsageKeyboardApplication:
            return morphglass::Key::Menu;
        default:
            return morphglass::Key::Unknown;
    }
}

#if TARGET_OS_TV
morphglass::Key keyFor(UIPress *press) {
    switch (press.type) {
        case UIPressTypeUpArrow:
            return morphglass::Key::Up;
        case UIPressTypeDownArrow:
            return morphglass::Key::Down;
        case UIPressTypeLeftArrow:
            return morphglass::Key::Left;
        case UIPressTypeRightArrow:
            return morphglass::Key::Right;
        case UIPressTypeSelect:
            return morphglass::Key::Return;
        case UIPressTypeMenu:
            return morphglass::Key::Escape;
        case UIPressTypePlayPause:
            return morphglass::Key::PlayPause;
        default:
            return press.key ? keyFor(press.key.keyCode) : morphglass::Key::Unknown;
    }
}
#else
double transformScaleValueForScale(double scale) {
    if (!(scale > 0)) {
        return 0;
    }
    if (scale >= 1) {
        return scale - 1;
    }
    return -std::pow((1 / scale - 1) / 1.9, 1 / 1.1);
}
#endif
} // namespace

@interface MorphglassDisplayLinkTarget : NSObject
@property(nonatomic, weak) MorphglassHostView *view;
- (void)displayLinkDidFire:(CADisplayLink *)link;
@end

#if TARGET_OS_TV
@interface MorphglassHostView ()
#else
@interface MorphglassHostView () <UIGestureRecognizerDelegate, UIPointerInteractionDelegate>
#endif
- (void)displayLinkDidFire:(CADisplayLink *)link;
- (void)_wakeDisplayLink;
- (void)_setDisplayLinkPaused:(BOOL)paused;
- (void)_trimIdleResources;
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
    double _renderScale;
    BOOL _renderThreadSuspended;
    std::shared_ptr<FrameStatistics> _statistics;
    std::shared_ptr<PresentationLog> _presentationLog;
    CADisplayLink *_displayLink;
    // The contacts UIKit has delivered to this view, turned into digitizer frames.
    morphglass::detail::TouchFrameBuilder _touchFrames;
    BOOL _prefersMaximumRefreshRate;
    double _fixedFrameInterval;
    std::shared_ptr<double> _fixedClock;
    // Counts the waits for a timer, so that only the last one wakes the display link.
    uint64_t _timerWake;
#if TARGET_OS_TV
    // How far the finger went on the remote since the focus last moved, and the arrow that is held.
    CGPoint _swipe;
    NSTimer *_repeatTimer;
#else
    // The host view's recognizers of indirect scrolls and transforms, and what they last reported.
    UIPanGestureRecognizer *_discreteScrollRecognizer;
    UIPanGestureRecognizer *_continuousScrollRecognizer;
    UIPinchGestureRecognizer *_pinchRecognizer;
    UIRotationGestureRecognizer *_rotationRecognizer;
    CGPoint _lastScrollTranslation;
    double _lastTransformScaleValue;
    double _lastTransformRotation;
    std::optional<CGPoint> _pointerLocation;
    UIPointerInteraction *_hiddenPointerInteraction API_AVAILABLE(ios(13.4));
#endif
    // Morphglass design: while Morphglass draws the pointer, a pointer interaction of the host view hides the
    // system's.
    BOOL _drawsPointer;
    BOOL _prefersPointerLocked;
    MorphglassTextInputView *_textInput;
    // Where the keyboard is or goes to, in the screen's coordinates.
    CGRect _keyboardFrame;
    // The keys that Morphglass took, whose end is its own too.
    NSMutableSet<UIPress *> *_presses;
    std::shared_ptr<morphglass::detail::AccessibilityBridge> _accessibility;
}

+ (Class)layerClass {
    return CAMetalLayer.class;
}

- (instancetype)initWithFrame:(CGRect)frame rootView:(std::shared_ptr<morphglass::View>)root {
    return [self _initWithFrame:frame rootView:std::move(root) rootViewController:nullptr];
}

- (instancetype)initWithFrame:(CGRect)frame
           rootViewController:(std::shared_ptr<morphglass::ViewController>)controller {
    return [self _initWithFrame:frame rootView:nullptr rootViewController:std::move(controller)];
}

- (instancetype)_initWithFrame:(CGRect)frame
                      rootView:(std::shared_ptr<morphglass::View>)root
            rootViewController:(std::shared_ptr<morphglass::ViewController>)controller {
    self = [super initWithFrame:frame];
    if (self) {
        _cancelsInputOnDeactivation = YES;
#if TARGET_OS_TV
        UIPanGestureRecognizer *swipe =
            [[UIPanGestureRecognizer alloc] initWithTarget:self action:@selector(_handleSwipe:)];
        swipe.allowedTouchTypes = @[ @(UITouchTypeIndirect) ];
        [self addGestureRecognizer:swipe];
#else
        self.multipleTouchEnabled = YES;
        // The pointer's hover reaches Morphglass's hover event through a hover recognizer of the host view.
        [self
            addGestureRecognizer:[[UIHoverGestureRecognizer alloc] initWithTarget:self
                                                                           action:@selector(_handleHover:)]];
        [self _addIndirectInputRecognizers];
#endif
        self.opaque = YES;
        [MorphglassHostView _updateApplicationLayoutDirection];
        _windowScene = std::make_shared<morphglass::WindowScene>();
        _accessibility = std::make_shared<morphglass::detail::AccessibilityBridge>(self, _windowScene);
        _windowScene->setAccessibilityAnnouncementHandler(
            [accessibility = std::weak_ptr(_accessibility)](const std::string &announcement) {
                if (const auto bridge = accessibility.lock()) {
                    bridge->announce(announcement);
                }
            }
        );
        // The host is opaque: what no window covers shows black, as the display does behind a UIKit
        // window without a background. Backdrops capture that black, as a CABackdropLayer does
        // (the navigation transition's capture behind a translucent page reads black live).
        _windowScene->layer()->setBackgroundColor({0, 0, 0, 1});
        // Event handling measures time with the clock touches and display links share.
        _windowScene->setMediaTimeSource([] { return CACurrentMediaTime(); });
#if !TARGET_OS_TV
        // Morphglass's feedback generators play through UIKit's: those in this scene for this view, those
        // in no scene as UIKit's generators made without a view.
        _windowScene->setFeedbackPerformerProvider(
            morphglass::detail::makeUIKitFeedbackPerformerProvider(self)
        );
        if (!morphglass::Application::feedbackPerformerProvider()) {
            morphglass::Application::setFeedbackPerformerProvider(
                morphglass::detail::makeUIKitFeedbackPerformerProvider(nil)
            );
        }
#endif
        if (const char *interval = getenv("MORPHGLASS_FIXED_FRAME_INTERVAL")) {
            // Measurement only, as on the AppKit host: each display link tick advances the clock by
            // this many seconds, so a scene's states depend on the tick count alone and two runs
            // render the same frames (compared with LIGHTMORPH_FRAME_DIGEST=1).
            _fixedFrameInterval = atof(interval);
        }
        if (_fixedFrameInterval > 0) {
            // A fixed epoch also makes floating-point animation arithmetic repeatable.
            _fixedClock = std::make_shared<double>(1.0);
            _windowScene->setMediaTimeSource([clock = _fixedClock] { return *clock; });
        }
        installGlassTintBridge();
        connectToSystem();
        __weak MorphglassHostView *typist = self;
        _textInput = [[MorphglassTextInputView alloc] initWithScene:_windowScene
                                                            changed:^{
                                                              [typist _wakeDisplayLink];
                                                            }];
        _textInput.frame = self.bounds;
        [self addSubview:_textInput];
        _presses = [NSMutableSet new];
#if !TARGET_OS_TV
        [NSNotificationCenter.defaultCenter addObserver:self
                                               selector:@selector(_keyboardWillChangeFrame:)
                                                   name:UIKeyboardWillChangeFrameNotification
                                                 object:nil];
#endif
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
        [self _updateSafeAreaInsets];
#if !TARGET_OS_TV
        __weak MorphglassHostView *statusBarOwner = self;
        _windowScene->setStatusBarAppearanceHandler([statusBarOwner] {
            // The view controller that owns this view reads preferredStatusBarStyle again.
            for (UIResponder *responder = statusBarOwner; responder; responder = responder.nextResponder) {
                if ([responder isKindOfClass:UIViewController.class]) {
                    [(UIViewController *)responder setNeedsStatusBarAppearanceUpdate];
                    break;
                }
            }
        });
        __weak MorphglassHostView *homeIndicatorOwner = self;
        _windowScene->setHomeIndicatorAutoHiddenHandler([homeIndicatorOwner] {
            for (UIResponder *responder = homeIndicatorOwner; responder;
                 responder = responder.nextResponder) {
                if ([responder isKindOfClass:UIViewController.class]) {
                    [(UIViewController *)responder setNeedsUpdateOfHomeIndicatorAutoHidden];
                    break;
                }
            }
        });
#endif
        _contentWindow->makeKeyAndVisible();
        _dispatcher = _contentWindow->eventDispatcher();
        id<MTLDevice> device = MTLCreateSystemDefaultDevice();
        if (!device) {
            return nil;
        }
        _device = device;
        auto layer = [self.layer isKindOfClass:CAMetalLayer.class] ? (CAMetalLayer *)self.layer : nil;
        layer.device = device;
        layer.pixelFormat = MTLPixelFormatBGRA8Unorm;
        // MORPHGLASS_SAMPLEABLE_DRAWABLE=1 is a measurement toggle, as on the AppKit host; frame digests
        // (LIGHTMORPH_FRAME_DIGEST=1) read the drawable and need it.
        layer.framebufferOnly = getenv("MORPHGLASS_SAMPLEABLE_DRAWABLE") == nullptr;
        self.layer.opaque = YES;
        // As on the AppKit host: animations that run on their own prefer 60 Hz, touches get the
        // screen's maximum, and MORPHGLASS_MAX_REFRESH=1 always requests the maximum.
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
                    installFrameMetricsHandler(renderer, samples, true);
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
            // Nothing is encoded until the view can render.
            _renderThread->setSuspended(true);
            _renderThreadSuspended = YES;
        } else {
            _output = std::make_shared<LayerOutput>(layer);
            if (_statistics) {
                _output->setStatistics(_statistics);
            }
            if (PresentationLog::isEnabled()) {
                _presentationLog = std::make_shared<PresentationLog>();
                _output->setPresentationLog(_presentationLog);
            }
            _renderer = std::make_unique<lightmorph::metal::LayerRenderer>(device);
            _renderer->setOutput(_output);
            if (showsVideosApart()) {
                static const CGColorSpaceRef colorSpace = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
                _output->showVideosApart(*_renderer, [] { return colorSpace; });
            }
            _renderer->setLayer(_windowScene->layer());
            installFrameMetricsHandler(
                *_renderer, _statistics ? _statistics->completedFrames : nullptr, true
            );
            _renderer->setRedrawHandler([weakSelf] {
                // A paused display link resumes for any change that needs a frame.
                MorphglassHostView *view = weakSelf;
                if (view) {
                    [view _wakeDisplayLink];
                }
            });
            _renderer->setFrameCompletionHandler([weakSelf] {
                dispatch_async(dispatch_get_main_queue(), ^{
                  MorphglassHostView *view = weakSelf;
                  if (view && view->_renderer) {
                      view->_renderer->processCompletedFrames();
                      [view renderIfNeeded];
                  }
                });
            });
        }
        NSNotificationCenter *center = NSNotificationCenter.defaultCenter;
        [center addObserver:self
                   selector:@selector(_sceneWillDeactivate:)
                       name:UISceneWillDeactivateNotification
                     object:nil];
        [center addObserver:self
                   selector:@selector(_sceneDidActivate:)
                       name:UISceneDidActivateNotification
                     object:nil];
        [center addObserver:self
                   selector:@selector(_memoryWarning:)
                       name:UIApplicationDidReceiveMemoryWarningNotification
                     object:nil];
        for (NSNotificationName name in @[
                 UIAccessibilityReduceMotionStatusDidChangeNotification,
                 UIAccessibilityPrefersCrossFadeTransitionsStatusDidChangeNotification,
                 UIAccessibilityReduceTransparencyStatusDidChangeNotification,
                 UIAccessibilityVoiceOverStatusDidChangeNotification
             ]) {
            [center addObserver:self selector:@selector(_updateTraitCollection) name:name object:nil];
        }
#if !TARGET_OS_TV
        // The scene's pointer lock reaches Morphglass's hover events (WindowScene::setPointerLocked);
        // Morphglass's requests (WindowScene::setPrefersPointerLocked) reach the view controller through
        // pointerLockPreferenceDidChange, whose prefersPointerLocked UIKit reads.
        if (@available(iOS 14.0, *)) {
            [center addObserver:self
                       selector:@selector(_pointerLockStateDidChange:)
                           name:UIPointerLockStateDidChangeNotification
                         object:nil];
        }
        // The scene's content asks for the drawn pointer (WindowScene::setPrefersDrawnPointer).
        __weak MorphglassHostView *pointerOwner = self;
        _windowScene->setDrawnPointerRequestHandler([pointerOwner](bool prefers) {
            pointerOwner.drawsPointer = prefers;
        });
        __weak MorphglassHostView *lockOwner = self;
        _windowScene->setPointerLockRequestHandler([lockOwner](bool prefers) {
            MorphglassHostView *owner = lockOwner;
            if (!owner) {
                return;
            }
            owner->_prefersPointerLocked = prefers;
            if (owner.pointerLockPreferenceDidChange) {
                owner.pointerLockPreferenceDidChange();
            }
        });
#endif
        if (@available(iOS 17.0, tvOS 17.0, *)) {
            [self registerForTraitChanges:@[
                UITraitUserInterfaceStyle.class,
                UITraitAccessibilityContrast.class,
#if !TARGET_OS_TV
                UITraitUserInterfaceLevel.class,
#endif
                UITraitDisplayScale.class,
                UITraitHorizontalSizeClass.class,
                UITraitVerticalSizeClass.class,
                UITraitPreferredContentSizeCategory.class,
                UITraitLegibilityWeight.class,
                UITraitLayoutDirection.class
            ]
                               withAction:@selector(_updateTraitCollection)];
        }
    }
    return self;
}

// Before iOS 17 this deprecated callback is the only trait change notification.
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"

- (void)traitCollectionDidChange:(UITraitCollection *)previousTraitCollection {
    [super traitCollectionDidChange:previousTraitCollection];
    if (@available(iOS 17.0, tvOS 17.0, *)) {
        return;
    }
    [self _updateTraitCollection];
}

#pragma clang diagnostic pop

// UIApplication.userInterfaceLayoutDirection, which Morphglass's application-wide direction mirrors.
+ (void)_updateApplicationLayoutDirection {
    morphglass::Application::setUserInterfaceLayoutDirection(
        UIApplication.sharedApplication.userInterfaceLayoutDirection ==
                UIUserInterfaceLayoutDirectionRightToLeft
            ? morphglass::UserInterfaceLayoutDirection::RightToLeft
            : morphglass::UserInterfaceLayoutDirection::LeftToRight
    );
}

// The scene's traits are this view's: the system appearance and contrast, the level of the
// presentation it is in, its screen's scale, its size classes, the device idiom and the preferred
// text size.
- (void)_updateTraitCollection {
    if (!_windowScene) {
        return;
    }
    UITraitCollection *native = self.traitCollection;
    morphglass::TraitCollection traits;
    switch (native.userInterfaceStyle) {
        case UIUserInterfaceStyleLight:
            traits.userInterfaceStyle = morphglass::UserInterfaceStyle::Light;
            break;
        case UIUserInterfaceStyleDark:
            traits.userInterfaceStyle = morphglass::UserInterfaceStyle::Dark;
            break;
        default:
            break;
    }
#if !TARGET_OS_TV
    switch (native.userInterfaceLevel) {
        case UIUserInterfaceLevelBase:
            traits.userInterfaceLevel = morphglass::UserInterfaceLevel::Base;
            break;
        case UIUserInterfaceLevelElevated:
            traits.userInterfaceLevel = morphglass::UserInterfaceLevel::Elevated;
            break;
        default:
            break;
    }
#endif
    switch (native.accessibilityContrast) {
        case UIAccessibilityContrastNormal:
            traits.accessibilityContrast = morphglass::AccessibilityContrast::Normal;
            break;
        case UIAccessibilityContrastHigh:
            traits.accessibilityContrast = morphglass::AccessibilityContrast::High;
            break;
        default:
            break;
    }
    traits.displayScale = native.displayScale > 0 ? native.displayScale : 0;
    traits.horizontalSizeClass = sizeClass(native.horizontalSizeClass);
    traits.verticalSizeClass = sizeClass(native.verticalSizeClass);
    switch (native.userInterfaceIdiom) {
        case UIUserInterfaceIdiomPhone:
            traits.userInterfaceIdiom = morphglass::UserInterfaceIdiom::Phone;
            break;
        case UIUserInterfaceIdiomPad:
            traits.userInterfaceIdiom = morphglass::UserInterfaceIdiom::Pad;
            break;
        case UIUserInterfaceIdiomMac:
            traits.userInterfaceIdiom = morphglass::UserInterfaceIdiom::Mac;
            break;
        case UIUserInterfaceIdiomTV:
            traits.userInterfaceIdiom = morphglass::UserInterfaceIdiom::TV;
            break;
        default:
            break;
    }
    traits.preferredContentSizeCategory = contentSizeCategory(native.preferredContentSizeCategory);
    switch (native.legibilityWeight) {
        case UILegibilityWeightRegular:
            traits.legibilityWeight = morphglass::LegibilityWeight::Regular;
            break;
        case UILegibilityWeightBold:
            traits.legibilityWeight = morphglass::LegibilityWeight::Bold;
            break;
        default:
            break;
    }
    traits.accessibilityVoiceOverEnabled = UIAccessibilityIsVoiceOverRunning();
    traits.accessibilityReduceMotion = UIAccessibilityIsReduceMotionEnabled();
    traits.accessibilityPrefersCrossFadeTransitions = UIAccessibilityPrefersCrossFadeTransitions();
    traits.accessibilityReduceTransparency = UIAccessibilityIsReduceTransparencyEnabled();
    UITraitEnvironmentLayoutDirection direction = native.layoutDirection;
    if (direction == UITraitEnvironmentLayoutDirectionUnspecified) {
        direction = UIApplication.sharedApplication.userInterfaceLayoutDirection ==
                            UIUserInterfaceLayoutDirectionRightToLeft
                        ? UITraitEnvironmentLayoutDirectionRightToLeft
                        : UITraitEnvironmentLayoutDirectionLeftToRight;
    }
    traits.layoutDirection = direction == UITraitEnvironmentLayoutDirectionRightToLeft
                                 ? morphglass::TraitEnvironmentLayoutDirection::RightToLeft
                                 : morphglass::TraitEnvironmentLayoutDirection::LeftToRight;
    try {
        // This host's scene stands for UIKit's most active window scene, the base fallback environment:
        // views created outside a window start with its traits.
        [MorphglassHostView _updateApplicationLayoutDirection];
        morphglass::Application::setBaseFallbackTraitCollection(traits);
        _windowScene->setTraitCollection(traits);
    } catch (const std::exception &error) {
        os_log_error(OS_LOG_DEFAULT, "Morphglass trait update failed: %{public}s", error.what());
        return;
    }
    [self _wakeDisplayLink];
}

// MARK: Accessibility

- (NSArray *)accessibilityElements {
    return _accessibility ? _accessibility->elements() : [super accessibilityElements];
}

// The reader's gesture to leave what is in front closes what Escape does.
- (BOOL)accessibilityPerformEscape {
    [self _wakeDisplayLink];
    morphglass::KeyEvent event{.key = morphglass::Key::Escape, .pressed = true};
    const bool closed = _windowScene->dispatchKey(event);
    event.pressed = false;
    _windowScene->dispatchKey(event);
    return closed || [super accessibilityPerformEscape];
}

- (void)safeAreaInsetsDidChange {
    [super safeAreaInsetsDidChange];
    [self _updateSafeAreaInsets];
}

#if !TARGET_OS_TV
// The page makes room for the keyboard as it comes, with the same spring.
- (void)_keyboardWillChangeFrame:(NSNotification *)notification {
    _keyboardFrame = [notification.userInfo[UIKeyboardFrameEndUserInfoKey] CGRectValue];
    const double duration = [notification.userInfo[UIKeyboardAnimationDurationUserInfoKey] doubleValue];
    try {
        _windowScene->setKeyboardHeight([self _keyboardCoverage], duration > 0 && self.window);
        [self _wakeDisplayLink];
    } catch (const std::exception &error) {
        os_log_error(OS_LOG_DEFAULT, "Morphglass keyboard update failed: %{public}s", error.what());
    }
}
#endif

// How much of the view's bottom the keyboard covers. One that floats, or is another's, covers none.
- (double)_keyboardCoverage {
    UIScreen *screen = self.window.windowScene.screen;
    if (!screen || CGRectIsEmpty(_keyboardFrame)) {
        return 0;
    }
    const CGRect keyboard = [self convertRect:_keyboardFrame fromCoordinateSpace:screen.coordinateSpace];
    const double bottom = CGRectGetMaxY(self.bounds);
    if (!CGRectIntersectsRect(keyboard, self.bounds) || CGRectGetMaxY(keyboard) < bottom - 1) {
        return 0;
    }
    return bottom - CGRectGetMinY(keyboard);
}

// The scene's safe area is this view's: the status bar, sensor housing and home indicator it lies under.
// The keyboard goes over it.
- (void)_updateSafeAreaInsets {
    if (!_windowScene) {
        return;
    }
    const UIEdgeInsets insets = self.safeAreaInsets;
    _windowScene->setSafeAreaInsets({insets.top, insets.left, insets.bottom, insets.right});
    _windowScene->setKeyboardHeight([self _keyboardCoverage]);
    [self _wakeDisplayLink];
}

// The display's rounded corners, which transition cards and other container-concentric corners follow:
// UIScreen's private _displayCornerRadius, and where this view lies on the screen.
- (void)_updateDisplayCorners {
    UIScreen *screen = self.window.windowScene.screen;
    if (!_windowScene || !screen) {
        return;
    }
    double radius = 0;
    SEL selector = NSSelectorFromString(@"_displayCornerRadius");
    if ([screen respondsToSelector:selector]) {
        radius = ((double (*)(id, SEL))[screen methodForSelector:selector])(screen, selector);
    }
    const CGRect display = [screen.coordinateSpace convertRect:screen.bounds toCoordinateSpace:self];
    try {
        _windowScene->setDisplayCorners(
            std::isfinite(radius) && radius > 0 ? radius : 0,
            {display.origin.x, display.origin.y, display.size.width, display.size.height}
        );
    } catch (const std::exception &error) {
        os_log_error(OS_LOG_DEFAULT, "Morphglass display corner update failed: %{public}s", error.what());
    }
}

#if !TARGET_OS_TV
- (UIStatusBarStyle)preferredStatusBarStyle {
    switch (_windowScene ? _windowScene->preferredStatusBarStyle() : morphglass::StatusBarStyle::Default) {
        case morphglass::StatusBarStyle::Default:
            return UIStatusBarStyleDefault;
        case morphglass::StatusBarStyle::LightContent:
            return UIStatusBarStyleLightContent;
        case morphglass::StatusBarStyle::DarkContent:
            return UIStatusBarStyleDarkContent;
    }
    return UIStatusBarStyleDefault;
}
#endif

- (BOOL)prefersHomeIndicatorAutoHidden {
    return _windowScene && _windowScene->prefersHomeIndicatorAutoHidden();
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

- (BOOL)_canRender {
    if (!self.window || self.window.windowScene.activationState != UISceneActivationStateForegroundActive) {
        return NO;
    }
    for (UIView *view = self; view; view = view.superview) {
        if (view.hidden || view.alpha == 0) {
            return NO;
        }
    }
    return YES;
}

static void MorphglassSetScrollToTopRegistration(UIWindow *window, UIView *view, BOOL registered) {
    const SEL selector =
        NSSelectorFromString(registered ? @"_registerScrollToTopView:" : @"_unregisterScrollToTopView:");
    if (window && [window respondsToSelector:selector]) {
        ((void (*)(id, SEL, id))objc_msgSend)(window, selector, view);
    }
}

- (BOOL)isScrollEnabled {
    return YES;
}

- (void)_scrollToTopFromTouchAtScreenLocation:(CGPoint)location resultHandler:(void (^)(BOOL))resultHandler {
    BOOL scrolled = NO;
    const auto window = _windowScene ? (_windowScene->keyWindow() ?: _contentWindow) : nullptr;
    if (window && self.window) {
        const CGPoint point = [self convertPoint:[self.window convertPoint:location fromWindow:nil]
                                        fromView:self.window];
        try {
            scrolled = window->scrollToTopViewsUnderScreenPointIfNecessary({point.x, point.y});
        } catch (const std::exception &error) {
            os_log_error(OS_LOG_DEFAULT, "Morphglass scroll to top failed: %{public}s", error.what());
        }
        [self _wakeDisplayLink];
    }
    if (resultHandler) {
        resultHandler(scrolled);
    }
}

- (void)willMoveToWindow:(UIWindow *)window {
    MorphglassSetScrollToTopRegistration(self.window, self, NO);
    [self cancelInput];
    [_displayLink invalidate];
    _displayLink = nil;
    if (_presentationLog) {
        _presentationLog->closeInterval();
    }
    if (_output) {
        _output->discard();
    }
    if (_renderThread && !window) {
        _renderThread->setSuspended(true);
        _renderThreadSuspended = YES;
        _threadOutput->discard();
    }
    [super willMoveToWindow:window];
}

- (void)didMoveToWindow {
    [super didMoveToWindow];
    [self _updateTraitCollection];
    [self _updatePointerLockState];
    MorphglassSetScrollToTopRegistration(self.window, self, YES);
    if (self.window) {
        MorphglassDisplayLinkTarget *target = [MorphglassDisplayLinkTarget new];
        target.view = self;
        _displayLink = [CADisplayLink displayLinkWithTarget:target selector:@selector(displayLinkDidFire:)];
        [self _updateFrameRatePreference];
        [self _setDisplayLinkPaused:![self _canRender]];
        [_displayLink addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
        [self setNeedsLayout];
    }
    [self _updateRenderThreadSuspension];
}

// Whether a frame is due: in render-thread mode, whether the model changed since the last commit.
- (BOOL)_needsRedraw {
    if (_renderThread) {
        return _renderThread->needsCommit();
    }
    return _renderer && _renderer->needsRedraw();
}

// A render thread encodes nothing while the view cannot render (no window, a scene that is not
// foreground active, or a hidden or transparent ancestor); it still applies commits and completes
// its frames.
- (void)_updateRenderThreadSuspension {
    if (!_renderThread) {
        return;
    }
    const BOOL suspended = ![self _canRender];
    if (suspended == _renderThreadSuspended) {
        return;
    }
    _renderThreadSuspended = suspended;
    _renderThread->setSuspended(suspended);
    if (suspended) {
        _threadOutput->discard();
    }
}

- (void)_sceneWillDeactivate:(NSNotification *)notification {
    if (notification.object != self.window.windowScene) {
        return;
    }
    os_signpost_event_emit(signpostLog(), OS_SIGNPOST_ID_EXCLUSIVE, "Scene Deactivation");
    if (self.cancelsInputOnDeactivation) {
        [self cancelInput];
    }
    // A backgrounded scene keeps no transient GPU memory; the next activation redraws.
    [self releaseTransientResources];
    [self _setDisplayLinkPaused:YES];
    if (_output) {
        _output->discard();
    }
    if (_renderThread) {
        _renderThread->setSuspended(true);
        _renderThreadSuspended = YES;
        _threadOutput->discard();
    }
}

- (void)_memoryWarning:(NSNotification *)notification {
    os_signpost_event_emit(
        signpostLog(),
        OS_SIGNPOST_ID_EXCLUSIVE,
        "Memory Warning",
        "footprint=%llu",
        (unsigned long long)FrameStatistics::physicalFootprint()
    );
    [self releaseTransientResources];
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

- (void)_updateFrameRatePreference {
    if (!_displayLink || !self.window) {
        return;
    }
    const float maximum = std::max<NSInteger>(1, self.window.screen.maximumFramesPerSecond);
    if (_windowScene) {
        _windowScene->setMaximumFramesPerSecond(static_cast<int>(maximum));
    }
    // Touch tracking keeps the screen's maximum so drags stay latency-free; animations that run on
    // their own prefer 60 Hz unless the host asked for the maximum.
    const float preferred = (_prefersMaximumRefreshRate || _touchFrames.contactCount() != 0)
                                ? maximum
                                : std::min<float>(60, maximum);
    if (_presentationLog) {
        using Preference = PresentationLog::RefreshPreference;
        _presentationLog->setRefreshPreference(
            _touchFrames.contactCount() != 0
                ? Preference::pointer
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
    const CAFrameRateRange current = _displayLink.preferredFrameRateRange;
    if (current.minimum != range.minimum || current.maximum != range.maximum ||
        current.preferred != range.preferred) {
        _displayLink.preferredFrameRateRange = range;
    }
}

- (void)_wakeDisplayLink {
    if (_displayLink.paused && [self _canRender]) {
        [self _setDisplayLinkPaused:NO];
    }
}

// Every pause and resume goes through here so the presentation log's update-required intervals
// follow the host's state, including while the main thread is blocked and no tick arrives.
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
              [view _setDisplayLinkPaused:NO];
          } else if (view->_displayLink.paused) {
              [view _trimIdleResources];
          }
        }
    );
}

- (void)_setDisplayLinkPaused:(BOOL)paused {
    _displayLink.paused = paused;
    if (!_presentationLog || !_displayLink) {
        return;
    }
    if (paused) {
        _presentationLog->closeInterval();
    } else {
        _presentationLog->openInterval();
    }
}

- (void)_sceneDidActivate:(NSNotification *)notification {
    if (notification.object != self.window.windowScene) {
        return;
    }
    // The slider may have moved while the app was suspended.
    refreshGlassTintAmount();
    [self _setDisplayLinkPaused:NO];
    if (_renderThread) {
        [self _updateRenderThreadSuspension];
        _renderThread->perform([](lightmorph::metal::LayerRenderer &renderer) { renderer.setNeedsRedraw(); });
    } else {
        _renderer->setNeedsRedraw();
    }
    [self setNeedsLayout];
}

- (void)layoutSubviews {
    [super layoutSubviews];
    if (!_renderer && !_renderThread) {
        return;
    }
    const double scale = self.window.screen.scale ?: self.traitCollection.displayScale;
    self.contentScaleFactor = scale > 0 ? scale : 1;
    if (_renderThread) {
        // Layout runs often; the render thread is only asked when the scale changed.
        const double renderScale = self.contentScaleFactor;
        if (renderScale != _renderScale) {
            _renderScale = renderScale;
            _renderThread->perform([renderScale](lightmorph::metal::LayerRenderer &renderer) {
                renderer.setRenderScale(renderScale);
            });
        }
    } else {
        _renderer->setRenderScale(self.contentScaleFactor);
    }
    const lightmorph::Rect bounds{0, 0, self.bounds.size.width, self.bounds.size.height};
    _root->setFrame(bounds);
    _contentWindow->setFrame(bounds);
    _windowScene->setBounds(bounds);
    [self _updateSafeAreaInsets];
    [self _updateDisplayCorners];
    if (_renderer) {
        _renderer->setNeedsRedraw();
    }
    [self _updateRenderThreadSuspension];
    [self renderIfNeeded];
}

- (void)displayLinkDidFire:(CADisplayLink *)link {
    if (![self _canRender]) {
        if (_output) {
            _output->discard();
        }
        [self _updateRenderThreadSuspension];
        return;
    }
    [self _updateRenderThreadSuspension];
    os_signpost_interval_begin(
        signpostLog(),
        OS_SIGNPOST_ID_EXCLUSIVE,
        "Tick",
        "timestamp=%.6f target=%.6f pointers=%zu",
        link.timestamp,
        link.targetTimestamp,
        _touchFrames.contactCount()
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
            [self _needsRedraw] || [self _updatesEveryFrame] || _touchFrames.contactCount() != 0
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
    // Nothing pending and nothing requested: stop ticking until a touch, a redraw request, a frame
    // completion or a layout change wakes the link, as the AppKit host does.
    if (![self _needsRedraw] && ![self _updatesEveryFrame] && _touchFrames.contactCount() == 0) {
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

- (void)_drawableDidBecomeReady {
    if (!_renderer || !_output) {
        return;
    }
    if (![self _canRender]) {
        _output->discard();
        return;
    }
    if (_renderer->needsRedraw() && _renderer->canSubmitFrame()) {
        [self renderIfNeeded];
    } else if (![self _updatesEveryFrame]) {
        _output->discard();
    }
}

- (void)renderIfNeeded {
    if ((!_renderer && !_renderThread) || !self.window || ![self _canRender] || CGRectIsEmpty(self.bounds)) {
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

- (void)cancelInput {
    _touchFrames.reset();
    if (_windowScene) {
        _windowScene->cancelAllPointers();
    }
}

// Each touches method contributes the touches it delivers; the first call of a new digitizer event also
// reads the event's touches for this view, so the event's Began and Moved touches form one frame.
- (void)_sendTouches:(NSSet<UITouch *> *)touches
               phase:(morphglass::PointerPhase)phase
               event:(UIEvent *)event {
    std::vector<morphglass::detail::TouchFrameBuilder::DeliveredTouch> delivered;
    for (UITouch *touch in touches) {
        const CGPoint point = [touch locationInView:self];
        auto kind = pointerKind(touch.type);
#if !TARGET_OS_TV
        if (kind == morphglass::PointerKind::IndirectPointer && !_drawsPointer &&
            (event.buttonMask == 0 || event.buttonMask == UIEventButtonMaskPrimary)) {
            kind = morphglass::PointerKind::Touch;
        }
#endif
        delivered.push_back(
            {(__bridge void *)touch,
             {point.x, point.y},
             touch.maximumPossibleForce > 0 ? touch.force / touch.maximumPossibleForce : 0,
             kind}
        );
        // The touch's own timestamp, so a recording relates it to the tick and frame that show it.
        os_signpost_event_emit(
            signpostLog(),
            OS_SIGNPOST_ID_EXCLUSIVE,
            "Pointer",
            "phase=%{public}s timestamp=%.6f",
            morphglass::detail::pointerPhaseName(phase),
            touch.timestamp
        );
        if (_presentationLog) {
            // Touches are handled on the next tick, which consumes the earliest pending time.
            _presentationLog->noteInput(touch.timestamp);
            _presentationLog->touchDelivered(touch.timestamp);
        }
    }
    std::vector<morphglass::detail::TouchFrameBuilder::ViewTouch> viewTouches;
    for (UITouch *touch in [event touchesForView:self]) {
        morphglass::TouchPhase touchPhase;
        switch (touch.phase) {
            case UITouchPhaseBegan:
                touchPhase = morphglass::TouchPhase::Began;
                break;
            case UITouchPhaseMoved:
                touchPhase = morphglass::TouchPhase::Moved;
                break;
            case UITouchPhaseStationary:
                touchPhase = morphglass::TouchPhase::Stationary;
                break;
            case UITouchPhaseEnded:
                touchPhase = morphglass::TouchPhase::Ended;
                break;
            case UITouchPhaseCancelled:
                touchPhase = morphglass::TouchPhase::Cancelled;
                break;
            default:
                continue;
        }
        const CGPoint point = [touch locationInView:self];
        viewTouches.push_back(
            {(__bridge void *)touch,
             touchPhase,
             {point.x, point.y},
             touch.maximumPossibleForce > 0 ? touch.force / touch.maximumPossibleForce : 0}
        );
    }
    if (auto frame = _touchFrames.touchesDelivered(phase, delivered, event.timestamp, viewTouches)) {
#if !TARGET_OS_TV
        // The event's buttons and modifier keys; UIEventButtonMask shares Morphglass's bit layout.
        if (std::any_of(frame->contacts.begin(), frame->contacts.end(), [](const auto &contact) {
                return contact.kind == morphglass::PointerKind::IndirectPointer;
            })) {
            frame->buttonMask = static_cast<morphglass::EventButtonMask>(event.buttonMask);
        }
#endif
        frame->modifierFlags = keyModifierFlags(event.modifierFlags);
        _windowScene->sendEvent(*frame);
    }
    // UIKit delivers touches once per display frame; the display link's tick renders their effect,
    // so a frame is never encoded twice for one refresh.
    [self _updateFrameRatePreference];
    [self _wakeDisplayLink];
}

#if TARGET_OS_TV
// MARK: The remote

// Morphglass moves its own focus: to the system all of the view is a single thing that has it.
- (BOOL)canBecomeFocused {
    return YES;
}

// The host draws what has the focus.
- (UIFocusEffect *)focusEffect API_AVAILABLE(tvos(15.0)) {
    return nil;
}

// A finger that slides on the remote moves the focus as its arrows do, once for each stretch.
// shortcut: the stretch is a guess, and a flick has no inertia; measure both with a remote in the hand.
- (void)_handleSwipe:(UIPanGestureRecognizer *)recognizer {
    if (recognizer.state == UIGestureRecognizerStateBegan) {
        _swipe = CGPointZero;
    }
    const CGPoint moved = [recognizer translationInView:self];
    [recognizer setTranslation:CGPointZero inView:self];
    _swipe.x += moved.x;
    _swipe.y += moved.y;
    constexpr double stretch = 320;
    const bool horizontal = std::abs(_swipe.x) > std::abs(_swipe.y);
    const double distance = horizontal ? _swipe.x : _swipe.y;
    if (std::abs(distance) < stretch) {
        return;
    }
    _swipe = CGPointZero;
    using morphglass::Key;
    const Key key =
        horizontal ? (distance > 0 ? Key::Right : Key::Left) : (distance > 0 ? Key::Down : Key::Up);
    _windowScene->dispatchKey({key, true});
    _windowScene->dispatchKey({key, false});
    [self _wakeDisplayLink];
}
#else
// The pointer over the view (UIHoverGestureRecognizer, with indirect input events): each change is a
// hover frame of the window scene, and the end or cancellation of the hover an exited one. The scene
// delivers it to Morphglass's hover recognizers through its windows' hover events.
- (void)_handleHover:(UIHoverGestureRecognizer *)recognizer {
    if (!_windowScene) {
        return;
    }
    const CGPoint point = [recognizer locationInView:self];
    _pointerLocation = point;
    morphglass::HoverFrame frame;
    frame.location = {point.x, point.y};
    frame.exited = recognizer.state == UIGestureRecognizerStateEnded ||
                   recognizer.state == UIGestureRecognizerStateCancelled ||
                   recognizer.state == UIGestureRecognizerStateFailed;
    frame.modifiers = static_cast<uint32_t>(keyModifierFlags(recognizer.modifierFlags));
    frame.buttonMask = static_cast<morphglass::EventButtonMask>(recognizer.buttonMask);
    frame.timestamp = CACurrentMediaTime();
    _windowScene->dispatchHover(frame);
    [self _wakeDisplayLink];
}

// A trackpad's or a mouse's scrolls reach Morphglass's scroll event through two pans of the host view that
// take scroll events only (maximumNumberOfTouches 0): UIKit does not publish a scroll event's type, so one
// pan allows discrete scrolls and the other continuous ones, and the pan that reports a scroll gives its
// type. The pan's translation changes become the frame's deltas; UIKit has already applied its acceleration,
// the discrete minimum and, for a continuous scroll, removed its hysteresis, so Morphglass's pan begins later
// than UIKit's by its own hysteresis. A pan does not report MayBegin. The location is the pointer's last
// hover location (the pan's moves with the deltas). Pinches and rotations reach Morphglass's transform event
// through a pinch and a rotation recognizer that take transform events only (no allowed touch types); their
// scale and rotation become the event's accumulated values.
- (void)_addIndirectInputRecognizers {
    _discreteScrollRecognizer = [[UIPanGestureRecognizer alloc] initWithTarget:self
                                                                        action:@selector(_handleScroll:)];
    _discreteScrollRecognizer.allowedScrollTypesMask = UIScrollTypeMaskDiscrete;
    _continuousScrollRecognizer = [[UIPanGestureRecognizer alloc] initWithTarget:self
                                                                          action:@selector(_handleScroll:)];
    _continuousScrollRecognizer.allowedScrollTypesMask = UIScrollTypeMaskContinuous;
    for (UIPanGestureRecognizer *pan in @[ _discreteScrollRecognizer, _continuousScrollRecognizer ]) {
        pan.maximumNumberOfTouches = 0;
        pan.cancelsTouchesInView = NO;
        pan.delaysTouchesEnded = NO;
        pan.delegate = self;
        [self addGestureRecognizer:pan];
    }
    _pinchRecognizer = [[UIPinchGestureRecognizer alloc] initWithTarget:self
                                                                 action:@selector(_handleTransform:)];
    _rotationRecognizer = [[UIRotationGestureRecognizer alloc] initWithTarget:self
                                                                       action:@selector(_handleTransform:)];
    for (UIGestureRecognizer *recognizer in @[ _pinchRecognizer, _rotationRecognizer ]) {
        recognizer.allowedTouchTypes = @[];
        recognizer.cancelsTouchesInView = NO;
        recognizer.delaysTouchesEnded = NO;
        recognizer.delegate = self;
        [self addGestureRecognizer:recognizer];
    }
}

- (BOOL)gestureRecognizer:(UIGestureRecognizer *)gestureRecognizer
    shouldRecognizeSimultaneouslyWithGestureRecognizer:(UIGestureRecognizer *)otherGestureRecognizer {
    return YES;
}

- (void)_handleScroll:(UIPanGestureRecognizer *)recognizer {
    if (!_windowScene) {
        return;
    }
    const CGPoint translation = [recognizer translationInView:self];
    if (recognizer.state == UIGestureRecognizerStateBegan) {
        _lastScrollTranslation = CGPointZero;
    }
    morphglass::ScrollFrame frame;
    const CGPoint location = _pointerLocation.value_or([recognizer locationInView:self]);
    frame.location = {location.x, location.y};
    frame.delta = {translation.x - _lastScrollTranslation.x, translation.y - _lastScrollTranslation.y};
    _lastScrollTranslation = translation;
    frame.phase = inputPhase(recognizer.state);
    const bool discrete = recognizer == _discreteScrollRecognizer;
    frame.source = discrete ? morphglass::ScrollSource::Mouse : morphglass::ScrollSource::Trackpad;
    frame.hasDigitizerSurface = !discrete;
    frame.modifiers = static_cast<uint32_t>(keyModifierFlags(recognizer.modifierFlags));
    frame.timestamp = CACurrentMediaTime();
    _windowScene->dispatchScroll(frame);
    [self _wakeDisplayLink];
}

- (void)_handleTransform:(UIGestureRecognizer *)recognizer {
    if (!_windowScene) {
        return;
    }
    morphglass::TransformFrame frame;
    const CGPoint location = [recognizer locationInView:self];
    frame.location = {location.x, location.y};
    frame.timestamp = CACurrentMediaTime();
    frame.modifiers = static_cast<uint32_t>(keyModifierFlags(recognizer.modifierFlags));
    if (recognizer == _pinchRecognizer) {
        if (recognizer.state == UIGestureRecognizerStateBegan) {
            _lastTransformScaleValue = 0;
        }
        const double value = transformScaleValueForScale(_pinchRecognizer.scale);
        frame.scalePhase = inputPhase(recognizer.state);
        frame.scaleDelta = value - _lastTransformScaleValue;
        _lastTransformScaleValue = value;
    } else {
        if (recognizer.state == UIGestureRecognizerStateBegan) {
            _lastTransformRotation = 0;
        }
        // UIRotationGestureRecognizer's rotation is clockwise positive, the event's counterclockwise.
        const double rotation = -_rotationRecognizer.rotation;
        frame.rotationPhase = inputPhase(recognizer.state);
        frame.rotationDelta = rotation - _lastTransformRotation;
        _lastTransformRotation = rotation;
    }
    _windowScene->dispatchTransform(frame);
    [self _wakeDisplayLink];
}
#endif

- (void)touchesBegan:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
    [self _sendTouches:touches phase:morphglass::PointerPhase::Began event:event];
}

- (void)touchesMoved:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
    [self _sendTouches:touches phase:morphglass::PointerPhase::Moved event:event];
}

- (void)touchesEnded:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
    [self _sendTouches:touches phase:morphglass::PointerPhase::Ended event:event];
}

- (void)touchesCancelled:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
    [self _sendTouches:touches phase:morphglass::PointerPhase::Cancelled event:event];
}

// MARK: A hardware keyboard

// Without a text that is being typed, which opens the screen's keyboard, its keys come to the first
// responder. The app makes the view it, as any other.
- (BOOL)canBecomeFirstResponder {
    return YES;
}

#if TARGET_OS_TV
- (BOOL)_dispatchPress:(UIPress *)press pressed:(BOOL)pressed {
    using morphglass::Key;
    const Key key = keyFor(press);
    [_repeatTimer invalidate];
    _repeatTimer = nil;
    [self _wakeDisplayLink];
    if (key == Key::Escape) {
        // Where there is nothing to go back to, the system leaves the application.
        return pressed && _windowScene->goBack();
    }
    if (pressed && (key == Key::Up || key == Key::Down || key == Key::Left || key == Key::Right)) {
        // The system repeats no press. As its focus does, and the kit's with a gamepad.
        __weak MorphglassHostView *weakSelf = self;
        _repeatTimer =
            [NSTimer scheduledTimerWithTimeInterval:0.1
                                            repeats:YES
                                              block:^(NSTimer *) {
                                                MorphglassHostView *view = weakSelf;
                                                if (view) {
                                                    view->_windowScene->dispatchKey({key, true, true});
                                                    [view _wakeDisplayLink];
                                                }
                                              }];
        _repeatTimer.fireDate = [NSDate dateWithTimeIntervalSinceNow:0.4];
    }
    return _windowScene->dispatchKey({key, static_cast<bool>(pressed), false, 0, ""});
}
#else
- (BOOL)_dispatchPress:(UIPress *)press pressed:(BOOL)pressed {
    if (!press.key) {
        return NO;
    }
    const auto key = keyFor(press.key.keyCode);
    const auto flags = press.key.modifierFlags;
    // What types is the system's while a text is being typed.
    if (_windowScene->textInput() && !(flags & (UIKeyModifierCommand | UIKeyModifierControl)) &&
        key != morphglass::Key::Escape && key != morphglass::Key::Tab) {
        return NO;
    }
    [self _wakeDisplayLink];
    return _windowScene->dispatchKey(
        {key,
         static_cast<bool>(pressed),
         false,
         static_cast<uint32_t>(keyModifierFlags(flags)),
         // UIKit has names for the keys without a character.
         key == morphglass::Key::Unknown ? press.key.characters.UTF8String ?: "" : ""}
    );
}
#endif

- (void)pressesBegan:(NSSet<UIPress *> *)presses withEvent:(UIPressesEvent *)event {
    NSMutableSet<UIPress *> *others = [presses mutableCopy];
    for (UIPress *press in presses) {
        if ([self _dispatchPress:press pressed:YES]) {
            [_presses addObject:press];
            [others removeObject:press];
        }
    }
    if (others.count) {
        [super pressesBegan:others withEvent:event];
    }
}

- (void)pressesEnded:(NSSet<UIPress *> *)presses withEvent:(UIPressesEvent *)event {
    NSMutableSet<UIPress *> *others = [presses mutableCopy];
    for (UIPress *press in presses) {
        [self _dispatchPress:press pressed:NO];
        if ([_presses containsObject:press]) {
            [_presses removeObject:press];
            [others removeObject:press];
        }
    }
    if (others.count) {
        [super pressesEnded:others withEvent:event];
    }
}

- (void)pressesCancelled:(NSSet<UIPress *> *)presses withEvent:(UIPressesEvent *)event {
#if TARGET_OS_TV
    [_repeatTimer invalidate];
    _repeatTimer = nil;
#endif
    [_presses minusSet:presses];
    [super pressesCancelled:presses withEvent:event];
}

- (BOOL)drawsPointer {
    return _drawsPointer;
}

// Morphglass design: UIKit draws the pointer out of process; with drawsPointer the host view's pointer
// interaction hides it (UIPointerStyle.hiddenPointerStyle) and Morphglass's windows draw their own.
- (void)setDrawsPointer:(BOOL)drawsPointer {
    if (_drawsPointer == drawsPointer) {
        return;
    }
    _drawsPointer = drawsPointer;
#if !TARGET_OS_TV
    if (@available(iOS 13.4, *)) {
        if (drawsPointer && !_hiddenPointerInteraction) {
            _hiddenPointerInteraction = [[UIPointerInteraction alloc] initWithDelegate:self];
            [self addInteraction:_hiddenPointerInteraction];
        } else if (!drawsPointer && _hiddenPointerInteraction) {
            [self removeInteraction:_hiddenPointerInteraction];
            _hiddenPointerInteraction = nil;
        }
    }
#endif
    _windowScene->setDrawsPointer(drawsPointer);
    [self _wakeDisplayLink];
}

- (BOOL)prefersPointerLocked {
    return _prefersPointerLocked;
}

#if !TARGET_OS_TV
- (UIPointerStyle *)pointerInteraction:(UIPointerInteraction *)interaction
                        styleForRegion:(UIPointerRegion *)region API_AVAILABLE(ios(13.4)) {
    return [UIPointerStyle hiddenPointerStyle];
}

- (void)_pointerLockStateDidChange:(NSNotification *)notification {
    if (@available(iOS 14.0, *)) {
        if (notification.userInfo[UIPointerLockStateSceneUserInfoKey] != self.window.windowScene) {
            return;
        }
    }
    [self _updatePointerLockState];
}

- (void)_updatePointerLockState {
    if (!_windowScene) {
        return;
    }
    BOOL locked = NO;
    if (@available(iOS 14.0, *)) {
        locked = self.window.windowScene.pointerLockState.isLocked;
    }
    if (locked != _windowScene->isPointerLocked()) {
        _windowScene->setPointerLocked(locked);
        [self _wakeDisplayLink];
    }
}
#endif

- (void)dealloc {
    [_displayLink invalidate];
#if TARGET_OS_TV
    [_repeatTimer invalidate];
#endif
    [NSNotificationCenter.defaultCenter removeObserver:self];
    if (_windowScene) {
        _windowScene->cancelAllPointers();
    }
    // Waits for the render thread to finish its frame, drain the frames in flight and destroy
    // its renderer.
    _renderThread.reset();
    if (_threadOutput) {
        _threadOutput->discard();
    }
    if (_renderer) {
        _renderer->setFrameCompletionHandler({});
        _renderer->setOutput(nullptr);
    }
    if (_output) {
        _output->discard();
    }
}

@end
