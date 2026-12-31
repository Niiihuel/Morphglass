//
//  Created by ktiays on 2026/11/18.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Platform/Android/Internal/AccessibilityBridge.h"
#include "Platform/Android/Internal/AndroidGraphicsBridge.h"
#include "Platform/Android/Internal/PerformanceHint.h"
#include "Platform/Android/Internal/TextInputBridge.h"
#include "Platform/Android/include/MorphglassAndroidHost.h"
#include "Platform/Internal/DeviceRecovery.h"
#include "Platform/Internal/FrameTargetClock.h"
#include "Android/Diagnostics.h"
#include "Android/VideoSurface.h"
#include "Diagnostics/Diagnostics.h"
#include "Morphglass/Application/Television.h"
#include "Morphglass/Application/Application.h"
#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include "Morphglass/Controllers/SplitViewController/SplitViewController.h"
#include "Morphglass/Controllers/TabBarController/TabBarController.h"
#include "Morphglass/Events/EventDispatcher.h"
#include "Morphglass/Events/InputEvents.h"
#include "Morphglass/Feedback/FeedbackGenerator/FeedbackPerformer.h"
#include "Source/Images/Internal/EncodedImageSource.h"
#include "Vulkan/Device.h"
#include "Vulkan/FrozenInput.h"
#include "Vulkan/LayerRenderer.h"
#include "Vulkan/RenderOutput.h"
#include "Vulkan/RenderThread.h"
#include <android/log.h>
#include <android/looper.h>
#include <pthread.h>
#include <sys/eventfd.h>
#include <sys/resource.h>
#include <sys/system_properties.h>
#include <time.h>
#include <unistd.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <exception>
#include <limits>
#include <mutex>
#include <optional>
#include <variant>
#include <vector>

namespace morphglass {

namespace {

constexpr const char *kLogCategory = "MorphglassAndroid";

// False once the person removes the animations in the settings of the device.
bool systemAnimates() {
    JNIEnv *env = android::currentJNIEnv();
    const jclass animator = env ? env->FindClass("android/animation/ValueAnimator") : nullptr;
    const jmethodID enabled =
        animator ? env->GetStaticMethodID(animator, "areAnimatorsEnabled", "()Z") : nullptr;
    const bool animates = !enabled || env->CallStaticBooleanMethod(animator, enabled);
    if (env) {
        env->DeleteLocalRef(animator);
        android::clearJNIException(env);
    }
    return animates;
}

enum AndroidHapticKind : int {
    HapticImpactLight = 0,
    HapticImpactMedium = 1,
    HapticImpactHeavy = 2,
    HapticImpactSoft = 3,
    HapticImpactRigid = 4,
    HapticSelection = 5,
    HapticNotificationSuccess = 6,
    HapticNotificationWarning = 7,
    HapticNotificationError = 8,
    HapticPressDown = 9,
    HapticPressUp = 10,
};

class AndroidFeedbackPerformer final : public FeedbackPerformer {
    public:
    AndroidFeedbackPerformer(
        FeedbackGeneratorConfiguration configuration, std::function<void(int, double)> invoke
    )
        : configuration_(std::move(configuration)), invoke_(std::move(invoke)) {}

    void prepare() override {}

    void activate() override {}

    void deactivate() override {}

    void perform(const Feedback &feedback) override {
        if (!invoke_) {
            return;
        }
        std::visit([this](const auto &occurrence) { dispatch(occurrence); }, feedback.occurrence);
    }

    private:
    void dispatch(const Feedback::Impact &impact) {
        int kind = HapticImpactMedium;
        if (const auto *config =
                std::get_if<FeedbackGeneratorConfiguration::Impact>(&configuration_.generator)) {
            switch (config->style) {
                case ImpactFeedbackStyle::Light:
                    kind = HapticImpactLight;
                    break;
                case ImpactFeedbackStyle::Medium:
                    kind = HapticImpactMedium;
                    break;
                case ImpactFeedbackStyle::Heavy:
                    kind = HapticImpactHeavy;
                    break;
                case ImpactFeedbackStyle::Soft:
                    kind = HapticImpactSoft;
                    break;
                case ImpactFeedbackStyle::Rigid:
                    kind = HapticImpactRigid;
                    break;
            }
        }
        invoke_(kind, std::clamp(impact.intensity, 0.0, 1.0));
    }

    void dispatch(const Feedback::SelectionChange &) {
        invoke_(HapticSelection, 1.0);
    }

    void dispatch(const Feedback::Alignment &) {
        invoke_(HapticSelection, 0.8);
    }

    void dispatch(const Feedback::PathCompletion &) {
        invoke_(HapticNotificationSuccess, 1.0);
    }

    void dispatch(const Feedback::Notification &notification) {
        switch (notification.type) {
            case NotificationFeedbackType::Success:
                invoke_(HapticNotificationSuccess, 1.0);
                break;
            case NotificationFeedbackType::Warning:
                invoke_(HapticNotificationWarning, 1.0);
                break;
            case NotificationFeedbackType::Error:
                invoke_(HapticNotificationError, 1.0);
                break;
        }
    }

    void dispatch(const Feedback::PressedDown &) {
        invoke_(HapticPressDown, 1.0);
    }

    void dispatch(const Feedback::PressedUp &) {
        invoke_(HapticPressUp, 1.0);
    }

