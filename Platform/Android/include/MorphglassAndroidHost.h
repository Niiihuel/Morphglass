//
//  Created by ktiays on 2026/11/18.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Morphglass/Application/Window.h"
#include "Morphglass/Application/WindowScene.h"
#include "Morphglass/Controllers/ViewController.h"
#include <android/native_window.h>
#include <jni.h>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace lightmorph::vulkan {
class Device;
} // namespace lightmorph::vulkan

namespace morphglass {

class AndroidHost final {
    public:
    struct Options {
        bool enablesValidation = false;
        std::optional<UserInterfaceStyle> appearanceOverride;
        // A television's scene (UserInterfaceIdiom::TV) from the start, for the root view controller as well:
        // `isTelevision(env, hostView)`. Otherwise it is one since `connectAccessibility`.
        bool isTelevision = false;
        // The app's cache folder, where compiled pipelines stay between launches. Empty: they are not kept.
        std::filesystem::path pipelineCacheDirectory;
    };

    // Whether the system says that this is a television.
    static bool isTelevision(JNIEnv *env, jobject hostView);

    ~AndroidHost();

    AndroidHost(const AndroidHost &) = delete;
    AndroidHost &operator=(const AndroidHost &) = delete;

    // `deviceReadyHandler` hears of each device: another one takes the place of a device that was lost.
    static std::shared_ptr<AndroidHost> create(
        const Options &options,
        std::function<void(lightmorph::vulkan::Device &)> deviceReadyHandler,
        std::function<std::shared_ptr<ViewController>()> makeRootViewController
    );

    const std::shared_ptr<WindowScene> &windowScene() const;
    const std::shared_ptr<Window> &contentWindow() const;
    // Belongs to the thread that draws: elsewhere, only for what never changes of it. Ask for it each time,
    // for another one takes its place when it is lost.
    lightmorph::vulkan::Device *device() const;
    // Draws the scene again, although nothing changed in it.
    void setNeedsRedraw();
    uint64_t submittedFrameCount() const;

    void setWakeCallback(std::function<void()> callback);
    void setStatusBarStyleCallback(std::function<void(StatusBarStyle)> callback);
    void setHomeIndicatorAutoHiddenCallback(std::function<void(bool)> callback);
    void setHapticCallback(std::function<void(int kind, double intensity)> callback);

    // Shows and hides the system's keyboard over `hostView`, a MorphglassHostView, and gives it the text
    // around the caret, for as long as this host lives.
    void connectTextInput(JNIEnv *env, jobject hostView);

    // Lets TalkBack and other services read and operate the scene through `hostView`, a MorphglassHostView,
    // for as long as this host lives.
    void connectAccessibility(JNIEnv *env, jobject hostView);

    void updateEnvironment(
        double displayScale,
        bool systemDarkMode,
        bool rightToLeft,
        EdgeInsets safeAreaInsets,
        double displayCornerRadius
    );

    bool attachSurface(ANativeWindow *window, int pixelWidth, int pixelHeight);
    void resizeSurface(int pixelWidth, int pixelHeight);
    void detachSurface();
    void trimMemory();

    // Advances animations, layouts, and Vulkan rendering for a Choreographer frame timestamp
    // (seconds on `CLOCK_MONOTONIC`). Returns how many seconds later it needs the next one: 0 for the next
    // frame, more when only a timer is due, and a negative number when nothing is.
    double tick(double frameTimeSeconds);

    void pointerEvent(
        PointerPhase phase,
        int pointerId,
        PointerKind kind,
        lightmorph::Point locationPoints,
        double pressure,
        int buttonBits,
        int modifierBits,
        double eventTimeSeconds
    );

    void hoverEvent(lightmorph::Point locationPoints, bool exited, int modifierBits, double eventTimeSeconds);

    void scrollWheelEvent(
        lightmorph::Point locationPoints,
        lightmorph::Point deltaPoints,
        int modifierBits,
        double eventTimeSeconds
    );

    void keyEvent(const KeyEvent &event);

    // What the user types and composes in the keyboard, in UTF-8, for the responder that takes text.
    void insertText(std::string_view text);
    void setMarkedText(std::string_view text, TextRange selection);
    void unmarkText();

    void cancelAllInput();

    // Dismisses any presented alert/modal or pops the active navigation stack if deeper than root.
    // Returns true when handled inside Morphglass, false when the Activity should finish/navigate back.
    bool handleBackPressed();

    static double monotonicTimeSeconds();

    private:
    AndroidHost();

    struct State;
    std::unique_ptr<State> state_;
};

} // namespace morphglass
