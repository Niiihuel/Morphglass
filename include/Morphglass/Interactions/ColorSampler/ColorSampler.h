//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Colors/Color.h"
#include <functional>
#include <memory>
#include <optional>

namespace morphglass {
class Window;

// Takes a color of what a window shows, with a loupe over its pixels. The loupe is where the pointer is, and
// a finger anywhere moves it from the middle of the window. A press, or lifting the finger, chooses the pixel
// in the middle of the loupe, and Escape none.
// shortcut: not what is outside the window, ask the system for it where it lets an app read the screen.
class ColorSampler final {
    public:
    using Handler = std::function<void(std::optional<Color>)>;

    // The handler is called once.
    static void show(const std::shared_ptr<Window> &window, Handler handler);
};
} // namespace morphglass