    FeedbackGeneratorConfiguration configuration_;
    std::function<void(int, double)> invoke_;
};

void installAndroidDiagnosticsOnce() {
    static std::once_flag once;
    std::call_once(once, [] { lightmorph::android::installDiagnosticSink(); });
}

// Whether `adb shell setprop` gave it this value, 1 or 0.
bool isPropertySet(const char *name, char wanted = '1') {
    char value[PROP_VALUE_MAX] = {};
    return __system_property_get(name, value) > 0 && value[0] == wanted;
}

// What a frame cost, on the thread that drew it. `times` are those of the host's own work.
void printFrame(const lightmorph::vulkan::LayerRenderer &renderer, const char *times) {
    const lightmorph::FrameMetrics &m = renderer.frameMetrics();
    auto reasonPasses = [&](lightmorph::RenderPassReason r) -> unsigned long long {
        return static_cast<unsigned long long>(m.reasons[static_cast<size_t>(r)].passes);
    };
    auto reasonMpx = [&](lightmorph::RenderPassReason r) -> double {
        return static_cast<double>(m.reasons[static_cast<size_t>(r)].allocatedPixels) * 1e-6;
    };
    auto reasonValidMpx = [&](lightmorph::RenderPassReason r) -> double {
        return static_cast<double>(m.reasons[static_cast<size_t>(r)].validPixels) * 1e-6;
    };
    double totalAllocMpx = 0.0;
    double totalValidMpx = 0.0;
    for (size_t i = 0; i < lightmorph::renderPassReasonCount; ++i) {
        totalAllocMpx += static_cast<double>(m.reasons[i].allocatedPixels) * 1e-6;
        totalValidMpx += static_cast<double>(m.reasons[i].validPixels) * 1e-6;
    }
    __android_log_print(
        ANDROID_LOG_INFO,
        "LIGHTMORPH_ANDROID_FRAME",
        "seq=%llu %s "
        "acq=%.2f ana=%.2f res=%.2f atl=%.2f cmp=%.2f fin=%.2f sub=%.2f pres=%.2f "
        "rp=%llu blt=%llu cp=%llu seg=%llu draws=%llu inst=%llu "
        "allocMpx=%.2f validMpx=%.2f "
        "cm=%llu bc=%llu off=%llu poolHit=%llu poolAlloc=%llu poolEv=%llu "
        "texAlloc=%llu bufAlloc=%llu resMB=%.1f "
        "R(fin=%llu/%.1f bc=%llu/%.1f flt=%llu/%.1f fld=%llu/%.1f cm=%llu/%.1f cp=%llu/%.1f)",
        static_cast<unsigned long long>(m.sequence),
        times,
        renderer.lastAcquireMS(),
        m.analysisMS,
        m.resourcesMS,
        m.atlasMS,
        m.composeMS,
        m.finalEncodeMS,
        renderer.lastSubmitMS(),
        renderer.lastPresentMS(),
        static_cast<unsigned long long>(m.renderEncoders),
        static_cast<unsigned long long>(m.blitEncoders),
        static_cast<unsigned long long>(m.computeEncoders),
        static_cast<unsigned long long>(m.frameTargetSegments),
        static_cast<unsigned long long>(m.compositeDrawCalls),
        static_cast<unsigned long long>(m.compositeInstances),
        totalAllocMpx,
        totalValidMpx,
        static_cast<unsigned long long>(m.cornerMasks),
        static_cast<unsigned long long>(m.backdropCaptures),
        static_cast<unsigned long long>(m.offscreenGroups),
        static_cast<unsigned long long>(m.poolHits),
        static_cast<unsigned long long>(m.poolAllocations),
        static_cast<unsigned long long>(m.poolEvictions),
        static_cast<unsigned long long>(m.textureAllocations),
        static_cast<unsigned long long>(m.bufferAllocations),
        static_cast<double>(m.poolResidentBytes) / (1024.0 * 1024.0),
        reasonPasses(lightmorph::RenderPassReason::final),
        reasonMpx(lightmorph::RenderPassReason::final),
        reasonPasses(lightmorph::RenderPassReason::backdrop),
        reasonMpx(lightmorph::RenderPassReason::backdrop),
        reasonPasses(lightmorph::RenderPassReason::filter),
        reasonMpx(lightmorph::RenderPassReason::filter),
        reasonPasses(lightmorph::RenderPassReason::field),
        reasonMpx(lightmorph::RenderPassReason::field),
        reasonPasses(lightmorph::RenderPassReason::cornerMask),
        reasonMpx(lightmorph::RenderPassReason::cornerMask),
        reasonPasses(lightmorph::RenderPassReason::copy),
        reasonValidMpx(lightmorph::RenderPassReason::copy)
    );
}

// What the thread that draws needs of Android.
lightmorph::vulkan::RenderThread::Hooks renderThreadHooks() {
    lightmorph::vulkan::RenderThread::Hooks hooks;
    hooks.begin = [] {
        pthread_setname_np(pthread_self(), "Morphglass draw");
        // The one the system gives to those that draw the screen (`Process.THREAD_PRIORITY_DISPLAY`).
        setpriority(PRIO_PROCESS, 0, -4);
    };
    // Some images are drawn by Java. What it returns is let go of when a call of its own ends, which never
    // happens on a thread that Java did not start.
    hooks.turn = [](const std::function<void()> &work) {
        JNIEnv *env = android::currentJNIEnv();
        const bool hasFrame = env && env->PushLocalFrame(32) == JNI_OK;
        work();
        if (hasFrame) {
            env->PopLocalFrame(nullptr);
        }
    };
    hooks.end = [] {
        if (JavaVM *vm = android::javaVM()) {
            vm->DetachCurrentThread();
        }
    };
    return hooks;
}

// Calls a function on the thread that made it, when another one asks.
class MainThreadCall {
    public:
    explicit MainThreadCall(std::function<void()> call) : call_(std::move(call)) {
        ALooper *looper = ALooper_forThread();
        event_ = looper ? eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC) : -1;
        if (event_ < 0) {
            return;
        }
        ALooper_acquire(looper);
        looper_ = looper;
        ALooper_addFd(
            looper,
            event_,
            ALOOPER_POLL_CALLBACK,
            ALOOPER_EVENT_INPUT,
            [](int event, int, void *data) {
                eventfd_t count = 0;
                eventfd_read(event, &count);
                static_cast<MainThreadCall *>(data)->call_();
                return 1;
            },
            this
        );
    }

    ~MainThreadCall() {
        if (looper_) {
            ALooper_removeFd(looper_, event_);
            ALooper_release(looper_);
            close(event_);
        }
    }

    MainThreadCall(const MainThreadCall &) = delete;
    MainThreadCall &operator=(const MainThreadCall &) = delete;

    // From any thread.
    void request() const {
        if (looper_) {
            eventfd_write(event_, 1);
        }
    }

    private:
    std::function<void()> call_;
    ALooper *looper_ = nullptr;
    int event_ = -1;
};

} // namespace

double AndroidHost::monotonicTimeSeconds() {
    struct timespec spec{};
    clock_gettime(CLOCK_MONOTONIC, &spec);
    return static_cast<double>(spec.tv_sec) + static_cast<double>(spec.tv_nsec) * 1e-9;
}

struct AndroidHost::State {
    Options options;
    std::shared_ptr<WindowScene> windowScene;
    std::shared_ptr<Window> contentWindow;
    std::shared_ptr<ViewController> rootViewController;
    std::shared_ptr<View> rootView;

    lightmorph::vulkan::Device::Options deviceOptions;
    std::function<void(lightmorph::vulkan::Device &)> deviceReadyHandler;
    std::shared_ptr<lightmorph::vulkan::Device> device;
    // Whether the graphics card was reset, which the thread that draws finds out. Until `recoveryDate`
    // nothing draws: neither `renderThread` nor `renderer` is there.
    std::atomic<bool> isLost{false};
    detail::DeviceRecovery recovery;
    std::optional<double> recoveryDate;
    // The system's, from when it gives it until it takes it back.
    std::unique_ptr<ANativeWindow, decltype(&ANativeWindow_release)> window{nullptr, &ANativeWindow_release};
    // With a render thread, the output, the video's surface and the format are its own.
    std::shared_ptr<lightmorph::vulkan::WindowOutput> output;
    // While there is a window, and where a video can have a layer over it.
    std::shared_ptr<lightmorph::android::VideoSurface> videoSurface;
    VkFormat preparedFormat = VK_FORMAT_UNDEFINED;
    // One of the two draws.
    std::unique_ptr<lightmorph::vulkan::LayerRenderer> renderer;
    std::unique_ptr<MainThreadCall> notifications;
    std::unique_ptr<lightmorph::vulkan::RenderThread> renderThread;
    // Null before Android 13.
    std::unique_ptr<detail::PerformanceHint> performanceHint;
    // When the thread that draws began what it does now, and the last tick did.
    double drawingDate = 0.0;
    double tickDate = 0.0;
    std::atomic<uint64_t> submittedFrames{0};
    bool hasWindow = false;

