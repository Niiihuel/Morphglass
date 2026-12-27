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
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace lightmorph::vulkan {
class Device;
class LayerRenderer;
} // namespace lightmorph::vulkan

namespace morphglass {

class AndroidHost final {
    public:
    struct Options {
        bool enablesValidation = false;
        std::optional<UserInterfaceStyle> appearanceOverride;
        // The app's cache folder, where compiled pipelines stay between launches. Empty: they are not kept.
        std::filesystem::path pipelineCacheDirectory;
    };

    ~AndroidHost();

    AndroidHost(const AndroidHost &) = delete;
    AndroidHost &operator=(const AndroidHost &) = delete;

    static std::shared_ptr<AndroidHost> create(
        const Options &options,
        std::function<void(lightmorph::vulkan::Device &)> deviceReadyHandler,
        std::function<std::shared_ptr<ViewController>()> makeRootViewController
    );

    const std::shared_ptr<WindowScene> &windowScene() const;
    const std::shared_ptr<Window> &contentWindow() const;
    lightmorph::vulkan::Device *device() const;
    lightmorph::vulkan::LayerRenderer *renderer() const;

    void setWakeCallback(std::function<void()> callback);
    void setStatusBarStyleCallback(std::function<void(StatusBarStyle)> callback);
    void setHomeIndicatorAutoHiddenCallback(std::function<void(bool)> callback);
    void setHapticCallback(std::function<void(int kind, double intensity)> callback);

    // Called when the system's keyboard should show, hide or start over: another responder takes text, or the
    // one that does left a composition by itself.
    void setTextInputCallback(std::function<void(bool active, bool secure)> callback);

    // Lets TalkBack and other services read and operate the scene through `hostView`, a MorphglassHostView, for
    // as long as this host lives.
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
