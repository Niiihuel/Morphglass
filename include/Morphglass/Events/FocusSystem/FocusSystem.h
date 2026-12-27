//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Scene/Layer.h"
#include <memory>
#include <vector>

namespace morphglass {
class View;
class Window;

enum class FocusHeading { Next, Previous, Up, Down, Left, Right };

// The ring around the focused view, in its coordinates.
struct FocusEffect {
    lightmorph::Rect rect;
    double cornerRadius = 0;
    // The part of the view that the ring moves along with, which the rectangle is in. The view without one.
    std::shared_ptr<View> part;
};

// Which view of a window the keyboard acts on. Tab and Shift+Tab go through the views that can be focused, in
// reading order, and the arrows to the one on that side. A field that takes text is focused while it is the
// first responder. A press of a pointer or a finger takes the ring away, and the next Tab goes on from there.
class FocusSystem {
    public:
    explicit FocusSystem(Window &window) : window_(window) {}

    // Null without any, and when the one it was cannot be focused anymore.
    std::shared_ptr<View> focusedView() const;

    // Scrolls to the view and shows the ring around it. Null takes the focus away. Returns false if the view
    // cannot be focused, or the field being edited does not end.
    bool focus(const std::shared_ptr<View> &view);

    // For a view that will show something else, such as a cell that goes back to its list. Does nothing if
    // another view is focused.
    void removeFocus(const View &view);

    // Returns false if there is no other view that way.
    bool moveFocus(FocusHeading heading);

    // What the keyboard can reach: the window, or the presented controller's view that covers it.
    std::shared_ptr<View> scope() const;

    private:
    friend class Window;

    class Ring;

    void setFocused(const std::shared_ptr<View> &view);

    // On the Mac a field shows the ring as long as it takes the keys, however it was reached.
    void firstResponderDidChange(const std::shared_ptr<View> &view);

    // The views that can be focused, in reading order.
    std::vector<std::shared_ptr<View>> candidates() const;

    Window &window_;
    std::weak_ptr<View> focused_;
    // Where Tab goes on from without a focused view.
    std::weak_ptr<View> last_;
    std::shared_ptr<Ring> ring_;
    std::shared_ptr<Ring> fieldRing_;
};
} // namespace morphglass