    std::function<void()> wakeCallback;
    std::function<void(StatusBarStyle)> statusBarStyleCallback;
    std::function<void(bool)> homeIndicatorAutoHiddenCallback;
    std::function<void(int, double)> hapticCallback;
    std::optional<detail::AccessibilityBridge> accessibility;
    std::optional<detail::TextInputBridge> textInputBridge;
    std::weak_ptr<TextInput> textInput;
    TextInputTraits textInputTraits;
    bool textInputActive = false;
    bool textInputSecure = false;
    bool textInputWantsKeyboard = false;
    // The keyboard has unfinished text in the responder.
    bool composing = false;

    double displayScale = 2.625;
    bool systemDarkMode = false;
    bool reducesMotion = false;
    bool television = false;
    bool increasesContrast = false;
    bool rightToLeft = false;
    EdgeInsets safeAreaInsets{};
    double displayCornerRadius = 0.0;
    int pixelWidth = 0;
    int pixelHeight = 0;
    double pointWidth = 0.0;
    double pointHeight = 0.0;

    detail::FrameTargetClock frameClock;
    // The view with the times of each frame, once it is connected.
    std::shared_ptr<_jobject> hostView;
    jfieldID presentationTimeField = nullptr;
    jfieldID refreshIntervalField = nullptr;
    jfieldID frameDeadlineField = nullptr;
    double lastInputTime = 0.0;
    bool frameScheduled = false;
    // When the resting host frees what it does not need: infinitely long ago once it has.
    std::optional<double> settlingDate;
    std::atomic<bool> frameLogEnabled{false};
    uint32_t frameLogCheckCounter = 0;

    struct ActiveContact {
        int pointerId = 0;
        TouchContact contact;
    };

    std::vector<ActiveContact> contacts;
    uint64_t nextIdentifier = 0;
    EventButtonMask buttons = EventButtonMask::None;
    KeyModifierFlags modifiers = KeyModifierFlags::None;

    void updateTextInput() {
        const auto input = windowScene->textInput();
        const bool secure = input && input->isSecureTextEntry();
        const bool leftComposition = composing && input && !input->hasMarkedText();
        const auto traits = input ? input->textInputTraits() : TextInputTraits{};
        const bool wantsKeyboard = windowScene->wantsSystemKeyboard();
        if (textInputActive == (input != nullptr) && textInput.lock() == input && secure == textInputSecure &&
            traits == textInputTraits && wantsKeyboard == textInputWantsKeyboard && !leftComposition) {
            if (textInputBridge) {
                textInputBridge->update();
            }
            return;
        }
        textInput = input;
        textInputActive = input != nullptr;
        textInputSecure = secure;
        textInputTraits = traits;
        textInputWantsKeyboard = wantsKeyboard;
        composing = false;
        if (textInputBridge) {
            textInputBridge->restart(textInputActive, secure, wantsKeyboard);
        }
    }

    void type(const std::function<void(TextInput &)> &action) {
        const auto input = windowScene->textInput();
        if (!input) {
            return;
        }
        try {
            action(*input);
            composing = input->hasMarkedText();
        } catch (const std::exception &error) {
            LIGHTMORPH_REPORT_ERROR(kLogCategory, "Text input failed: ", error.what());
        }
        wake();
    }

    // What the view says in `field` of the frame that is being made, in nanoseconds; 0 when it does not know.
    uint64_t frameTime(jfieldID field) const {
        JNIEnv *env = hostView ? android::currentJNIEnv() : nullptr;
        return env ? static_cast<uint64_t>(std::max<jlong>(env->GetLongField(hostView.get(), field), 0)) : 0;
    }

    // Runs `task` with the renderer, on the thread that draws and before its next frame.
    void perform(std::function<void(lightmorph::vulkan::LayerRenderer &)> task) {
        if (renderThread) {
            renderThread->perform(std::move(task));
        } else if (renderer) {
            task(*renderer);
        }
    }

    // Also waits for it.
    void performAndWait(const std::function<void(lightmorph::vulkan::LayerRenderer &)> &task) {
        if (renderThread) {
            renderThread->performAndWait(task);
        } else if (renderer) {
            task(*renderer);
        }
    }

    void wake() {
        if (!frameScheduled && wakeCallback) {
            frameScheduled = true;
            wakeCallback();
            if (performanceHint && performanceHint->canResume() &&
                AndroidHost::monotonicTimeSeconds() - tickDate > 0.1) {
                perform([this](auto &) { performanceHint->resume(); });
            }
        }
    }

    UserInterfaceStyle effectiveAppearance() const {
        if (options.appearanceOverride) {
            return *options.appearanceOverride;
        }
        return systemDarkMode ? UserInterfaceStyle::Dark : UserInterfaceStyle::Light;
    }

    void applyTraits() {
        TraitCollection traits;
        traits.userInterfaceStyle = effectiveAppearance();
        traits.userInterfaceLevel = UserInterfaceLevel::Base;
        traits.accessibilityContrast =
            increasesContrast ? AccessibilityContrast::High : AccessibilityContrast::Normal;
        traits.displayScale = displayScale > 0.0 ? displayScale : 1.0;

        const double width = pointWidth > 0.0 ? pointWidth : television ? 1920.0 : 393.0;
        const double height = pointHeight > 0.0 ? pointHeight : television ? 1080.0 : 852.0;
        const double shortestSide = std::min(width, height);
        const bool isPad = shortestSide >= 600.0;

        traits.userInterfaceIdiom = television ? UserInterfaceIdiom::TV
                                    : isPad    ? UserInterfaceIdiom::Pad
                                               : UserInterfaceIdiom::Phone;
        traits.horizontalSizeClass =
            (isPad && width >= 700.0) ? UserInterfaceSizeClass::Regular : UserInterfaceSizeClass::Compact;
        traits.verticalSizeClass =
            (!isPad && height < 500.0) ? UserInterfaceSizeClass::Compact : UserInterfaceSizeClass::Regular;
        traits.preferredContentSizeCategory = ContentSizeCategory::Large;
        traits.legibilityWeight = LegibilityWeight::Regular;
        traits.accessibilityVoiceOverEnabled = accessibility && accessibility->hasReader();
        traits.accessibilityReduceMotion = reducesMotion;
        traits.layoutDirection = rightToLeft ? TraitEnvironmentLayoutDirection::RightToLeft
                                             : TraitEnvironmentLayoutDirection::LeftToRight;

        try {
            Application::setBaseFallbackTraitCollection(traits);
            windowScene->setTraitCollection(traits);
        } catch (const std::exception &error) {
            LIGHTMORPH_REPORT_ERROR(kLogCategory, "Trait update failed: ", error.what());
        }
    }

