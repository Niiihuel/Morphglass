//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Platform/SDL/include/MorphglassSDLHost.h"
#include "Diagnostics/Diagnostics.h"
#include "Platform/Internal/DeviceRecovery.h"
#include "Platform/Internal/FrameTargetClock.h"
#include "Platform/SDL/Internal/AccessibilityBridge.h"
#include "Platform/SDL/Internal/FileDialogs.h"
#include "Platform/SDL/Internal/SystemPreferences.h"
#include "Platform/Web/Internal/WheelEventInterpreter.h"
#include "Morphglass/Application/Television.h"
#include "Morphglass/Application/Application.h"
#include "Morphglass/Application/Pasteboard.h"
#include "Morphglass/Events/InputEvents.h"
#include "Source/Application/Internal/GlobalState.h"
#include "Source/Images/Internal/EncodedImageSource.h"
#include "Vulkan/Device.h"
#include "Vulkan/FrozenInput.h"
#include "Vulkan/LayerRenderer.h"
#include "Vulkan/RenderOutput.h"
#include "Vulkan/RenderThread.h"
#include "Vulkan/SystemDrivers.h"
#if defined(MORPHGLASS_WAYLAND)
#include "Wayland/CompositorDrivers.h"
#include "Wayland/FramePacer.h"
#include "Wayland/VideoSurface.h"
#endif
#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <filesystem>
#include <mutex>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>
#if defined(__linux__)
#include <pthread.h>
#endif

namespace morphglass {

namespace {
constexpr const char *logCategory = "MorphglassSDL";
constexpr int64_t mousePointer = -1;

// While it lives, Vulkan loads no driver but the one of the GPU that the system draws with, which is also the one it
// chooses. It does nothing when the system does not say, or the environment asks for a GPU.
class SystemDriversOnly {
public:
    SystemDriversOnly() {
        const char *driver = SDL_GetCurrentVideoDriver();
        const std::string_view name = driver ? driver : "";
#if defined(MORPHGLASS_WAYLAND)
        if (name == "wayland") {
            if (auto *display = static_cast<wl_display *>(SDL_GetPointerProperty(
                    SDL_GetGlobalProperties(), SDL_PROP_GLOBAL_VIDEO_WAYLAND_WL_DISPLAY_POINTER, nullptr
                ))) {
                filter = lightmorph::wayland::compositorDrivers(display);
            }
        }
#endif
        if (name == "x11" || name == "windows") {
            filter = lightmorph::vulkan::systemDrivers();
        }
        // shortcut: before glibc 2.41 no other thread may read the environment meanwhile; if an application has one
        // that does as it opens a window, use VK_LUNARG_direct_driver_loading.
        if (filter && !set(filter->variable, filter->drivers.c_str())) {
            filter.reset();
        }
    }

    ~SystemDriversOnly() {
        clear();
    }

    SystemDriversOnly(const SystemDriversOnly &) = delete;

    SystemDriversOnly &operator=(const SystemDriversOnly &) = delete;

    // Every driver can be loaded again, also by what the application launches. Whether some could not.
    bool clear() {
        if (!filter) {
            return false;
        }
        set(filter->variable, nullptr);
        filter.reset();
        return true;
    }

private:
    static bool set(const char *variable, const char *value) {
#if defined(_WIN32)
        // Also changes the environment of the process, which the loader reads. An empty value removes it.
        return _putenv_s(variable, value ? value : "") == 0;
#else
        return (value ? setenv(variable, value, 1) : unsetenv(variable)) == 0;
#endif
    }

    std::optional<lightmorph::vulkan::DriverFilter> filter;
};

// Seconds since SDL started, the timebase of SDL's event timestamps.
// The user's folder for what can be made again, shared by every application of Morphglass. Empty without one.
std::filesystem::path cacheDirectory() {
#if defined(_WIN32)
    const char *base = std::getenv("LOCALAPPDATA");
    const std::filesystem::path root = base ? base : "";
#else
    // The XDG specification ignores a relative path.
    const char *base = std::getenv("XDG_CACHE_HOME");
    std::filesystem::path root = base ? base : "";
    if (!root.is_absolute()) {
        const char *home = std::getenv("HOME");
        root = home && *home ? std::filesystem::path(home) / ".cache" : "";
    }
#endif
    return root.is_absolute() ? root / "morphglass" : std::filesystem::path();
}

double now() {
    return static_cast<double>(SDL_GetTicksNS()) * 1e-9;
}

uint32_t modifierBits(SDL_Keymod state) {
    return ((state & SDL_KMOD_SHIFT) ? Shift : 0) | ((state & SDL_KMOD_CTRL) ? ControlModifier : 0) |
           ((state & SDL_KMOD_ALT) ? Option : 0) | ((state & SDL_KMOD_GUI) ? Command : 0) |
           ((state & SDL_KMOD_CAPS) ? CapsLock : 0);
}

Key keyForKeycode(SDL_Keycode code) {
    switch (code) {
        case SDLK_ESCAPE:
        case SDLK_AC_BACK:
            return Key::Escape;
        case SDLK_SELECT:
        case SDLK_RETURN:
        case SDLK_KP_ENTER:
            return Key::Return;
        case SDLK_SPACE:
            return Key::Space;
        case SDLK_TAB:
            return Key::Tab;
        case SDLK_LEFT:
            return Key::Left;
        case SDLK_RIGHT:
            return Key::Right;
        case SDLK_UP:
            return Key::Up;
        case SDLK_DOWN:
            return Key::Down;
        case SDLK_BACKSPACE:
            return Key::Delete;
        case SDLK_DELETE:
            return Key::ForwardDelete;
        case SDLK_PAGEUP:
            return Key::PageUp;
        case SDLK_PAGEDOWN:
            return Key::PageDown;
        case SDLK_HOME:
            return Key::Home;
        case SDLK_END:
            return Key::End;
        case SDLK_MENU:
        case SDLK_APPLICATION:
            return Key::Menu;
        case SDLK_MEDIA_PLAY_PAUSE:
            return Key::PlayPause;
        default:
            return Key::Unknown;
    }
}

Key keyForGamepadButton(uint8_t button) {
    switch (button) {
        case SDL_GAMEPAD_BUTTON_SOUTH:
            return Key::Return;
        case SDL_GAMEPAD_BUTTON_EAST:
            return Key::Escape;
        case SDL_GAMEPAD_BUTTON_DPAD_LEFT:
            return Key::Left;
        case SDL_GAMEPAD_BUTTON_DPAD_RIGHT:
            return Key::Right;
        case SDL_GAMEPAD_BUTTON_DPAD_UP:
            return Key::Up;
        case SDL_GAMEPAD_BUTTON_DPAD_DOWN:
            return Key::Down;
        default:
            return Key::Unknown;
    }
}

enum class PointerShape { Arrow, Text, OpenHand, ClosedHand };

// The hands that drag, which SDL does not have, are those of the pointers' theme. The hand of a link without them.
SDL_Cursor *createHandCursor(const char *name) {
    SDL_Cursor *cursor = nullptr;
#if defined(__linux__)
    // XcursorImage, in a library that whoever has a theme has.
    struct Image {
        unsigned int version, size, width, height, left, top, delay;
        uint32_t *pixels;
    };
    SDL_SharedObject *library = SDL_LoadObject("libXcursor.so.1");
    const auto load = library ? reinterpret_cast<Image *(*)(const char *, const char *, int)>(
                                    SDL_LoadFunction(library, "XcursorLibraryLoadImage")
                                )
                              : nullptr;
    const auto destroy =
        library ? reinterpret_cast<void (*)(Image *)>(SDL_LoadFunction(library, "XcursorImageDestroy")) : nullptr;
    SDL_Surface *surface = nullptr;
    lightmorph::Point spot;
    const char *setting = std::getenv("XCURSOR_SIZE");
    const int size = setting ? std::clamp(std::atoi(setting), 16, 256) : 24;
    // The second is for screens with two pixels in each point.
    for (int scale = 1; load && destroy && scale <= 2; ++scale) {
        Image *image = load(name, std::getenv("XCURSOR_THEME"), size * scale);
        if (!image) {
            break;
        }
        const auto width = static_cast<int>(image->width);
        const auto height = static_cast<int>(image->height);
        if (SDL_Surface *copy = SDL_CreateSurface(width, height, SDL_PIXELFORMAT_ARGB8888)) {
            for (int y = 0; y < height; ++y) {
                auto *row = reinterpret_cast<uint32_t *>(static_cast<uint8_t *>(copy->pixels) + y * copy->pitch);
                for (int x = 0; x < width; ++x) {
                    // SDL multiplies the colors by the alpha itself.
                    const uint32_t pixel = image->pixels[y * width + x];
                    const uint32_t alpha = pixel >> 24;
                    row[x] = alpha << 24;
                    for (int shift = 0; alpha != 0 && shift < 24; shift += 8) {
                        row[x] |= std::min((pixel >> shift & 0xff) * 255 / alpha, 255u) << shift;
                    }
                }
            }
            if (surface) {
                SDL_AddSurfaceAlternateImage(surface, copy);
                SDL_DestroySurface(copy);
            } else {
                surface = copy;
                spot = {static_cast<double>(image->left), static_cast<double>(image->top)};
            }
        }
        destroy(image);
    }
    if (surface) {
        cursor = SDL_CreateColorCursor(surface, static_cast<int>(spot.x), static_cast<int>(spot.y));
        SDL_DestroySurface(surface);
    }
    if (library) {
        SDL_UnloadObject(library);
    }
#else
    static_cast<void>(name);
#endif
    return cursor ? cursor : SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_POINTER);
}

// How long a direction of a gamepad is held before it repeats, and how often it does then.
constexpr double repeatDelay = 0.4;
constexpr double repeatInterval = 0.1;

// The character a key types with the modifiers down; empty for keys that type none.
std::string charactersForKey(const SDL_KeyboardEvent &event) {
    const SDL_Keycode code = SDL_GetKeyFromScancode(event.scancode, event.mod, false);
    if (code < 0x20 || code == SDLK_DELETE || (code & (SDLK_SCANCODE_MASK | SDLK_EXTENDED_MASK))) {
        return {};
    }
    char buffer[5] = {};
    SDL_UCS4ToUTF8(code, buffer);
    return buffer;
}

// The UTF-16 offset of a UTF-8 text's character, as SDL counts them; the text's end past the last one.
size_t utf16Offset(const char *text, int character) {
    size_t offset = 0;
    for (; *text; ++text) {
        const auto byte = static_cast<unsigned char>(*text);
        if ((byte & 0xC0) == 0x80) {
            continue;
        }
        if (character-- == 0) {
            break;
        }
        offset += byte >= 0xF0 ? 2 : 1;
    }
    return offset;
}

EventButtonMask buttonMask(SDL_MouseButtonFlags buttons) {
    return static_cast<EventButtonMask>(
        ((buttons & SDL_BUTTON_LMASK) ? static_cast<int>(EventButtonMask::Primary) : 0) |
        ((buttons & SDL_BUTTON_RMASK) ? static_cast<int>(EventButtonMask::Secondary) : 0)
    );
}

// Milliseconds and work of every frame, as comma-separated values in the file that MORPHGLASS_FRAME_LOG
// names.
class FrameLog {
    public:
    explicit FrameLog(lightmorph::vulkan::LayerRenderer &renderer) {
        const char *path = std::getenv("MORPHGLASS_FRAME_LOG");
        file_.reset(path ? std::fopen(path, "w") : nullptr);
        renderer.setRecordsFrameMetrics(file_ != nullptr);
        if (!file_) {
            return;
        }
        std::fputs(
            "time,update,analysis,resources,atlas,compose,encode,gpu,layers,changed,pixels,draws,passes,"
            "rasters,"
            "rasterized,repacks\n",
            file_.get()
        );
        renderer.setRecordsGPUTimestamps(true);
        renderer.setCompletedFrameMetricsHandler([this](const lightmorph::FrameMetrics &frame) {
            write(frame);
        });
    }

