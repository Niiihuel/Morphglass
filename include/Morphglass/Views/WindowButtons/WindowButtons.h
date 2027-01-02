//
//  Created by niihuel on 2027/1/1.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/View/View.h"
#include <array>
#include <cstdint>
#include <functional>
#include <memory>

namespace morphglass {
class HoverGestureRecognizer;

// What closes a window, puts it away and fills the screen with it, as the lights of a Mac: their signs come
// with the pointer, and their colors leave while another window is in use. Measured on macOS 27.
class WindowButtons final : public View {
    public:
    enum class Kind : uint8_t { Close, Minimize, Zoom };

    // Without one of them its light is gray.
    struct Handlers {
        std::function<void()> close;
        std::function<void()> minimize;
        std::function<void()> zoom;
    };

    // From the edges of the window, in one with a toolbar and in one with only a title.
    static constexpr double besideToolbar = 18;
    static constexpr double besideTitle = 8;
    // What a toolbar leaves for them, from the edge of the window.
    static constexpr double room = 88;

    static std::shared_ptr<WindowButtons> create(Handlers handlers, double margin = besideToolbar);

    // Whether the window is the one in use.
    void setActive(bool isActive);

    // With changes that are not kept: the one that closes it has a dot.
    void setEdited(bool isEdited);

    std::shared_ptr<View> button(Kind kind) const;

    private:
    class Light;

    WindowButtons() = default;

    void hovered(HoverGestureRecognizer &gesture);

    void update();

    std::array<std::shared_ptr<Light>, 3> lights_;
    bool isActive_ = true;
    bool isHovered_ = false;
    bool isEdited_ = false;
};

} // namespace morphglass