    void applyGeometry() {
        if (pixelWidth <= 0 || pixelHeight <= 0 || displayScale <= 0.0) {
            return;
        }
        const double newPointWidth = static_cast<double>(pixelWidth) / displayScale;
        const double newPointHeight = static_cast<double>(pixelHeight) / displayScale;
        const bool changed =
            std::abs(newPointWidth - pointWidth) > 1e-4 || std::abs(newPointHeight - pointHeight) > 1e-4;
        pointWidth = newPointWidth;
        pointHeight = newPointHeight;
        if (renderThread) {
            // Until the next tick, which lays the scene out: the last commit is of the size before.
            renderThread->setSuspended(true);
        }
        perform([this, width = pixelWidth, height = pixelHeight, scale = displayScale](auto &renderer) {
            if (videoSurface) {
                videoSurface->setWindowSize(width, height);
            }
            renderer.setRenderScale(scale);
            renderer.setNeedsRedraw();
        });
        if (changed) {
            const lightmorph::Rect bounds{0.0, 0.0, pointWidth, pointHeight};
            try {
                if (rootView) {
                    rootView->setFrame(bounds);
                }
                contentWindow->setFrame(bounds);
                windowScene->setBounds(bounds);
                applyTraits();
                windowScene->setDisplayCorners(std::max(0.0, displayCornerRadius), bounds);
            } catch (const std::exception &error) {
                LIGHTMORPH_REPORT_ERROR(kLogCategory, "Geometry update failed: ", error.what());
            }
        }
    }

    double normalizeEventTime(double eventTimeSeconds) {
        const double now = AndroidHost::monotonicTimeSeconds();
        const double chosen = (std::isfinite(eventTimeSeconds) && eventTimeSeconds > 0.0 &&
                               eventTimeSeconds <= now + 0.05 && eventTimeSeconds > now - 2.0)
                                  ? eventTimeSeconds
                                  : now;
        lastInputTime = std::max(lastInputTime, chosen);
        return lastInputTime;
    }

    ActiveContact *findContact(int pointerId) {
        for (auto &entry : contacts) {
            if (entry.pointerId == pointerId) {
                return &entry;
            }
        }
        return nullptr;
    }

    void openPerformanceHint() {
        if (!isPropertySet("debug.morphglass.performance_hints", '0')) {
            performanceHint = detail::PerformanceHint::create();
        }
        if (performanceHint) {
            perform([this](auto &) { performanceHint->open(gettid()); });
        }
    }

    // Tells the system what a frame took since `drawingDate`, on the thread that drew it.
    void reportFrame(lightmorph::vulkan::LayerRenderer &drawing) {
        if (!performanceHint) {
            return;
        }
        const double waited = drawing.lastAcquireMS() * 1e-3;
        performanceHint->frameDrawn(AndroidHost::monotonicTimeSeconds() - drawingDate - waited);
        if (performanceHint->takesGPUDuration() && !drawing.recordsFrameMetrics()) {
            drawing.setRecordsFrameMetrics(true);
            drawing.setRecordsGPUTimestamps(true);
        }
    }

    // Before the renderer draws anything, on the thread that draws.
    void configure(lightmorph::vulkan::LayerRenderer &drawing) {
#if defined(LIGHTMORPH_DEBUG)
        drawing.frameEncoder().setValidatesUsages(true);
#endif
        drawing.setOutput(output);
        drawing.setRecordsFrameMetrics(false);
        drawing.setCompletedFrameMetricsHandler([this](const lightmorph::FrameMetrics &completed) {
            if (performanceHint && completed.gpuTimeAvailable) {
                performanceHint->setGPUDuration(completed.gpuMS * 1e-3);
            }
            if (!frameLogEnabled) {
                return;
            }
            __android_log_print(
                ANDROID_LOG_INFO,
                "LIGHTMORPH_ANDROID_FRAME",
                "GPU seq=%llu gpu=%.2f compLat=%.2f avail=%d",
                static_cast<unsigned long long>(completed.sequence),
                completed.gpuMS,
                completed.completionLatencyMS,
                completed.gpuTimeAvailable ? 1 : 0
            );
        });
    }

    bool makeDevice() {
        auto made = lightmorph::vulkan::Device::create(deviceOptions);
        if (!made) {
            return false;
        }
        device = std::move(made);
        output = std::make_shared<lightmorph::vulkan::WindowOutput>(*device);
        if (deviceReadyHandler) {
            deviceReadyHandler(*device);
        }
        return true;
    }

    // Everything that draws, but the device: it stays, for `AndroidHost::device`, until there is another.
    void stopDrawing() {
        if (renderThread) {
            // What it draws with belongs to it.
            renderThread->setSuspended(true);
        }
        performAndWait([this](lightmorph::vulkan::LayerRenderer &drawing) {
            drawing.setVideoPresenter(nullptr);
            videoSurface.reset();
            output->detachWindow();
        });
        renderThread.reset();
        notifications.reset();
        renderer.reset();
        performanceHint.reset();
        output.reset();
        preparedFormat = VK_FORMAT_UNDEFINED;
        hasWindow = false;
        // The next tick turns it on again for the new renderer.
        frameLogEnabled = false;
        isLost = false;
    }

    // Replaces a device that was lost, with all that draws, once there is a window. Until then the scene
    // waits.
    void recoverDevice() {
        const double now = AndroidHost::monotonicTimeSeconds();
        if (isLost) {
            stopDrawing();
            recoveryDate = recovery.nextAttempt(now);
        }
        if (!window || !recoveryDate || now < *recoveryDate) {
            return;
        }
        if (!makeDevice()) {
            LIGHTMORPH_REPORT_ERROR(kLogCategory, "No Vulkan device can take the place of the lost one");
            recoveryDate = recovery.nextAttempt(now);
            return;
        }
        recoveryDate.reset();
        makeRenderer();
        if (!attachWindow()) {
            isLost = true;
        }
    }