    void updated(double start) {
        update_ = (now() - start) * 1000;
    }

    private:
    struct Close {
        void operator()(std::FILE *file) const {
            std::fclose(file);
        }
    };

    void write(const lightmorph::FrameMetrics &frame) {
        std::fprintf(
            file_.get(),
            "%.4f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu\n",
            now(),
            update_.load(),
            frame.analysisMS,
            frame.resourcesMS,
            frame.atlasMS,
            frame.composeMS,
            frame.encodeMS,
            frame.gpuMS,
            static_cast<unsigned long long>(frame.analyzedLayers),
            static_cast<unsigned long long>(frame.recomputedLayers),
            static_cast<unsigned long long>(frame.damageDrawnPixels),
            static_cast<unsigned long long>(frame.compositeDrawCalls),
            static_cast<unsigned long long>(frame.renderEncoders),
            static_cast<unsigned long long>(frame.atlasRasterAttempts),
            static_cast<unsigned long long>(frame.atlasRasterPixels),
            static_cast<unsigned long long>(frame.atlasRebuilds)
        );
    }

    std::unique_ptr<std::FILE, Close> file_;
    // Of the frame before the one that completes, at most.
    std::atomic<double> update_ = 0;
};
} // namespace

struct SDLHost::State {
    SDL_Window *window = nullptr;
    bool ownsWindow = false;
    bool initialized = false;
    lightmorph::vulkan::Device::Options deviceOptions;
    std::shared_ptr<lightmorph::vulkan::Device> device;
    bool isTransparent = false;
    bool drawsOnThread = false;
    // Whether the graphics card was reset or taken away, or the window's surface was, which the thread that
    // draws finds out. Until `recoveryDate` nothing draws: neither `renderThread` nor `renderer` is there.
    std::atomic<bool> isLost = false;
    detail::DeviceRecovery recovery;
    std::optional<double> recoveryDate;
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    std::shared_ptr<lightmorph::vulkan::WindowOutput> output;
#if defined(MORPHGLASS_WAYLAND)
    // On Wayland, the compositor says when to draw.
    std::unique_ptr<lightmorph::wayland::FramePacer> pacer;
    // Shows the videos that nothing covers without drawing them, where the compositor can.
    std::shared_ptr<lightmorph::wayland::VideoSurface> videoSurface;
#endif
    std::unique_ptr<FrameLog> log;
    // Draws what the main thread commits, on a thread of its own that the renderer, the output, the pacer and
    // the video's surface belong to. Null where a registered factory cannot run there: `renderer` then draws
    // on the main thread.
    std::unique_ptr<lightmorph::vulkan::RenderThread> renderThread;
    std::unique_ptr<lightmorph::vulkan::LayerRenderer> renderer;
    std::shared_ptr<WindowScene> windowScene;
    std::shared_ptr<Window> contentWindow;
    detail::Subscription glassTint;

    std::optional<UserInterfaceStyle> appearanceOverride;
    bool isTelevision = false;
    Pipelines pipelines = Pipelines::All;
    // The button of a gamepad that is down, and when it repeats.
    Key heldKey = Key::Unknown;
    double repeatTime = 0;
    detail::SystemPreferences preferences = detail::systemPreferences();
    int pixelWidth = 0;
    int pixelHeight = 0;
    double displayScale = 0;
    lightmorph::Size size;
    double frameInterval = 1.0 / 60.0;
    static constexpr double displaySilence = 1;
    bool scrollsInPoints = false;

    detail::FrameTargetClock frameClock;
    std::atomic<bool> frameNeeded = true;
    // Whether the main thread sleeps until something happens.
    std::atomic<bool> waitsForEvent = false;

    // What the thread that draws has done.
    struct Progress {
        std::mutex mutex;
        std::condition_variable changed;
        // The last commit that it is done with, and the last one that a presented frame shows.
        uint64_t finished = 0;
        uint64_t presented = 0;
    };

    Progress progress;
    // Only it uses these: its renderer, whether it began a frame in the turn it is in, whether it presented
    // it, and whether the window has a size that no frame has.
    lightmorph::vulkan::LayerRenderer *threadRenderer = nullptr;
    bool beganFrame = false;
    bool presentedFrame = false;
    bool hasNewSize = false;
    // `renderThread` while it is whole.
    std::atomic<lightmorph::vulkan::RenderThread *> committer = nullptr;
    // The commit that the main thread made last and the one before, with the time when it began each, and the
    // last one whose frame the compositor has taken.
    uint64_t committed = 0;
    uint64_t committedBefore = 0;
    double commitTime = 0;
    double commitTimeBefore = 0;
    uint64_t displayed = 0;
    double displayTime = 0;
    // The frames to go on overlapping for since one came a refresh late: those that take about a refresh are
    // late now and then, and each return to waiting for the display costs one.
    static constexpr int overlapAfterLate = 30;
    int overlap = 0;
    // Whether the thread that draws has something to tell the scene.
    std::atomic<bool> hasNotifications = false;
    // Whether it could not present a frame, which the next `draw` asks for again.
    std::atomic<bool> hasFailedFrame = false;
    // Whether the window has a size that no frame has shown.
    bool isResized = false;
    // While no frame is needed before a timer fires, such as a caret's: when it does.
    std::optional<double> timerDate;
    bool visible = false;
    bool drawing = false;
    // Measured from the last frame, even when events keep waking the window.
    std::optional<double> settleAt;
    static constexpr double settlingTime = 2;
    bool closed = false;

    struct Contact {
        int64_t pointer = 0;
        TouchContact contact;
        // Whether the scene has not updated since the contact began.
        bool isNew = true;
    };

    std::vector<Contact> contacts;
    // Where each pointer moved last, until the scene hears of it.
    std::vector<SDL_Event> movements;
    double lastDrawTime = 0;
    double lastPresentTime = 0;
    uint64_t nextIdentifier = 0;
    EventButtonMask buttons = EventButtonMask::None;
    lightmorph::Point mouseLocation;
    // What another application drops, which comes one by one.
    std::vector<DragItem> droppedItems;
    SDL_MouseButtonFlags mouseButtons = 0;
    double lastInputTime = 0;
    detail::WheelEventInterpreter wheelInterpreter;
    double lastSmoothScrollTime = -1;
    double pinchScale = 1;

