//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Application/Internal/InputWindow.h"
#include "Morphglass/Views/Toolbar/Toolbar.h"
#include "Source/Glass/GlassGroupView/GlassGroupView.h"
#include "Source/Glass/ViewGlass/ViewGlass.h"
#include <utility>

namespace morphglass::detail {
namespace {
// Measured in iOS 27. A toolbar's glass is taller than the bar.
constexpr double toolbarOverflow = 2;
// The top corners of the keyboard's glass. The others are the display's.
constexpr double keyboardCornerRadius = 27;
} // namespace

class InputWindow::Panel final : public View {
    public:
    void setContent(const std::shared_ptr<View> &view, bool isKeyboard) {
        view_ = view;
        isToolbar_ = std::dynamic_pointer_cast<Toolbar>(view) != nullptr;
        if (isKeyboard) {
            shape_ = std::make_shared<View>();
            shape_->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
            shape_->setCornerConfiguration(
                CornerConfiguration::uniformEdges(
                    CornerRadius::fixed(keyboardCornerRadius), CornerRadius::containerConcentric()
                )
            );
            glass_ = std::make_shared<glass::GlassGroupView>();
            glass_->setUserInteractionEnabled(false);
            addSubview(glass_);
            addSubview(shape_);
            glass_->addTrackedElement(shape_);
        }
        addSubview(view);
    }

    double heightFor(lightmorph::Size available) const {
        if (isToolbar_) {
            return view_->sizeThatFits(available).height - 2 * toolbarOverflow;
        }
        const double height = view_->bounds().size.height;
        return height > 0 ? height : view_->sizeThatFits(available).height;
    }

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        const auto size = bounds().size;
        if (glass_) {
            glass_->setFrame(bounds());
            shape_->setFrame(bounds());
            if (glassSize_ != size) {
                resolveGlass();
            }
        }
        // Another place may have it by now.
        if (view_->superview().get() != this) {
            return;
        }
        view_->setFrame(
            isToolbar_ ? lightmorph::Rect{0, -toolbarOverflow, size.width, size.height + 2 * toolbarOverflow}
                       : bounds()
        );
    }

    void traitCollectionDidChange(const TraitCollection &previous) override {
        View::traitCollectionDidChange(previous);
        if (glass_) {
            resolveGlass();
        }
    }

    private:
    void resolveGlass() {
        glassSize_ = bounds().size;
        glass_->setResolvedGlass(
            glass::ViewGlass{.variant = glass::GlassVariant::Keyboard}.resolve(glassSize_, traitCollection())
        );
    }

    std::shared_ptr<View> view_;
    // The glass behind the keys, and its shape.
    std::shared_ptr<glass::GlassGroupView> glass_;
    std::shared_ptr<View> shape_;
    lightmorph::Size glassSize_;
    bool isToolbar_ = false;
};

InputWindow::InputWindow() {
    // Over what is presented and under the home indicator.
    setWindowLevel(AlertLevel + 1);
}

bool InputWindow::setContent(
    const std::shared_ptr<View> &inputView, const std::shared_ptr<View> &accessory, bool animated
) {
    if (inputView == keyboard_.view && accessory == bar_.view) {
        return false;
    }
    // The two move as one. The bar's height is that of the one that leaves or, without one, that of the one
    // that comes.
    const double height = bounds().size.height;
    const double barHeight = bar_.height;
    replace(bar_, accessory, height, animated);
    replace(keyboard_, inputView, height + (barHeight > 0 ? barHeight : bar_.height), animated);
    setNeedsLayout();
    return true;
}

void InputWindow::replace(Item &item, const std::shared_ptr<View> &view, double hidden, bool animated) {
    if (item.view == view) {
        return;
    }
    const auto size = bounds().size;
    const auto leaving = std::exchange(item.panel, nullptr);
    const double top = leaving && view ? leaving->center().y - item.height / 2 : hidden;
    item.view = view;
    if (view) {
        // One that has not left yet comes back from where it is.
        const auto superview = view->superview();
        item.panel = std::dynamic_pointer_cast<Panel>(superview);
        if (!item.panel || superview->superview().get() != this) {
            item.panel = std::make_shared<Panel>();
            item.panel->setContent(view, &item == &keyboard_);
            item.height = item.panel->heightFor(size);
            addSubview(item.panel);
            View::performWithoutAnimation([&] {
                item.panel->setFrame({0, top, size.width, item.height});
                item.panel->layoutIfNeeded();
            });
        } else {
            item.height = item.panel->bounds().size.height;
        }
    }
    if (!leaving) {
        return;
    }
    // Another one takes its place at once, as in iOS.
    if (view || !animated) {
        leaving->removeFromSuperview();
        return;
    }
    View::animateSpring(
        keyboardResponse,
        0,
        0,
        0,
        {},
        [&] { leaving->setFrame({0, hidden, size.width, item.height}); },
        [this, weak = std::weak_ptr(leaving)](bool) {
            const auto panel = weak.lock();
            if (panel && panel != keyboard_.panel && panel != bar_.panel) {
                panel->removeFromSuperview();
            }
        }
    );
    item.height = 0;
}

double InputWindow::coveredHeight() const {
    return (keyboard_.view ? keyboard_.height : bottom_) + bar_.height;
}

void InputWindow::setBottom(double height) {
    if (height != bottom_) {
        bottom_ = height;
        setNeedsLayout();
    }
}

std::shared_ptr<View> InputWindow::hitTest(lightmorph::Point point) {
    const auto hit = Window::hitTest(point);
    return hit.get() == this ? nullptr : hit;
}

void InputWindow::layoutSubviews() {
    Window::layoutSubviews();
    const auto size = bounds().size;
    if (keyboard_.panel) {
        keyboard_.panel->setFrame({0, size.height - keyboard_.height, size.width, keyboard_.height});
    }
    if (bar_.panel) {
        bar_.panel->setFrame({0, size.height - coveredHeight(), size.width, bar_.height});
    }
}
} // namespace morphglass::detail