    // Draws in `window` from now on. When that fails for a device that was lost, the next tick replaces it.
    bool attachWindow() {
        hasWindow = false;
        performAndWait([this](auto &) {
            hasWindow = output->attachWindow(window.get());
            if (hasWindow && pixelWidth > 0 && pixelHeight > 0) {
                output->resize(pixelWidth, pixelHeight);
            }
            isLost = isLost || device->isLost();
        });
        if (!hasWindow) {
            return false;
        }
        applyGeometry();
        // The output holds the window until it is detached, which comes after this.
        perform([this, width = pixelWidth, height = pixelHeight](lightmorph::vulkan::LayerRenderer &drawing) {
            const VkFormat surfaceFormat = output->format();
            if (surfaceFormat != VK_FORMAT_UNDEFINED && surfaceFormat != preparedFormat) {
                drawing.prepare(surfaceFormat);
                preparedFormat = surfaceFormat;
            }
            // shortcut: only when it is asked for. The system has to show the colors that the engine draws,
            // and no telephone has been looked at yet: make it the default once some have.
            if (isPropertySet("debug.morphglass.direct_video")) {
                videoSurface = lightmorph::android::VideoSurface::create(window.get(), [device = device] {
                    return device->completionFence();
                });
                if (videoSurface) {
                    videoSurface->setWindowSize(width, height);
                }
                drawing.setVideoPresenter(videoSurface);
            }
            drawing.setNeedsRedraw();
        });
        return true;
    }

    // Draws on a thread of its own, unless something registered can only draw on this one.
    void makeRenderer() {
        if (!lightmorph::vulkan::registeredFactoriesAcceptFrozenInput() || !ALooper_forThread() ||
            isPropertySet("debug.morphglass.render_thread", '0')) {
            renderer = std::make_unique<lightmorph::vulkan::LayerRenderer>(device);
            configure(*renderer);
            renderer->setLayer(windowScene->layer());
            renderer->setRedrawHandler([this] { wake(); });
            openPerformanceHint();
            return;
        }
        notifications = std::make_unique<MainThreadCall>([this] {
            try {
                renderThread->processNotifications();
            } catch (const std::exception &error) {
                LIGHTMORPH_REPORT_ERROR(kLogCategory, "A notification failed: ", error.what());
            }
            if (isLost) {
                wake();
            }
        });
        auto hooks = renderThreadHooks();
        hooks.turn = [this, turn = std::move(hooks.turn)](const std::function<void()> &work) {
            drawingDate = AndroidHost::monotonicTimeSeconds();
            turn(work);
            if (device->isLost() && !isLost.exchange(true)) {
                // The next tick replaces it.
                notifications->request();
            }
        };
        hooks.rendered = [this](lightmorph::vulkan::LayerRenderer &drawing) {
            submittedFrames = drawing.submittedFrameCount();
            reportFrame(drawing);
            if (frameLogEnabled) {
                char times[32];
                std::snprintf(times, sizeof(times), "tot=%.2f", drawing.frameMetrics().totalMS);
                printFrame(drawing, times);
            }
        };
        renderThread = std::make_unique<lightmorph::vulkan::RenderThread>(
            device,
            [this](lightmorph::vulkan::LayerRenderer &drawing) { configure(drawing); },
            std::move(hooks)
        );
        renderThread->setSuspended(true);
        openPerformanceHint();
        renderThread->setNotificationHandler([call = notifications.get()] { call->request(); });
        renderThread->setCommitRequestHandler([this] { wake(); });
        renderThread->setLayer(windowScene->layer());
    }

    void reportStatusBarStyle() {
        if (statusBarStyleCallback && windowScene) {
            statusBarStyleCallback(windowScene->preferredStatusBarStyle());
        }
    }

    void reportHomeIndicatorAutoHidden() {
        if (homeIndicatorAutoHiddenCallback && windowScene) {
            homeIndicatorAutoHiddenCallback(windowScene->prefersHomeIndicatorAutoHidden());
        }
    }
};

AndroidHost::AndroidHost() : state_(std::make_unique<State>()) {}

AndroidHost::~AndroidHost() {
    detachSurface();
    // It uses the rest of the state until it ends.
    state_->renderThread.reset();
}

std::shared_ptr<AndroidHost> AndroidHost::create(
    const Options &options,
    std::function<void(lightmorph::vulkan::Device &)> deviceReadyHandler,
    std::function<std::shared_ptr<ViewController>()> makeRootViewController
) {
    installAndroidDiagnosticsOnce();
    android::connectToSystem();

    auto host = std::shared_ptr<AndroidHost>(new AndroidHost());
    State &state = *host->state_;
    state.options = options;
    state.television = options.isTelevision;

    state.deviceOptions.enablesValidation = options.enablesValidation;
    state.deviceOptions.enablesSurfaceExtensions = true;
    state.deviceOptions.pipelineCacheDirectory = options.pipelineCacheDirectory;
    state.deviceReadyHandler = std::move(deviceReadyHandler);
    if (!state.makeDevice()) {
        LIGHTMORPH_REPORT_ERROR(kLogCategory, "Failed to create Vulkan device for MorphglassAndroidHost");
        return nullptr;
    }
    if (options.enablesValidation && state.device->enablesValidation()) {
        LIGHTMORPH_TRACE(kLogCategory, "Khronos validation enabled");
    }

    state.windowScene = std::make_shared<WindowScene>();
    state.windowScene->layer()->setBackgroundColor({0, 0, 0, 1});
    state.windowScene->setMediaTimeSource(&AndroidHost::monotonicTimeSeconds);

    State *rawState = &state;
    auto feedbackProvider =
        [rawState](const FeedbackGeneratorConfiguration &config) -> std::unique_ptr<FeedbackPerformer> {
        return std::make_unique<AndroidFeedbackPerformer>(config, [rawState](int kind, double intensity) {
            if (rawState->hapticCallback) {
                rawState->hapticCallback(kind, intensity);
            }
        });
    };
    state.windowScene->setFeedbackPerformerProvider(feedbackProvider);
    if (!Application::feedbackPerformerProvider()) {
        Application::setFeedbackPerformerProvider(feedbackProvider);
    }

    state.windowScene->setStatusBarAppearanceHandler([rawState] { rawState->reportStatusBarStyle(); });
    state.windowScene->setHomeIndicatorAutoHiddenHandler([rawState] {
        rawState->reportHomeIndicatorAutoHidden();
        rawState->wake();
    });

    state.contentWindow = std::make_shared<Window>();
    state.windowScene->addWindow(state.contentWindow);
    state.applyTraits();

    state.makeRenderer();

    if (makeRootViewController) {
        state.rootViewController = makeRootViewController();
        if (state.rootViewController) {
            state.contentWindow->setRootViewController(state.rootViewController);
            state.rootView = state.rootViewController->view();
        }
    }
    state.contentWindow->makeKeyAndVisible();
    state.reportStatusBarStyle();
    state.reportHomeIndicatorAutoHidden();
    return host;
}

const std::shared_ptr<WindowScene> &AndroidHost::windowScene() const {
    return state_->windowScene;
}

const std::shared_ptr<Window> &AndroidHost::contentWindow() const {
    return state_->contentWindow;
}