    // The scene's text input the window's was turned on for, and what it was told of it.
    std::weak_ptr<TextInput> textInput;
    bool textInputActive = false;
    bool textInputSecure = false;
    // Whether the input method was composing in it when it last said something.
    bool composing = false;
    SDL_Rect textInputArea{};
    std::optional<detail::AccessibilityBridge> accessibility;
    SDL_Cursor *textCursor = nullptr;
    SDL_Cursor *openHandCursor = nullptr;
    SDL_Cursor *closedHandCursor = nullptr;
    PointerShape pointerShape = PointerShape::Arrow;

    ~State() {
        if (windowScene) {
            windowScene->setAccessibilityAnnouncementHandler({});
        }
        accessibility.reset();
        SDL_RemoveEventWatch(&State::eventWatch, this);
        if (initialized) {
            detail::disconnectFileDialogs();
            Pasteboard::general().setSystem({}, {});
            Application::setURLOpener({});
            for (SDL_Cursor *cursor : {textCursor, openHandCursor, closedHandCursor}) {
                SDL_DestroyCursor(cursor);
            }
        }
        stopDrawing();
        // Views may own resources of the device.
        contentWindow.reset();
        windowScene.reset();
        device.reset();
        if (ownsWindow) {
            SDL_DestroyWindow(window);
        }
        if (initialized) {
            // Closes the gamepads too.
            SDL_QuitSubSystem(isTelevision ? SDL_INIT_GAMEPAD | SDL_INIT_VIDEO : SDL_INIT_VIDEO);
        }
    }

    bool fail(const char *what) {
        LIGHTMORPH_REPORT_ERROR(logCategory, what, ": ", SDL_GetError());
        return false;
    }

    // Any source of change calls this, on any thread; the loop sleeps while nothing is pending. SDL runs what
    // other threads leave for the main one (SDL_RunOnMainThread) while it waits, and goes on waiting.
    void wake() {
        if (!frameNeeded.exchange(true)) {
            endWait();
        }
    }

    // Any thread. Pushes nothing to a main thread that is awake: it looks again before it sleeps, and SDL
    // holds a lock during `eventWatch`, which waits for the thread that draws.
    void endWait() {
        if (waitsForEvent.exchange(false)) {
            SDL_Event event{};
            event.type = SDL_EVENT_USER;
            SDL_PushEvent(&event);
        }
    }

    // `isOver` says whether what would end the wait has happened already.
    template <typename Condition> bool waitForEvent(SDL_Event &event, double seconds, Condition &&isOver) {
        waitsForEvent = true;
        const bool received =
            isOver() ? SDL_PollEvent(&event)
                     : SDL_WaitEventTimeout(&event, static_cast<Sint32>(std::ceil(seconds * 1000)));
        waitsForEvent = false;
        return received;
    }

    // Runs `task` where the drawing is done, before the next frame. Not while the device is being replaced:
    // the new renderer gets everything again.
    void perform(std::function<void(lightmorph::vulkan::LayerRenderer &)> task) {
        if (renderThread) {
            renderThread->perform(std::move(task));
        } else if (renderer) {
            task(*renderer);
        }
    }

    void preparePipelines() {
        if (pipelines != Pipelines::OnDemand) {
            perform([this](lightmorph::vulkan::LayerRenderer &drawing) {
                drawing.prepare(output->format(), pipelines == Pipelines::FirstFrame);
            });
        }
    }

    void setNeedsRedraw() {
        perform([](lightmorph::vulkan::LayerRenderer &drawing) { drawing.setNeedsRedraw(); });
    }

    void configure(lightmorph::vulkan::LayerRenderer &drawing) {
        drawing.setOutput(output);
#if defined(MORPHGLASS_WAYLAND)
        drawing.setVideoPresenter(videoSurface);
#endif
        log = std::make_unique<FrameLog>(drawing);
    }

    // Everything that draws, but the device: it stays, for `SDLHost::device`, until there is another.
    void stopDrawing() {
        committer = nullptr;
        renderThread.reset();
        renderer.reset();
#if defined(MORPHGLASS_WAYLAND)
        videoSurface.reset();
        pacer.reset();
#endif
        if (output) {
            output->detachWindow();
            output.reset();
        }
        if (surface != VK_NULL_HANDLE) {
            SDL_Vulkan_DestroySurface(device->instance(), surface, nullptr);
            surface = VK_NULL_HANDLE;
        }
        // The commits of the next thread are counted from the first again.
        progress.finished = progress.presented = 0;
        committed = committedBefore = displayed = 0;
        overlap = 0;
        hasNotifications = false;
        hasFailedFrame = false;
        isLost = false;
    }

    // Takes note of a device that has to be replaced, on the thread that draws.
    void checkDevice(const lightmorph::vulkan::LayerRenderer &drawing) {
        if ((drawing.device().isLost() ||
             output->status() == lightmorph::vulkan::OutputStatus::SurfaceLost) &&
            !isLost.exchange(true)) {
            wake();
        }
    }

    // Replaces a device that was lost, with all that draws. The scene goes on without it until one is made.
    void recoverDevice() {
        if (isLost) {
            stopDrawing();
            recoveryDate = recovery.nextAttempt(now());
        }
        if (!recoveryDate || now() < *recoveryDate) {
            return;
        }
        if (!makeOutput()) {
            stopDrawing();
            recoveryDate = recovery.nextAttempt(now());
            return;
        }
        recoveryDate.reset();
        makeRenderer();
        sizeOutput();
        preparePipelines();
    }

    void makeRenderer() {
        if (!drawsOnThread) {
            renderer = std::make_unique<lightmorph::vulkan::LayerRenderer>(device);
            configure(*renderer);
            renderer->setLayer(windowScene->layer());
            renderer->setRedrawHandler([this] { wake(); });
            return;
        }
        lightmorph::vulkan::RenderThread::Hooks hooks;
#if defined(__linux__)
        hooks.begin = [] { pthread_setname_np(pthread_self(), "Morphglass draw"); };
#endif
        hooks.turn = [this](const std::function<void()> &work) {
            beganFrame = false;
            presentedFrame = false;
            work();
            finishTurn();
        };
        hooks.drawing = [this](lightmorph::vulkan::LayerRenderer &) {
            beganFrame = true;
            beginPacedFrame();
        };
        hooks.rendered = [this](lightmorph::vulkan::LayerRenderer &) { presentedFrame = true; };
        renderThread = std::make_unique<lightmorph::vulkan::RenderThread>(
            device,
            [this](lightmorph::vulkan::LayerRenderer &drawing) {
                configure(drawing);
                threadRenderer = &drawing;
            },
            std::move(hooks)
        );
        renderThread->setNotificationHandler([this] {
            hasNotifications = true;
            wake();
        });
        renderThread->setCommitRequestHandler([this] { wake(); });
        renderThread->setLayer(windowScene->layer());
        committer = renderThread.get();
    }

    // On the thread that draws: tells the main one that it can go on, unless the display is to say it.
    void finishTurn() {
        const auto *commits = committer.load();
        if (!commits) {
            return;
        }
        checkDevice(*threadRenderer);
        const uint64_t commit = commits->appliedCommitVersion();
        const bool failed = beganFrame && !presentedFrame;
        if (failed) {
            cancelPacedFrame();
        }
        {
            std::lock_guard lock(progress.mutex);
            if (presentedFrame) {
                progress.presented = commit;
            } else if (failed || !threadRenderer->needsRedraw()) {
                progress.finished = commit;
            }
        }
        progress.changed.notify_all();
        if (presentedFrame) {
            if (!isPaced() && !hasNewSize) {
                // Until the window has an image for the next frame, which the main thread begins only then:
                // what it hears until that moment is in it. Not while the window changes size: the next
                // one, which comes with images of its own, would wait too.
                threadRenderer->waitForOutput();
            }
            hasNewSize = false;
            std::lock_guard lock(progress.mutex);
            progress.finished = commit;
        }
        if (failed && threadRenderer->needsRedraw()) {
            hasFailedFrame = true;
            wake();
        }
        if (frameNeeded) {
            endWait();
        }
    }

    bool isPaced() const {
#if defined(MORPHGLASS_WAYLAND)
        return pacer != nullptr;
#else
        return false;
#endif
    }

    enum class FrameState { Awaited, Done, Skipped };

