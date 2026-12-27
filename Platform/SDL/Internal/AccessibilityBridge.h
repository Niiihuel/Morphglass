//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <functional>
#include <memory>
#include <optional>

struct SDL_Window;

namespace morphglass {
class WindowScene;
}

namespace morphglass::detail {
#if defined(MORPHGLASS_ACCESSKIT)
// Tells the screen reader what the window's scene has, and does what it asks for. It costs nothing until
// there is one. Everything but `wake` runs on the UI thread.
class AccessibilityBridge {
    public:
    // `wake` asks for a frame, from any thread.
    AccessibilityBridge(SDL_Window *window, std::function<void()> wake);

    ~AccessibilityBridge();

    void setWindowFocused(bool focused);

    bool hasRequests() const;

    void performActions();

    // After each layout, at `time` in seconds. Pixels per point are `scale`.
    void update(WindowScene &scene, double scale, double time);

    // When to update again although nothing else happens.
    std::optional<double> nextUpdate() const;

    private:
    struct State;
    std::unique_ptr<State> state_;
};
#else
// shortcut: without a bridge a screen reader gets only the window's title, add AccessKit's for Windows.
class AccessibilityBridge {
    public:
    AccessibilityBridge(SDL_Window *, std::function<void()>) {}

    void setWindowFocused(bool) {}

    bool hasRequests() const {
        return false;
    }

    void performActions() {}

    void update(WindowScene &, double, double) {}

    std::optional<double> nextUpdate() const {
        return std::nullopt;
    }
};
#endif
} // namespace morphglass::detail