lightmorph::vulkan::Device *AndroidHost::device() const {
    return state_->device.get();
}

void AndroidHost::setNeedsRedraw() {
    state_->perform([](lightmorph::vulkan::LayerRenderer &renderer) { renderer.setNeedsRedraw(); });
    state_->wake();
}

uint64_t AndroidHost::submittedFrameCount() const {
    return state_->renderer ? state_->renderer->submittedFrameCount() : state_->submittedFrames.load();
}

void AndroidHost::setWakeCallback(std::function<void()> callback) {
    state_->wakeCallback = std::move(callback);
}

void AndroidHost::setStatusBarStyleCallback(std::function<void(StatusBarStyle)> callback) {
    state_->statusBarStyleCallback = std::move(callback);
    state_->reportStatusBarStyle();
}

void AndroidHost::setHomeIndicatorAutoHiddenCallback(std::function<void(bool)> callback) {
    state_->homeIndicatorAutoHiddenCallback = std::move(callback);
    state_->reportHomeIndicatorAutoHidden();
}

void AndroidHost::setHapticCallback(std::function<void(int, double)> callback) {
    state_->hapticCallback = std::move(callback);
}

void AndroidHost::connectTextInput(JNIEnv *env, jobject hostView) {
    State *state = state_.get();
    state->textInputBridge.emplace(
        env,
        hostView,
        *state->windowScene,
        [state](const auto &action) { state->type(action); },
        [state](double height) {
            state->windowScene->setKeyboardHeight(std::max(height, 0.0));
            state->wake();
        }
    );
}

bool AndroidHost::isTelevision(JNIEnv *env, jobject hostView) {
    const jclass viewClass = env->GetObjectClass(hostView);
    const bool television =
        env->CallBooleanMethod(hostView, env->GetMethodID(viewClass, "isTelevision", "()Z")) == JNI_TRUE;
    env->DeleteLocalRef(viewClass);
    return television;
}

void AndroidHost::connectAccessibility(JNIEnv *env, jobject hostView) {
    State *state = state_.get();
    state->television = state->options.isTelevision || isTelevision(env, hostView);
    const jclass viewClass = env->GetObjectClass(hostView);
    if (!isPropertySet("debug.morphglass.frame_pacing", '0')) {
        state->presentationTimeField = env->GetFieldID(viewClass, "presentationTimeNanos", "J");
        state->refreshIntervalField = env->GetFieldID(viewClass, "refreshIntervalNanos", "J");
        state->frameDeadlineField = env->GetFieldID(viewClass, "frameDeadlineNanos", "J");
        state->hostView = {env->NewGlobalRef(hostView), [](jobject view) {
                               if (JNIEnv *current = android::currentJNIEnv()) {
                                   current->DeleteGlobalRef(view);
                               }
                           }};
    }
    env->DeleteLocalRef(viewClass);
    state->accessibility.emplace(env, hostView, [state] { state->wake(); });
    state->windowScene->setAccessibilityAnnouncementHandler([state](const std::string &announcement) {
        state->accessibility->announce(announcement);
    });
}

void AndroidHost::updateEnvironment(
    double displayScale,
    bool systemDarkMode,
    bool rightToLeft,
    EdgeInsets safeAreaInsets,
    double displayCornerRadius
) {
    State &state = *state_;
    if (state.television) {
        safeAreaInsets = television::safeAreaInsets;
    }
    const double sanitizedScale = (std::isfinite(displayScale) && displayScale > 0.0) ? displayScale : 1.0;
    const double sanitizedCorner =
        (std::isfinite(displayCornerRadius) && displayCornerRadius >= 0.0) ? displayCornerRadius : 0.0;

    // The view says its environment again when the application comes back from the settings.
    const bool reducesMotion = !systemAnimates();
    const bool increasesContrast = state.accessibility && state.accessibility->increasesContrast();
    const bool traitsChanged = reducesMotion != state.reducesMotion ||
                               increasesContrast != state.increasesContrast ||
                               std::abs(sanitizedScale - state.displayScale) > 1e-4 ||
                               systemDarkMode != state.systemDarkMode || rightToLeft != state.rightToLeft;
    const bool insetsChanged = safeAreaInsets != state.safeAreaInsets;
    const bool cornerChanged = std::abs(sanitizedCorner - state.displayCornerRadius) > 1e-4;

    state.displayScale = sanitizedScale;
    state.systemDarkMode = systemDarkMode;
    state.reducesMotion = reducesMotion;
    state.increasesContrast = increasesContrast;
    state.rightToLeft = rightToLeft;
    state.safeAreaInsets = safeAreaInsets;
    state.displayCornerRadius = sanitizedCorner;

    if (traitsChanged) {
        state.applyTraits();
        state.applyGeometry();
    }
    if (insetsChanged) {
        try {
            state.windowScene->setSafeAreaInsets(safeAreaInsets);
        } catch (const std::exception &error) {
            LIGHTMORPH_REPORT_ERROR(kLogCategory, "Safe area update failed: ", error.what());
        }
    }
    if (cornerChanged && state.pointWidth > 0.0 && state.pointHeight > 0.0) {
        try {
            state.windowScene->setDisplayCorners(
                state.displayCornerRadius, {0.0, 0.0, state.pointWidth, state.pointHeight}
            );
        } catch (const std::exception &error) {
            LIGHTMORPH_REPORT_ERROR(kLogCategory, "Display corner update failed: ", error.what());
        }
    }
    if (traitsChanged || insetsChanged || cornerChanged) {
        state.reportStatusBarStyle();
        state.wake();
    }
}

bool AndroidHost::attachSurface(ANativeWindow *window, int pixelWidth, int pixelHeight) {
    State &state = *state_;
    if (!window) {
        return false;
    }
    state.pixelWidth = pixelWidth;
    state.pixelHeight = pixelHeight;
    ANativeWindow_acquire(window);
    state.window.reset(window);
    const bool draws = state.renderThread || state.renderer;
    if (draws && !state.attachWindow() && !state.isLost) {
        state.window.reset();
        return false;
    }
    state.frameClock.markPaused();
    state.wake();
    return true;
}

void AndroidHost::resizeSurface(int pixelWidth, int pixelHeight) {
    State &state = *state_;
    if (pixelWidth <= 0 || pixelHeight <= 0) {
        return;
    }
    state.pixelWidth = pixelWidth;
    state.pixelHeight = pixelHeight;
    if (state.renderThread && state.hasWindow) {
        // Without waiting for it, for it may be preparing the pipelines of a first launch.
        state.renderThread->setSuspended(true);
        state.perform([&state, pixelWidth, pixelHeight](auto &) {
            state.output->resize(pixelWidth, pixelHeight);
            state.output->refreshSize();
        });
    } else if (state.hasWindow) {
        state.output->resize(pixelWidth, pixelHeight);
        state.output->refreshSize();
        const VkExtent2D liveExtent = state.output->pixelSize();
        if (liveExtent.width > 0 && liveExtent.height > 0) {
            state.pixelWidth = static_cast<int>(liveExtent.width);
            state.pixelHeight = static_cast<int>(liveExtent.height);
        }
    }
    state.applyGeometry();
    state.wake();
}