    // Whether the scene can make the frame after the last commit's, which was `Skipped` when nothing of it is
    // seen or the window did not take it. It waits for the display, so that a frame has the newest input;
    // but one that takes longer than a refresh to lay out and draw does not cost the next refresh too: that
    // one's is laid out while it is drawn. So it goes while the graphics card ends them late, with one frame
    // on its way at most.
    FrameState frameState() {
        std::lock_guard lock(progress.mutex);
        const bool isPresented = progress.presented >= committed;
        const bool isFinished = progress.finished >= committed;
        if (isFinished && !isPresented) {
            return FrameState::Skipped;
        }
        const double passed = now() - lastDrawTime;
        const bool isLate =
            passed >= frameInterval && !isPresented && renderThread->appliedCommitVersion() >= committed;
        // One for each refresh: as the display answers, or when it has nothing to answer.
        const bool overlaps = overlap > 0 && displayed >= committedBefore &&
                              (displayTime > lastDrawTime || passed >= frameInterval);
        // The display may never answer for a window that is not seen.
        return (isPaced() ? displayed >= committed || overlaps : isFinished) || isLate ||
                       passed >= displaySilence
                   ? FrameState::Done
                   : FrameState::Awaited;
    }

    // While the window changes size nothing else may happen to it before its frame is there, but a thread
    // that the system holds does not hold the window with it.
    void waitForPresentation() {
        std::unique_lock lock(progress.mutex);
        progress.changed.wait_for(lock, std::chrono::milliseconds(100), [this] {
            return progress.presented >= committed || progress.finished >= committed;
        });
    }

    template <typename Body> void dispatch(Body &&body) {
        try {
            body();
        } catch (const std::exception &error) {
            LIGHTMORPH_REPORT_ERROR(logCategory, "Event dispatch failed: ", error.what());
        }
        wake();
    }

    // The device and the window's output on it, for a window of `pixelWidth` by `pixelHeight`.
    bool makeOutput() {
        if (deviceOptions.prefersLowPower) {
            return openOutput();
        }
        SystemDriversOnly drivers;
        return openOutput() || (drivers.clear() && openOutput());
    }

    bool openOutput() {
        auto made = lightmorph::vulkan::Device::create(deviceOptions);
        if (!made) {
            return fail("No Vulkan device can present to the window");
        }
        device = std::move(made);
        if (!SDL_Vulkan_CreateSurface(window, device->instance(), nullptr, &surface)) {
            return fail("SDL cannot present with Vulkan");
        }
        output = std::make_shared<lightmorph::vulkan::WindowOutput>(*device);
        output->setOpaque(!isTransparent);
#if defined(MORPHGLASS_WAYLAND)
        const SDL_PropertiesID properties = SDL_GetWindowProperties(window);
        auto *display = static_cast<wl_display *>(
            SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_WAYLAND_DISPLAY_POINTER, nullptr)
        );
        auto *windowSurface = static_cast<wl_surface *>(
            SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_WAYLAND_SURFACE_POINTER, nullptr)
        );
        if (display && windowSurface) {
            // The display's answer ends the main thread's sleep by itself, beside its input.
            pacer = std::make_unique<lightmorph::wayland::FramePacer>(
                display,
                windowSurface,
                drawsOnThread ? std::function<void(uint64_t)>([this](uint64_t commit) {
                    displayed = commit;
                    displayTime = now();
                    const double began = commit > committedBefore ? commitTime : commitTimeBefore;
                    if (displayTime - began > 1.5 * frameInterval) {
                        overlap = overlapAfterLate;
                    } else if (overlap > 0) {
                        --overlap;
                    }
                    if (frameNeeded) {
                        endWait();
                    }
                })
                              : nullptr
            );
            output->setPacedByHost(true);
            videoSurface = lightmorph::wayland::VideoSurface::create(display, windowSurface, *pacer);
        }
#endif
        return output->attachSurface(surface, pixelWidth, pixelHeight);
    }

    // The window is hidden until its controller is laid out: accessibility adapters must exist before a
    // window first shows, and the first frame then has its content.
    bool open(const Options &options) {
        // Fields show the text being composed; the input method shows its candidates.
        SDL_SetHint(SDL_HINT_IME_IMPLEMENTED_UI, "composition");
#ifdef __linux__
        // SDL prefers X11 where the compositor has no fifo-v1, for its pace, and there a scaled pointer is blurry. The host
        // paces its own frames. An app's own hint and `SDL_VIDEO_DRIVER` go first.
        SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "wayland,x11,kmsdrm", SDL_HINT_DEFAULT);
