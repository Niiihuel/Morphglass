//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Scene/Layer.h"
#include <memory>
#include <optional>
#include <vector>

namespace morphglass {
class View;
class ViewController;
class Window;

namespace detail {
class FocusLift;
}

enum class FocusHeading { Next, Previous, Up, Down, Left, Right };

// The ring around the focused view, in its coordinates.
// What a television's focus makes of a view, which comes closer there instead of having a ring: a control or
// a row over a white plate a little bigger than it, or a card or a picture that grows as a whole, the picture
// without a plate.
enum class FocusStyle { Control, Row, Card, Picture };

struct FocusEffect {
    lightmorph::Rect rect;
    double cornerRadius = 0;
    // The part of the view that the ring moves along with, which the rectangle is in. The view without one.
    // It can also be the row that the view is in.
    std::shared_ptr<View> part;
    FocusStyle style = FocusStyle::Control;
};

// Which view of a window the keyboard acts on. Tab and Shift+Tab go through the views that can be focused, in
// reading order, and the arrows to the one on that side. A field that takes text is focused while it is the
// first responder. A press of a pointer or a finger takes the ring away, and the next Tab goes on from there.
//
// On a television something always has the focus, which the arrows of the remote move and nothing takes away.
// A page that comes to the front gets it, on the view that the page prefers
// (ViewController::preferredFocusedView), on the one that had it, or on the first one.
class FocusSystem {
    public:
    explicit FocusSystem(Window &window) : window_(window) {}

    // Null without any, and when the one it was cannot be focused anymore.
    std::shared_ptr<View> focusedView() const;

    // Scrolls to the view and shows its focusEffect(). Null takes the focus away. Returns false if the view
    // cannot be focused, or the field being edited does not end.
    bool focus(const std::shared_ptr<View> &view);

    // For a view that will show something else, such as a cell that goes back to its list. Does nothing if
    // another view is focused.
    void removeFocus(const View &view);

    // Returns false if there is no other view that way.
    bool moveFocus(FocusHeading heading);

    // On a television, gives the focus to something in front if nothing there has it. The scene does it in
    // each frame.
    void updateFocusIfNeeded();

    // Whether what the window shows in front, such as a menu, takes the keys and has its own way through
    // them.
    bool responderTakesKeys() const;

    // While the remote presses it, what is focused goes back nearly to its size.
    void setPressed(bool pressed);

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

    bool isTelevision() const;

    bool canHoldFocus(const View &view) const;

    Window &window_;
    std::weak_ptr<View> focused_;
    // Where Tab goes on from without a focused view.
    std::weak_ptr<View> last_;
    // Those that had the focus of a television, the last one at the end, and where the last one was.
    std::vector<std::weak_ptr<View>> history_;
    std::optional<lightmorph::Rect> lastFrame_;
    std::weak_ptr<ViewController> front_;
    std::shared_ptr<Ring> ring_;
    std::shared_ptr<Ring> fieldRing_;
    std::shared_ptr<detail::FocusLift> lift_;
};
} // namespace morphglass