void AndroidHost::detachSurface() {
    State &state = *state_;
    cancelAllInput();
    if (state.renderThread) {
        state.renderThread->setSuspended(true);
    }
    // The system takes the window back when this returns.
    state.performAndWait([&state](lightmorph::vulkan::LayerRenderer &renderer) {
        state.device->waitUntilIdle();
        if (state.videoSurface) {
            renderer.setVideoPresenter(nullptr);
            state.videoSurface.reset();
        }
        if (state.output->hasWindow()) {
            state.output->detachWindow();
            LIGHTMORPH_TRACE(kLogCategory, "Surface detached");
        }
    });
    state.hasWindow = false;
    state.window.reset();
}

void AndroidHost::trimMemory() {
    state_->perform([](lightmorph::vulkan::LayerRenderer &renderer) {
        renderer.releaseTransientResources();
    });
    detail::discardDecodedImages();
}

double AndroidHost::tick(double frameTimeSeconds) {
    State &state = *state_;
    state.frameScheduled = false;
    state.recoverDevice();
    if (!state.renderer && !state.renderThread) {
        return state.window && state.recoveryDate
                   ? std::max(0.001, *state.recoveryDate - monotonicTimeSeconds())
                   : -1;
    }

    state.tickDate = monotonicTimeSeconds();
    const double time = (std::isfinite(frameTimeSeconds) && frameTimeSeconds > 0.0) ? frameTimeSeconds
                                                                                    : monotonicTimeSeconds();
    const lightmorph::vulkan::PresentationTime shown{
        state.frameTime(state.presentationTimeField),
        state.frameTime(state.refreshIntervalField),
        state.frameTime(state.frameDeadlineField)
    };
    const auto known =
        shown.refresh ? std::optional(static_cast<double>(shown.refresh) * 1e-9) : std::nullopt;
    const UpdateInfo updateInfo{time, state.frameClock.targetTimestamp(time, known)};

    if ((state.frameLogCheckCounter++ & 31u) == 0u) {
        const bool enabled = isPropertySet("debug.morphglass.frame_log");
        if (enabled != state.frameLogEnabled) {
            state.frameLogEnabled = enabled;
            state.perform([enabled](lightmorph::vulkan::LayerRenderer &renderer) {
                renderer.setRecordsFrameMetrics(enabled);
                renderer.setRecordsGPUTimestamps(enabled);
            });
        }
    }
    const bool logFrame = state.frameLogEnabled;
    const double t0 = logFrame ? monotonicTimeSeconds() : 0.0;

    try {
        if (state.renderer && state.hasWindow && state.output->needsSwapchainRecreation()) {
            state.output->refreshSize();
            const VkExtent2D liveExtent = state.output->pixelSize();
            if (liveExtent.width > 0 && liveExtent.height > 0 &&
                (static_cast<int>(liveExtent.width) != state.pixelWidth ||
                 static_cast<int>(liveExtent.height) != state.pixelHeight)) {
                state.pixelWidth = static_cast<int>(liveExtent.width);
                state.pixelHeight = static_cast<int>(liveExtent.height);
                state.applyGeometry();
            }
        }
        const double t1 = logFrame ? monotonicTimeSeconds() : 0.0;
        if (state.accessibility && state.accessibility->hasReader() !=
                                       state.windowScene->traitCollection().accessibilityVoiceOverEnabled) {
            state.applyTraits();
        }
        state.windowScene->update(updateInfo);
        state.updateTextInput();
        const double t2 = logFrame ? monotonicTimeSeconds() : 0.0;
        for (const auto &window : state.windowScene->windows()) {
            if (window->windowScene() == state.windowScene) {
                window->layoutIfNeeded();
            }
        }
        if (state.accessibility) {
            state.accessibility->update(*state.windowScene, time);
        }
        const double t3 = logFrame ? monotonicTimeSeconds() : 0.0;
        const auto times = [&](char (&text)[96]) {
            const double t4 = monotonicTimeSeconds();
            std::snprintf(
                text,
                sizeof(text),
                "tick=%.2f ref=%.2f upd=%.2f lay=%.2f ren=%.2f",
                (t4 - t0) * 1000.0,
                (t1 - t0) * 1000.0,
                (t2 - t1) * 1000.0,
                (t3 - t2) * 1000.0,
                (t4 - t3) * 1000.0
            );
            return text;
        };
        if (state.hasWindow && state.pixelWidth > 0 && state.pixelHeight > 0) {
            char text[96];
            if (state.performanceHint) {
                const double now = monotonicTimeSeconds();
                const double budget =
                    shown.deadline ? static_cast<double>(shown.deadline) * 1e-9 - time : 0.0;
                state.performanceHint->setLayout(
                    state.tickDate, now - state.tickDate, budget, static_cast<double>(shown.interval) * 1e-9
                );
                if (state.renderer) {
                    state.drawingDate = now;
                }
            }
            if (state.renderThread) {
                if (state.renderThread->commitIfNeeded(shown) != 0 && logFrame) {
                    __android_log_print(ANDROID_LOG_INFO, "LIGHTMORPH_ANDROID_FRAME", "MAIN %s", times(text));
                }
                state.renderThread->setSuspended(false);
            } else if (state.renderer->needsRedraw()) {
                state.output->setPresentationTime(shown);
                const bool rendered = state.renderer->renderIfNeeded();
                if (rendered) {
                    state.reportFrame(*state.renderer);
                }
                if (logFrame && rendered) {
                    printFrame(*state.renderer, times(text));
                }
            } else if (state.renderer->hasPendingWork()) {
                state.renderer->pollCompletedWork();
            }
        }
    } catch (const std::exception &error) {
        LIGHTMORPH_REPORT_ERROR(kLogCategory, "Frame tick failed: ", error.what());
    }

    if (state.renderer && state.device->isLost()) {
        state.isLost = true;
    }
    if (state.isLost) {
        state.frameScheduled = true;
        return 0;
    }
    const bool isDrawing = state.renderThread
                               ? state.renderThread->needsCommit()
                               : state.renderer->needsRedraw() || state.renderer->hasPendingWork();
    const bool keepRunning =
        state.hasWindow && (isDrawing || state.windowScene->hasPendingUpdatesBesidesTimers());
    if (keepRunning) {
        state.frameScheduled = true;
        state.settlingDate.reset();
        return 0;
    }
    state.frameClock.markPaused();
    if (!state.hasWindow) {
        return -1;
    }
    const double now = monotonicTimeSeconds();
    const auto timerDate = state.windowScene->pendingTimerDate();
    const double timerDelay = timerDate ? std::max(0.001, *timerDate - now) : -1;
    // When nothing has moved for a while, what the last animation needed goes back to the system. An
    // application may always have a timer to wait for.
    if (!state.settlingDate) {
        state.settlingDate = now + 2;
    }
    if (now < *state.settlingDate) {
        const double settlingDelay = *state.settlingDate - now;
        return timerDate ? std::min(timerDelay, settlingDelay) : settlingDelay;
    }
    if (std::isfinite(*state.settlingDate)) {
        state.settlingDate = -std::numeric_limits<double>::infinity();
        state.perform([](lightmorph::vulkan::LayerRenderer &renderer) { renderer.trimIdleResources(); });
        detail::discardDecodedImages();
    }
    return timerDelay;
}