#endif
        if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
            return fail("SDL cannot use the display");
        }
        initialized = true;
        textCursor = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_TEXT);
        openHandCursor = createHandCursor("grab");
        closedHandCursor = createHandCursor("grabbing");
        Application::setURLOpener([](const std::string &url) {
            if (SDL_OpenURL(url.c_str())) {
                return true;
            }
            LIGHTMORPH_REPORT_ERROR(logCategory, "SDL cannot open an address: ", SDL_GetError());
            return false;
        });
        Pasteboard::general().setSystem(
            [](const std::string &text) {
                if (!SDL_SetClipboardText(text.c_str())) {
                    LIGHTMORPH_REPORT_ERROR(logCategory, "SDL cannot set the clipboard: ", SDL_GetError());
                }
            },
            [](const Pasteboard::Completion &completion) {
                char *text = SDL_GetClipboardText();
                std::string copy = text ? text : "";
                SDL_free(text);
                completion(std::move(copy));
            },
            SDL_HasClipboardText
        );
        appearanceOverride = options.appearanceOverride;
        isTelevision = options.isTelevision;
        pipelines = options.pipelines;
        if (isTelevision && !SDL_InitSubSystem(SDL_INIT_GAMEPAD)) {
            LIGHTMORPH_REPORT_ERROR(logCategory, "SDL cannot use gamepads: ", SDL_GetError());
        }
        window = options.window;
        if (!window) {
            const SDL_PropertiesID properties = SDL_CreateProperties();
            SDL_SetStringProperty(properties, SDL_PROP_WINDOW_CREATE_TITLE_STRING, options.title.c_str());
            SDL_SetNumberProperty(
                properties, SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER, static_cast<int>(options.size.width)
            );
            SDL_SetNumberProperty(
                properties, SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER, static_cast<int>(options.size.height)
            );
            SDL_SetNumberProperty(
                properties,
                SDL_PROP_WINDOW_CREATE_FLAGS_NUMBER,
                SDL_WINDOW_VULKAN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_HIDDEN
            );
            window = createWindow(properties);
            SDL_DestroyProperties(properties);
            if (!window) {
                return fail("SDL cannot create a window");
            }
            ownsWindow = true;
        }
        detail::connectFileDialogs(window, [this](const std::function<void()> &body) { dispatch(body); });
        isTransparent = (SDL_GetWindowFlags(window) & SDL_WINDOW_TRANSPARENT) != 0;
        // On Wayland a window's size is already in points; on Windows and X11 it is in pixels.
        const double windowUnitsPerPoint =
            SDL_GetWindowDisplayScale(window) / SDL_GetWindowPixelDensity(window);
        if (ownsWindow && std::isfinite(windowUnitsPerPoint) && std::abs(windowUnitsPerPoint - 1) > 1e-3) {
            SDL_SetWindowSize(
                window,
                static_cast<int>(std::lround(options.size.width * windowUnitsPerPoint)),
                static_cast<int>(std::lround(options.size.height * windowUnitsPerPoint))
            );
            SDL_SyncWindow(window);
        }
        const char *driver = SDL_GetCurrentVideoDriver();
        scrollsInPoints = driver && std::strcmp(driver, "wayland") == 0;

        deviceOptions.enablesValidation = options.enablesValidation;
        deviceOptions.prefersLowPower = options.prefersLowPower;
        Uint32 count = 0;
        const char *const *extensions = SDL_Vulkan_GetInstanceExtensions(&count);
        if (!extensions) {
            return fail("SDL cannot present with Vulkan");
        }
        deviceOptions.surfaceInstanceExtensions.assign(extensions, extensions + count);
        // With a surface of its own, for the instance outlives a device that cannot be made.
        deviceOptions.supportsPresentation =
            [this](VkInstance instance, VkPhysicalDevice candidate, uint32_t queueFamily) {
                VkSurfaceKHR trial = VK_NULL_HANDLE;
                VkBool32 supported = VK_FALSE;
                if (!SDL_Vulkan_CreateSurface(window, instance, nullptr, &trial)) {
                    return false;
                }
                const VkResult result =
                    vkGetPhysicalDeviceSurfaceSupportKHR(candidate, queueFamily, trial, &supported);
                SDL_Vulkan_DestroySurface(instance, trial, nullptr);
                return result == VK_SUCCESS && supported;
            };
        deviceOptions.pipelineCacheDirectory = cacheDirectory();
        const char *thread = std::getenv("MORPHGLASS_RENDER_THREAD");
        drawsOnThread = lightmorph::vulkan::registeredFactoriesAcceptFrozenInput() &&
                        !(thread && std::strcmp(thread, "0") == 0);
        SDL_GetWindowSizeInPixels(window, &pixelWidth, &pixelHeight);
        if (!makeOutput()) {
            return false;
        }

        windowScene = std::make_shared<WindowScene>();
        // What no window covers shows black, matching the other platform hosts, unless the window is
        // transparent.
        windowScene->layer()->setBackgroundColor({0, 0, 0, isTransparent ? 0.0f : 1.0f});
        windowScene->setMediaTimeSource(&now);
        windowScene->setSafeAreaInsets(isTelevision ? television::safeAreaInsets : options.safeAreaInsets);
        windowScene->setPointerLockRequestHandler([this](bool prefers) {
            SDL_SetWindowRelativeMouseMode(window, prefers);
            dispatch([&] { windowScene->setPointerLocked(SDL_GetWindowRelativeMouseMode(window)); });
        });
        windowScene->setDrawnPointerRequestHandler([this](bool) { setDrawsPointer(true); });
        contentWindow = std::make_shared<Window>();
        // Some views find their glass as they are laid out.
        glassTint = detail::GlobalState::shared().observeGlassTintAmount([this] {
            const auto layOut = [](const auto &self, View &view) -> void {
                view.setNeedsLayout();
                for (const auto &each : view.subviews()) {
                    self(self, *each);
                }
            };
            dispatch([&] {
                for (const auto &window : windowScene->windows()) {
                    layOut(layOut, *window);
                }
            });
        });
        windowScene->addWindow(contentWindow);

        makeRenderer();
        updateDisplay();
        updateGeometry(true);
        preparePipelines();
        accessibility.emplace(window, [this] { wake(); });
        windowScene->setAccessibilityAnnouncementHandler([this](const std::string &announcement) {
            accessibility->announce(announcement);
        });
        SDL_AddEventWatch(&State::eventWatch, this);
        return true;
    }

    // Morphglass draws the pointer only while the content asks for it, and a touch turns it off.
    void setDrawsPointer(bool mouse) {
        const bool draws = mouse && windowScene->prefersDrawnPointer();
        if (draws == windowScene->drawsPointer()) {
            return;
        }
        draws ? SDL_HideCursor() : SDL_ShowCursor();
        dispatch([&] { windowScene->setDrawsPointer(draws); });
    }

    void updateDisplay() {
        const SDL_DisplayMode *mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window));
        const double rate = mode && mode->refresh_rate > 0 ? mode->refresh_rate : 60;
        frameInterval = 1 / rate;
        windowScene->setMaximumFramesPerSecond(static_cast<int>(std::lround(rate)));
    }

    // From 700 points wide the scene has the Mac's idiom, as in the AppKit host, and a regular width, and the
    // phone's when narrower: Morphglass's components choose their compact layouts from the idiom.
    void updateTraits() {
        TraitCollection traits;
        traits.userInterfaceStyle = appearanceOverride.value_or(
            SDL_GetSystemTheme() == SDL_SYSTEM_THEME_DARK ? UserInterfaceStyle::Dark
                                                          : UserInterfaceStyle::Light
        );
        traits.userInterfaceLevel = UserInterfaceLevel::Base;
        traits.accessibilityContrast =
            preferences.increasesContrast ? AccessibilityContrast::High : AccessibilityContrast::Normal;
        traits.displayScale = displayScale;
        const bool regularWidth = size.width >= 700;
        traits.horizontalSizeClass =
            regularWidth ? UserInterfaceSizeClass::Regular : UserInterfaceSizeClass::Compact;
        traits.verticalSizeClass = UserInterfaceSizeClass::Regular;
        traits.userInterfaceIdiom = isTelevision   ? UserInterfaceIdiom::TV
                                    : regularWidth ? UserInterfaceIdiom::Mac
                                                   : UserInterfaceIdiom::Phone;
        traits.preferredContentSizeCategory = ContentSizeCategory::Large;
        traits.legibilityWeight = LegibilityWeight::Regular;
        traits.layoutDirection = TraitEnvironmentLayoutDirection::LeftToRight;
        traits.accessibilityVoiceOverEnabled = accessibility && accessibility->isActive();
        traits.accessibilityReduceMotion = preferences.reducesMotion;
        traits.accessibilityReduceTransparency = preferences.reducesTransparency;
        dispatch([&] {
            Application::setBaseFallbackTraitCollection(traits);
            windowScene->setTraitCollection(traits);
        });
    }

    // Tells what draws the size that the window has.
    void sizeOutput() {
        int across = 0;
        int down = 0;
        SDL_GetWindowSize(window, &across, &down);
        perform([this, width = pixelWidth, height = pixelHeight, across, down, scale = displayScale](
                    lightmorph::vulkan::LayerRenderer &drawing
                ) {
            output->resize(width, height);
            hasNewSize = true;
#if defined(MORPHGLASS_WAYLAND)
            if (videoSurface) {
                videoSurface->setWindowSize(across, down, width, height);
            }
#endif
            drawing.setRenderScale(scale);
            drawing.setNeedsRedraw();
        });
    }

    void updateGeometry(bool force = false) {
        int width = 0;
        int height = 0;
        SDL_GetWindowSizeInPixels(window, &width, &height);
        const double scale =
            isTelevision
                ? std::min(width / television::sceneSize.width, height / television::sceneSize.height)
                : SDL_GetWindowDisplayScale(window);
        if (width <= 0 || height <= 0 || !(scale > 0)) {
            return;
        }
        if (!force && width == pixelWidth && height == pixelHeight && scale == displayScale) {
            return;
        }
        pixelWidth = width;
        pixelHeight = height;
        displayScale = scale;
        size = {width / scale, height / scale};
        isResized = true;
        if (renderThread) {
            // Until `draw`, whose commit has the new size too.
            renderThread->setSuspended(true);
        }
        sizeOutput();
        const lightmorph::Rect bounds{0, 0, size.width, size.height};
        updateTraits();
        dispatch([&] {
            contentWindow->setFrame(bounds);
            if (const auto root = contentWindow->rootViewController()) {
                root->view()->setFrame(bounds);
            }
            windowScene->setBounds(bounds);
            windowScene->setDisplayCorners(0, bounds);
        });
    }

    // Keeps the system's text input on while a responder takes text, and its candidates beside the caret.
    void updateTextInput() {
        const auto input = windowScene->textInput();
        if (!input) {
            if (textInputActive) {
                SDL_StopTextInput(window);
                textInputActive = false;
            }
            return;
        }
        const bool secure = input->isSecureTextEntry();
        // A click ended the composition, which the input method would go on with. Not every system can be
        // told to forget it, and all do when text input starts again.
        const bool leftComposition = composing && !input->hasMarkedText();
        if (!textInputActive || textInput.lock() != input || textInputSecure != secure || leftComposition) {
            if (textInputActive) {
                SDL_StopTextInput(window);
            }
            const SDL_PropertiesID properties = SDL_CreateProperties();
            SDL_SetNumberProperty(
                properties,
                SDL_PROP_TEXTINPUT_TYPE_NUMBER,
                secure ? SDL_TEXTINPUT_TYPE_TEXT_PASSWORD_HIDDEN : SDL_TEXTINPUT_TYPE_TEXT
            );
            SDL_SetBooleanProperty(properties, SDL_PROP_TEXTINPUT_MULTILINE_BOOLEAN, false);
            if (!SDL_StartTextInputWithProperties(window, properties)) {
                fail("SDL cannot take text");
            }
            SDL_DestroyProperties(properties);
            textInput = input;
            textInputActive = true;
            textInputSecure = secure;
            textInputArea = {};
            composing = false;
        }
        const lightmorph::Rect caret = input->caretRect();
        const double unitsPerPoint = displayScale / SDL_GetWindowPixelDensity(window);
        const SDL_Rect area{
            static_cast<int>(std::lround(caret.origin.x * unitsPerPoint)),
            static_cast<int>(std::lround(caret.origin.y * unitsPerPoint)),
            std::max(1, static_cast<int>(std::lround(caret.size.width * unitsPerPoint))),
            std::max(1, static_cast<int>(std::lround(caret.size.height * unitsPerPoint)))
        };
        if (!SDL_RectsEqual(&area, &textInputArea)) {
            textInputArea = area;
            SDL_SetTextInputArea(window, &area, 0);
        }
    }

    void beginPacedFrame() {
#if defined(MORPHGLASS_WAYLAND)
        if (pacer) {
            const auto *commits = committer.load();
            pacer->beginFrame(commits ? commits->appliedCommitVersion() : 0);
        }
#endif
    }

    void cancelPacedFrame() {
#if defined(MORPHGLASS_WAYLAND)
        if (pacer) {
            pacer->reset();
        }
#endif
    }

    // Waits for the display to want the frame after the last one that was presented. Returns whether it does.
    bool waitForDisplay() {
#if defined(MORPHGLASS_WAYLAND)
        if (pacer) {
            return pacer->wait(
                std::chrono::milliseconds(std::max(1, static_cast<int>(frameInterval * 1000)))
            );
        }
#endif
        // Presenting has waited for it.
        return true;
    }

    // The seconds until the display shows another frame, when the last update had nothing to present: they
    // are counted from the last one that was, and an update in between would find nothing new again.
    double untilNextFrame() const {
        const double passed = std::max(now() - lastPresentTime, 0.0);
        return frameInterval - std::fmod(passed, frameInterval);
    }

    // Advances the scene and draws it, or commits it for the thread that does. Returns whether a frame was
    // presented or is to be, which the next one waits for.
    bool draw() {
        if (drawing) {
            return false;
        }
        lastDrawTime = now();
        deliverMovements();
        frameNeeded = false;
        // Windows can deliver an event of the window meanwhile, which draws (`eventWatch`).
        drawing = true;
        recoverDevice();
        drawing = false;
        if (accessibility->isActive() != windowScene->traitCollection().accessibilityVoiceOverEnabled) {
            updateTraits();
        }
        if (hasNotifications.exchange(false)) {
            dispatch([this] { renderThread->processNotifications(); });
        }
        if (hasFailedFrame.exchange(false)) {
            setNeedsRedraw();
        }
        // After that: a request that comes from now on asks for another frame.
        if (accessibility->hasRequests()) {
            dispatch([this] { accessibility->performActions(); });
        }
        drawing = true;
        for (auto &entry : contacts) {
            entry.isNew = false;
        }
        bool presented = false;
        try {
            const double time = now();
            dispatchFrames(wheelInterpreter.tick(time));
            windowScene->update(UpdateInfo{time, frameClock.targetTimestamp(time)});
            for (const auto &window : windowScene->windows()) {
                if (window->windowScene() == windowScene) {
                    window->layoutIfNeeded();
                }
            }
            updateTextInput();
            accessibility->update(*windowScene, displayScale, time);
            log->updated(time);
            if (renderThread) {
                if (const uint64_t commit = renderThread->commitIfNeeded()) {
                    committedBefore = std::exchange(committed, commit);
                    commitTimeBefore = std::exchange(commitTime, lastDrawTime);
                    presented = true;
                }
                renderThread->setSuspended(false);
                if (presented && isResized) {
                    waitForPresentation();
                }
            } else if (renderer) {
                if (renderer->needsRedraw()) {
                    beginPacedFrame();
                    presented = renderer->renderIfNeeded();
                    if (!presented) {
                        cancelPacedFrame();
                    }
                } else if (renderer->hasPendingWork()) {
                    renderer->pollCompletedWork();
                }
                checkDevice(*renderer);
            }
        } catch (const std::exception &error) {
            LIGHTMORPH_REPORT_ERROR(logCategory, "Frame failed: ", error.what());
        }
        drawing = false;
        isResized = false;
        if (presented) {
            lastPresentTime = lastDrawTime;
        }
        // An update can decode a picture even if nothing changed on screen.
        if (presented || (!settleAt && detail::decodedImageBytes() != 0)) {
            settleAt = lastDrawTime + settlingTime;
        }
        timerDate = windowScene->pendingTimerDate();
        const bool isDrawing = renderThread
                                   ? renderThread->needsCommit()
                                   : renderer && (renderer->needsRedraw() || renderer->hasPendingWork());
        if (isDrawing || wheelInterpreter.isActive() || (!timerDate && windowScene->hasPendingUpdates())) {
            frameNeeded = true;
        } else {
            frameClock.markPaused();
        }
        if (const auto date = accessibility->nextUpdate()) {
            timerDate = std::min(timerDate.value_or(*date), *date);
        }
        if (recoveryDate) {
            timerDate = std::min(timerDate.value_or(*recoveryDate), *recoveryDate);
        }
        return presented;
    }

    // Windows blocks the event loop while the user drags or resizes a window, but still delivers this.
    static bool eventWatch(void *data, SDL_Event *event) {
        auto &state = *static_cast<State *>(data);
        if (event->type != SDL_EVENT_WINDOW_EXPOSED && event->type != SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED) {
            return true;
        }
        if (event->window.windowID != SDL_GetWindowID(state.window)) {
            return true;
        }
        if (state.isPaced()) {
            // Wayland's compositor already stretches the window to its new size, and its frame may only come
            // once SDL has acknowledged it, which is after this.
            if (event->type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED) {
                state.output->announceSize(event->window.data1, event->window.data2);
            }
        } else if (event->type == SDL_EVENT_WINDOW_EXPOSED && state.visible) {
            const bool waited = state.waitsForEvent.exchange(false);
            state.updateGeometry();
            state.setNeedsRedraw();
            state.draw();
            // This event ends the wait anyway.
            state.waitsForEvent = waited;
        }
        return true;
    }

    // Nothing has moved for a while: what the last animation needed goes back to the system.
    void settle() {
        settleAt.reset();
        perform([this](lightmorph::vulkan::LayerRenderer &drawing) {
#if defined(MORPHGLASS_WAYLAND)
            if (pacer) {
                // Takes in the pictures that the compositor gave back since the last frame.
                pacer->takeEvents();
            }
#endif
            drawing.trimIdleResources();
        });
        detail::discardDecodedImages();
    }

    // The least time between two updates for movements alone: the display does not pace the ones that change
    // nothing seen. Half a frame is short enough to never miss one.
    double movementInterval() const {
        return frameInterval / 2;
    }

    void run() {
        bool presented = false;
        while (!closed) {
            SDL_Event event;
            bool received = false;
            // Whether the display still has the last frame to show.
            bool waits = false;
            if (!frameNeeded || !visible) {
                const bool waitsForTimer = visible && timerDate;
                double wait = waitsForTimer ? std::clamp(*timerDate - now(), 0.0, 3600.0) : 3600.0;
                if (visible && !movements.empty()) {
                    wait = std::max(movementInterval() - (now() - lastDrawTime), 0.0);
                }
                if (heldKey != Key::Unknown) {
                    wait = std::min(wait, std::max(repeatTime - now(), 0.0));
                }
                if (settleAt) {
                    const double remaining = *settleAt - now();
                    if (remaining <= 0) {
                        settle();
                        continue;
                    }
                    wait = std::min(wait, remaining);
                }
                received = waitForEvent(event, wait, [this] { return visible && frameNeeded; });
                frameNeeded = frameNeeded || (waitsForTimer && now() >= *timerDate);
            } else if (presented && renderThread) {
                const double refresh = lastDrawTime + frameInterval - now();
                received = waitForEvent(event, refresh > 0 ? refresh : displaySilence, [this] {
                    return frameState() != FrameState::Awaited;
                });
            } else if (presented) {
                waits = !waitForDisplay();
                received = SDL_PollEvent(&event);
            } else {
                // Nothing was presented, so the display does not pace the loop.
                received = waitForEvent(event, untilNextFrame(), [] { return false; });
            }
            while (received && !closed) {
                receive(event);
                received = SDL_PollEvent(&event);
            }
            if (isResized) {
                waits = false;
            } else if (presented && renderThread) {
                const FrameState state = frameState();
                presented = state != FrameState::Skipped;
                waits = state != FrameState::Done;
            }
            if (heldKey != Key::Unknown && now() >= repeatTime) {
                repeatTime = now() + repeatInterval;
                dispatch([&] { windowScene->dispatchKey({heldKey, true, true}); });
            }
            if (!movements.empty() && !frameNeeded && now() - lastDrawTime >= movementInterval()) {
                frameNeeded = true;
                // Its frame takes the place of the one that the display has not shown yet, with a place of
                // the mouse that is half a refresh newer.
                waits = false;
            }
            if (!waits) {
                presented = !closed && visible && frameNeeded && draw();
            }
        }
    }

    // An event's time, never earlier than the previous input's.
    double eventTime(const SDL_Event &event) {
        const double time = static_cast<double>(event.common.timestamp) * 1e-9;
        lastInputTime = std::max(lastInputTime, std::min(time, now()));
        return lastInputTime;
    }

    lightmorph::Point pointFromWindow(double x, double y) const {
        const double pointsPerUnit = SDL_GetWindowPixelDensity(window) / displayScale;
        return {x * pointsPerUnit, y * pointsPerUnit};
    }

    // A mouse reports its place up to thousands of times a second, and the scene is laid out before each
    // report it hears of. As in UIKit it hears of the last one, once per display update or before any other
    // event.
    void receive(const SDL_Event &event) {
        if (event.type == SDL_EVENT_USER) {
            // Only ends a wait.
            return;
        }
        const bool isMouse = event.type == SDL_EVENT_MOUSE_MOTION;
        if (!isMouse && event.type != SDL_EVENT_FINGER_MOTION) {
            deliverMovements();
            handle(event);
            return;
        }
        const auto earlier = std::find_if(movements.begin(), movements.end(), [&](const SDL_Event &other) {
            return other.type == event.type && (isMouse ? other.motion.which == event.motion.which &&
                                                              other.motion.windowID == event.motion.windowID
                                                        : other.tfinger.fingerID == event.tfinger.fingerID);
        });
        if (earlier == movements.end()) {
            movements.push_back(event);
            return;
        }
        const SDL_MouseMotionEvent before = earlier->motion;
        *earlier = event;
        if (isMouse) {
            earlier->motion.xrel += before.xrel;
            earlier->motion.yrel += before.yrel;
        }
    }

    void deliverMovements() {
        for (const auto &event : std::exchange(movements, {})) {
            handle(event);
        }
    }

    void handle(const SDL_Event &event) {
        if (event.type == SDL_EVENT_QUIT) {
            closed = true;
            return;
        }
        SDL_Window *target = SDL_GetWindowFromEvent(&event);
        if (target && target != window) {
            return;
        }
        switch (event.type) {
            case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
                closed = true;
                break;
            case SDL_EVENT_WINDOW_SHOWN:
            case SDL_EVENT_WINDOW_RESTORED:
            case SDL_EVENT_WINDOW_MAXIMIZED:
            case SDL_EVENT_WINDOW_EXPOSED:
                visible = true;
                setNeedsRedraw();
                wake();
                break;
            case SDL_EVENT_WINDOW_HIDDEN:
            case SDL_EVENT_WINDOW_MINIMIZED:
            case SDL_EVENT_WINDOW_OCCLUDED:
                visible = false;
                if (renderThread) {
                    renderThread->setSuspended(true);
                }
                frameClock.markPaused();
                break;
            case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
            case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED:
                updateGeometry();
                break;
            case SDL_EVENT_WINDOW_DISPLAY_CHANGED:
            case SDL_EVENT_DISPLAY_CURRENT_MODE_CHANGED:
                updateDisplay();
                break;
            case SDL_EVENT_SYSTEM_THEME_CHANGED:
                updateTraits();
                break;
            case SDL_EVENT_WINDOW_FOCUS_GAINED:
                accessibility->setWindowFocused(true);
                // They are changed in another window.
                if (const auto next = detail::systemPreferences(); next != preferences) {
                    preferences = next;
                    updateTraits();
                }
                break;
            case SDL_EVENT_WINDOW_FOCUS_LOST:
                accessibility->setWindowFocused(false);
                cancelInput();
                break;
            case SDL_EVENT_WINDOW_MOUSE_LEAVE:
                if (!contact(mousePointer)) {
                    hover(true, eventTime(event));
                }
                break;
            case SDL_EVENT_MOUSE_MOTION:
                // Touches arrive as finger events too; SDL's mouse for them would double each one.
                if (event.motion.which != SDL_TOUCH_MOUSEID) {
                    mouseMoved(event);
                }
                break;
            case SDL_EVENT_MOUSE_BUTTON_DOWN:
            case SDL_EVENT_MOUSE_BUTTON_UP:
                if (event.button.which != SDL_TOUCH_MOUSEID) {
                    mouseButton(event);
                }
                break;
            case SDL_EVENT_MOUSE_WHEEL:
                wheel(event);
                break;
            case SDL_EVENT_FINGER_DOWN:
                setDrawsPointer(false);
                finger(event, PointerPhase::Began);
                break;
            case SDL_EVENT_FINGER_MOTION:
                finger(event, PointerPhase::Moved);
                break;
            case SDL_EVENT_FINGER_UP:
                finger(event, PointerPhase::Ended);
                break;
            case SDL_EVENT_FINGER_CANCELED:
                finger(event, PointerPhase::Cancelled);
                break;
            case SDL_EVENT_PINCH_BEGIN:
            case SDL_EVENT_PINCH_UPDATE:
            case SDL_EVENT_PINCH_END:
                pinch(event);
                break;
            case SDL_EVENT_KEY_DOWN:
            case SDL_EVENT_KEY_UP:
                if (event.key.down && event.key.key == SDLK_ESCAPE) {
                    cancelInput();
                }
                dispatch([&] {
                    const bool opensMenu = event.key.key == SDLK_F10 && (event.key.mod & SDL_KMOD_SHIFT) != 0;
                    windowScene->dispatchKey(
                        {opensMenu ? Key::Menu : keyForKeycode(event.key.key),
                         event.key.down,
                         event.key.repeat,
                         modifierBits(event.key.mod),
                         charactersForKey(event.key)}
                    );
                });
                break;
            case SDL_EVENT_GAMEPAD_ADDED:
                SDL_OpenGamepad(event.gdevice.which);
                break;
            case SDL_EVENT_GAMEPAD_REMOVED:
                SDL_CloseGamepad(SDL_GetGamepadFromID(event.gdevice.which));
                heldKey = Key::Unknown;
                break;
            case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
            case SDL_EVENT_GAMEPAD_BUTTON_UP:
                if (const Key key = keyForGamepadButton(event.gbutton.button); key != Key::Unknown) {
                    heldKey = event.gbutton.down ? key : Key::Unknown;
                    repeatTime = now() + repeatDelay;
                    dispatch([&] { windowScene->dispatchKey({key, event.gbutton.down}); });
                }
                break;
            case SDL_EVENT_DROP_BEGIN:
                droppedItems.clear();
                break;
            case SDL_EVENT_DROP_POSITION:
                dispatch([&] { windowScene->dispatchDrag(pointFromWindow(event.drop.x, event.drop.y)); });
                break;
            case SDL_EVENT_DROP_FILE:
                droppedItems.push_back({.item = {.url = "file://" + std::string(event.drop.data)}});
                break;
            case SDL_EVENT_DROP_TEXT:
                // One event for each line.
                if (!droppedItems.empty() && !droppedItems.back().item.text.empty()) {
                    droppedItems.back().item.text += '\n' + std::string(event.drop.data);
                } else {
                    droppedItems.push_back({.item = {.text = event.drop.data}});
                }
                break;
            case SDL_EVENT_DROP_COMPLETE:
                dispatch([&] {
                    if (droppedItems.empty()) {
                        windowScene->cancelDrag();
                    } else {
                        windowScene->dispatchDrop(
                            pointFromWindow(event.drop.x, event.drop.y), std::exchange(droppedItems, {})
                        );
                    }
                });
                break;
            case SDL_EVENT_TEXT_INPUT:
                if (const auto input = windowScene->textInput()) {
                    dispatch([&] { input->insertText(event.text.text); });
                    composing = false;
                }
                break;
            case SDL_EVENT_TEXT_EDITING:
                if (const auto input = windowScene->textInput()) {
                    const char *text = event.edit.text;
                    const size_t start = utf16Offset(text, event.edit.start);
                    const size_t end = event.edit.start < 0 || event.edit.length <= 0
                                           ? start
                                           : utf16Offset(text, event.edit.start + event.edit.length);
                    dispatch([&] { input->setMarkedText(text, {start, end - start}); });
                    composing = input->hasMarkedText();
                }
                break;
            default:
                break;
        }
    }

    Contact *contact(int64_t pointer) {
        const auto found = std::find_if(contacts.begin(), contacts.end(), [&](const Contact &entry) {
            return entry.pointer == pointer;
        });
        return found == contacts.end() ? nullptr : &*found;
    }

    // One digitizer frame: the changed contact in its phase and every other contact down as Moved at its last
    // location.
    void pointer(
        PointerPhase phase,
        int64_t pointer,
        PointerKind kind,
        lightmorph::Point location,
        double pressure,
        EventButtonMask pressed,
        double time
    ) {
        if (phase == PointerPhase::Began) {
            std::erase_if(contacts, [&](const Contact &entry) { return entry.pointer == pointer; });
            Contact entry;
            entry.pointer = pointer;
            entry.contact.identifier = ++nextIdentifier;
            // As in the browser host: while Morphglass does not draw the pointer, a press of the mouse's
            // primary button is a touch, except where a mouse selects text or drags, even in a scroll view.
            const bool simulatesTouch = kind == PointerKind::Mouse && !windowScene->drawsPointer() &&
                                        pressed == EventButtonMask::Primary &&
                                        !windowScene->prefersPointerAt(location);
            entry.contact.kind = simulatesTouch ? PointerKind::Touch : kind;
            if (entry.contact.kind == PointerKind::Mouse) {
                entry.contact.pathIndex = 0;
            }
            contacts.push_back(entry);
        }
        // A touchpad's tap can begin and end between two frames. On a device a touch lasts at least one
        // display update, and controls such as Switch ignore one that does not.
        if (const Contact *ending = contact(pointer);
            ending && ending->isNew && phase == PointerPhase::Ended) {
            draw();
        }
        Contact *changed = contact(pointer);
        if (!changed) {
            return;
        }
        kind = changed->contact.kind;
        changed->contact.phase = phase;
        changed->contact.location = location;
        changed->contact.pressure = pressure;
        if (kind == PointerKind::Mouse && (phase == PointerPhase::Began || phase == PointerPhase::Moved)) {
            buttons = pressed;
        }
        TouchesFrame frame;
        frame.timestamp = time;
        frame.buttonMask = kind == PointerKind::Mouse ? buttons : EventButtonMask::None;
        frame.modifierFlags = static_cast<KeyModifierFlags>(modifierBits(SDL_GetModState()));
        for (auto &entry : contacts) {
            if (&entry != changed) {
                entry.contact.phase = PointerPhase::Moved;
            }
            frame.contacts.push_back(entry.contact);
        }
        if (phase == PointerPhase::Ended || phase == PointerPhase::Cancelled) {
            std::erase_if(contacts, [&](const Contact &entry) { return entry.pointer == pointer; });
            if (kind == PointerKind::Mouse) {
                buttons = EventButtonMask::None;
            }
        }
        dispatch([&] { windowScene->sendEvent(frame); });
    }

    void hover(bool exited, double time) {
        dispatch([&] {
            windowScene->dispatchHover({mouseLocation, exited, modifierBits(SDL_GetModState()), time});
            setPointerShape(
                exited                                                  ? PointerShape::Arrow
                : windowScene->hasTextInputAt(mouseLocation)            ? PointerShape::Text
                : windowScene->hasPointerDragScrollingAt(mouseLocation) ? PointerShape::OpenHand
                                                                        : PointerShape::Arrow
            );
        });
    }

    void setPointerShape(PointerShape shape) {
        if (std::exchange(pointerShape, shape) != shape) {
            SDL_SetCursor(
                shape == PointerShape::Text         ? textCursor
                : shape == PointerShape::OpenHand   ? openHandCursor
                : shape == PointerShape::ClosedHand ? closedHandCursor
                                                    : SDL_GetDefaultCursor()
            );
        }
    }

    void mouseMoved(const SDL_Event &event) {
        setDrawsPointer(true);
        if (windowScene->isPointerLocked()) {
            // A locked pointer reports movements; a virtual one within the window stands for its location.
            const lightmorph::Point delta = pointFromWindow(event.motion.xrel, event.motion.yrel);
            mouseLocation = {
                std::clamp(mouseLocation.x + delta.x, 0.0, size.width),
                std::clamp(mouseLocation.y + delta.y, 0.0, size.height)
            };
        } else {
            mouseLocation = pointFromWindow(event.motion.x, event.motion.y);
        }
        const double time = eventTime(event);
        if (contact(mousePointer)) {
            if (pointerShape == PointerShape::OpenHand && (event.motion.state & SDL_BUTTON_LMASK) != 0) {
                setPointerShape(PointerShape::ClosedHand);
            }
            pointer(
                PointerPhase::Moved,
                mousePointer,
                PointerKind::Mouse,
                mouseLocation,
                0,
                buttonMask(event.motion.state),
                time
            );
        } else {
            hover(false, time);
        }
    }

    void mouseButton(const SDL_Event &event) {
        setDrawsPointer(true);
        if (!windowScene->isPointerLocked()) {
            mouseLocation = pointFromWindow(event.button.x, event.button.y);
        }
        const double time = eventTime(event);
        const SDL_MouseButtonFlags button = SDL_BUTTON_MASK(event.button.button);
        mouseButtons = event.button.down ? mouseButtons | button : mouseButtons & ~button;
        const EventButtonMask pressed = buttonMask(mouseButtons);
        if (event.button.down) {
            const auto phase = contact(mousePointer) ? PointerPhase::Moved : PointerPhase::Began;
            if (phase == PointerPhase::Moved || pressed != EventButtonMask::None) {
                pointer(phase, mousePointer, PointerKind::Mouse, mouseLocation, 0, pressed, time);
            }
        } else if (pressed != EventButtonMask::None) {
            pointer(PointerPhase::Moved, mousePointer, PointerKind::Mouse, mouseLocation, 0, pressed, time);
        } else if (contact(mousePointer)) {
            pointer(PointerPhase::Ended, mousePointer, PointerKind::Mouse, mouseLocation, 0, pressed, time);
            hover(false, time);
        }
    }

    void finger(const SDL_Event &event, PointerPhase phase) {
        const auto &touch = event.tfinger;
        pointer(
            phase,
            static_cast<int64_t>(touch.fingerID),
            PointerKind::Touch,
            {touch.x * size.width, touch.y * size.height},
            touch.pressure,
            EventButtonMask::None,
            eventTime(event)
        );
    }

    // SDL reports wheel steps, whole for a notched wheel and fractional for a trackpad or a fine wheel; the
    // interpreter shared with the browser host turns them into scroll sequences.
    void wheel(const SDL_Event &event) {
        // SDL divides Wayland's scroll distances, which are points, by this.
        constexpr double waylandPointsPerStep = 10;
        constexpr double linesPerStep = 3;
        constexpr double smoothScrollPause = detail::WheelEventInterpreter::pause;
        detail::WheelEventInterpreter::Wheel wheel;
        wheel.timestamp = eventTime(event);
        wheel.location = pointFromWindow(event.wheel.mouse_x, event.wheel.mouse_y);
        wheel.modifiers = modifierBits(SDL_GetModState());
        wheel.controlKey = (wheel.modifiers & ControlModifier) != 0;
        wheel.pageHeight = size.height;
        // A page's delta is how far it scrolls down, the opposite of SDL's.
        lightmorph::Point steps{event.wheel.x, -event.wheel.y};
        // Down is to the right, as in the other windows of a computer. A Mac already turned it, and the scroll event
        // would turn it again, to the other side.
        if ((wheel.modifiers & Shift) != 0) {
            if (steps.x == 0) {
                std::swap(steps.x, steps.y);
            }
            wheel.modifiers &= ~static_cast<uint32_t>(Shift);
        }
        const bool whole = std::trunc(steps.x) == steps.x && std::trunc(steps.y) == steps.y;
        // A trackpad's distance is now and then a whole number of steps.
        if (whole && wheel.timestamp - lastSmoothScrollTime > smoothScrollPause) {
            wheel.mode = detail::WheelEventInterpreter::DeltaMode::Line;
            wheel.delta = {steps.x * linesPerStep, steps.y * linesPerStep};
        } else {
            const double pointsPerStep = scrollsInPoints
                                             ? waylandPointsPerStep
                                             : linesPerStep * detail::WheelEventInterpreter::pointsPerLine;
            lastSmoothScrollTime = wheel.timestamp;
            wheel.mode = detail::WheelEventInterpreter::DeltaMode::Pixel;
            wheel.delta = {steps.x * pointsPerStep, steps.y * pointsPerStep};
            // Not a multiple of 120, which marks the event as a trackpad's.
            wheel.wheelDelta = {1, 1};
        }
        dispatchFrames(wheelInterpreter.wheel(wheel));
    }

    void pinch(const SDL_Event &event) {
        detail::WheelEventInterpreter::Gesture gesture;
        gesture.location = mouseLocation;
        gesture.modifiers = modifierBits(SDL_GetModState());
        gesture.timestamp = eventTime(event);
        if (event.type == SDL_EVENT_PINCH_BEGIN) {
            pinchScale = 1;
        } else if (event.pinch.scale > 0) {
            // SDL reports each change; the gesture carries the scale since it began.
            pinchScale *= event.pinch.scale;
        }
        gesture.scale = pinchScale;
        gesture.phase =
            event.type == SDL_EVENT_PINCH_BEGIN ? detail::WheelEventInterpreter::GesturePhase::Start
            : event.type == SDL_EVENT_PINCH_END ? detail::WheelEventInterpreter::GesturePhase::End
                                                : detail::WheelEventInterpreter::GesturePhase::Change;
        dispatchFrames(wheelInterpreter.gesture(gesture));
    }

    void dispatchFrames(const std::vector<detail::WheelEventInterpreter::Frame> &frames) {
        for (const auto &frame : frames) {
            dispatch([&] {
                if (const auto *scroll = std::get_if<ScrollFrame>(&frame)) {
                    windowScene->dispatchScroll(*scroll);
                } else {
                    windowScene->dispatchTransform(std::get<TransformFrame>(frame));
                }
            });
        }
    }

    void cancelInput() {
        contacts.clear();
        wheelInterpreter.cancel();
        buttons = EventButtonMask::None;
        mouseButtons = 0;
        dispatch([&] { windowScene->cancelAllPointers(); });
    }
};