void AndroidHost::pointerEvent(
    PointerPhase phase,
    int pointerId,
    PointerKind kind,
    lightmorph::Point locationPoints,
    double pressure,
    int buttonBits,
    int modifierBits,
    double eventTimeSeconds
) {
    State &state = *state_;
    const double timestamp = state.normalizeEventTime(eventTimeSeconds);

    if (phase == PointerPhase::Began) {
        std::erase_if(state.contacts, [&](const State::ActiveContact &entry) {
            return entry.pointerId == pointerId;
        });
        State::ActiveContact entry;
        entry.pointerId = pointerId;
        entry.contact.identifier = ++state.nextIdentifier;
        const bool simulatesTouch =
            kind == PointerKind::Mouse && !state.windowScene->drawsPointer() &&
            (buttonBits == 0 || static_cast<EventButtonMask>(buttonBits) == EventButtonMask::Primary);
        entry.contact.kind = simulatesTouch ? PointerKind::Touch : kind;
        if (entry.contact.kind == PointerKind::Mouse) {
            entry.contact.pathIndex = 0;
        }
        state.contacts.push_back(entry);
    }

    State::ActiveContact *changed = state.findContact(pointerId);
    if (!changed) {
        return;
    }

    kind = changed->contact.kind;
    changed->contact.phase = phase;
    changed->contact.location = locationPoints;
    changed->contact.pressure = pressure;
    if (kind == PointerKind::Mouse && (phase == PointerPhase::Began || phase == PointerPhase::Moved)) {
        state.buttons = static_cast<EventButtonMask>(buttonBits);
    }
    state.modifiers = static_cast<KeyModifierFlags>(modifierBits);

    TouchesFrame frame;
    frame.timestamp = timestamp;
    frame.buttonMask = kind == PointerKind::Mouse ? state.buttons : EventButtonMask::None;
    frame.modifierFlags = state.modifiers;
    for (auto &entry : state.contacts) {
        if (&entry != changed) {
            entry.contact.phase = PointerPhase::Moved;
        }
        frame.contacts.push_back(entry.contact);
    }

    if (phase == PointerPhase::Ended || phase == PointerPhase::Cancelled) {
        std::erase_if(state.contacts, [&](const State::ActiveContact &entry) {
            return entry.pointerId == pointerId;
        });
        if (kind == PointerKind::Mouse) {
            state.buttons = EventButtonMask::None;
        }
    }

    try {
        state.windowScene->sendEvent(frame);
        if (phase == PointerPhase::Ended && state.textInputWantsKeyboard && state.textInputBridge &&
            state.windowScene->hasTextInputAt(locationPoints)) {
            state.textInputBridge->show();
        }
    } catch (const std::exception &error) {
        LIGHTMORPH_REPORT_ERROR(kLogCategory, "Touch dispatch failed: ", error.what());
    }
    state.wake();
}

void AndroidHost::hoverEvent(
    lightmorph::Point locationPoints, bool exited, int modifierBits, double eventTimeSeconds
) {
    State &state = *state_;
    const double timestamp = state.normalizeEventTime(eventTimeSeconds);
    try {
        state.windowScene->dispatchHover({
            locationPoints,
            exited,
            static_cast<uint32_t>(modifierBits),
            timestamp,
        });
    } catch (const std::exception &error) {
        LIGHTMORPH_REPORT_ERROR(kLogCategory, "Hover dispatch failed: ", error.what());
    }
    state.wake();
}

void AndroidHost::scrollWheelEvent(
    lightmorph::Point locationPoints, lightmorph::Point deltaPoints, int modifierBits, double eventTimeSeconds
) {
    State &state = *state_;
    const double timestamp = state.normalizeEventTime(eventTimeSeconds);
    try {
        ScrollFrame begin{};
        begin.location = locationPoints;
        begin.delta = {0.0, 0.0};
        begin.phase = InputPhase::Began;
        begin.source = ScrollSource::Mouse;
        begin.hasDigitizerSurface = false;
        begin.modifiers = static_cast<uint32_t>(modifierBits);
        begin.timestamp = timestamp;
        state.windowScene->dispatchScroll(begin);

        ScrollFrame changed = begin;
        changed.delta = deltaPoints;
        changed.phase = InputPhase::Changed;
        state.windowScene->dispatchScroll(changed);

        ScrollFrame end = begin;
        end.phase = InputPhase::Ended;
        state.windowScene->dispatchScroll(end);
    } catch (const std::exception &error) {
        LIGHTMORPH_REPORT_ERROR(kLogCategory, "Scroll dispatch failed: ", error.what());
    }
    state.wake();
}

void AndroidHost::keyEvent(const KeyEvent &event) {
    State &state = *state_;
    try {
        state.windowScene->dispatchKey(event);
    } catch (const std::exception &error) {
        LIGHTMORPH_REPORT_ERROR(kLogCategory, "Key dispatch failed: ", error.what());
    }
    state.wake();
}

void AndroidHost::insertText(std::string_view text) {
    state_->type([&](TextInput &input) { input.insertText(text); });
}

void AndroidHost::setMarkedText(std::string_view text, TextRange selection) {
    state_->type([&](TextInput &input) { input.setMarkedText(text, selection); });
}

void AndroidHost::unmarkText() {
    state_->type([](TextInput &input) { input.unmarkText(); });
}

void AndroidHost::cancelAllInput() {
    State &state = *state_;
    state.contacts.clear();
    state.buttons = EventButtonMask::None;
    if (state.windowScene) {
        try {
            state.windowScene->cancelAllPointers();
        } catch (const std::exception &error) {
            LIGHTMORPH_REPORT_ERROR(kLogCategory, "Cancel pointers failed: ", error.what());
        }
    }
}

bool AndroidHost::handleBackPressed() {
    State &state = *state_;
    try {
        if (state.windowScene->goBack()) {
            state.wake();
            return true;
        }
    } catch (const std::exception &error) {
        LIGHTMORPH_REPORT_ERROR(kLogCategory, "Back navigation failed: ", error.what());
    }
    return false;
}

} // namespace morphglass