SDLHost::SDLHost() : state_(std::make_unique<State>()) {}

SDLHost::~SDLHost() = default;

void SDLHost::setGlassTintAmount(double amount) {
    detail::GlobalState::shared().setGlassTintAmount(amount);
}

SDL_Window *SDLHost::createWindow(uint32_t properties) {
    SystemDriversOnly drivers;
    SDL_Window *window = SDL_CreateWindowWithProperties(properties);
    return window || !drivers.clear() ? window : SDL_CreateWindowWithProperties(properties);
}

std::shared_ptr<SDLHost> SDLHost::create(
    const Options &options, std::function<std::shared_ptr<ViewController>()> makeRootViewController
) {
    auto host = std::shared_ptr<SDLHost>(new SDLHost());
    State &state = *host->state_;
    if (!state.open(options)) {
        return nullptr;
    }
    if (makeRootViewController) {
        if (const auto root = makeRootViewController()) {
            state.contentWindow->setRootViewController(root);
            root->view()->setFrame({0, 0, state.size.width, state.size.height});
        }
    }
    state.contentWindow->makeKeyAndVisible();
    SDL_ShowWindow(state.window);
    state.visible = true;
    return host;
}

void SDLHost::run() {
    state_->run();
}

void SDLHost::close() {
    state_->closed = true;
    state_->wake();
}

const std::shared_ptr<WindowScene> &SDLHost::windowScene() const {
    return state_->windowScene;
}

const std::shared_ptr<Window> &SDLHost::contentWindow() const {
    return state_->contentWindow;
}

SDL_Window *SDLHost::window() const {
    return state_->window;
}

lightmorph::vulkan::Device *SDLHost::device() const {
    return state_->device.get();
}

} // namespace morphglass
