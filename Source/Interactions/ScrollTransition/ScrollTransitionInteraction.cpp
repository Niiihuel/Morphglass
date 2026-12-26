//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Interactions/ScrollTransition/ScrollTransitionInteraction.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace morphglass {
class ScrollTransitionInteraction::Observer final : public ScrollViewDelegate {
    public:
    explicit Observer(ScrollTransitionInteraction &owner) : owner_(owner) {}

    void scrollViewDidScroll(ScrollView &) override {
        owner_.update();
    }

    void scrollViewDidChangeAdjustedContentInset(ScrollView &) override {
        owner_.update();
    }

    private:
    ScrollTransitionInteraction &owner_;
};

ScrollTransitionInteraction::ScrollTransitionInteraction(Content content, Axis axis)
    : content_(std::move(content)), axis_(axis), observer_(std::make_shared<Observer>(*this)) {
    if (!content_) {
        throw std::invalid_argument("A scroll transition needs something to change");
    }
}

ScrollTransitionInteraction::~ScrollTransitionInteraction() {
    observe(nullptr);
}

std::shared_ptr<ScrollTransitionInteraction>
ScrollTransitionInteraction::interactive(Content content, Axis axis, AnimationCurve curve) {
    const std::shared_ptr<ScrollTransitionInteraction> result(
        new ScrollTransitionInteraction(std::move(content), axis)
    );
    result->curve_ = curve;
    return result;
}

std::shared_ptr<ScrollTransitionInteraction>
ScrollTransitionInteraction::animated(Content content, Axis axis, Animation animation, double threshold) {
    const std::shared_ptr<ScrollTransitionInteraction> result(
        new ScrollTransitionInteraction(std::move(content), axis)
    );
    result->animation_ = std::move(animation);
    result->threshold_ = std::clamp(threshold, 0.0, 1.0);
    return result;
}

void ScrollTransitionInteraction::observe(const std::shared_ptr<ScrollView> &scrollView) {
    const auto previous = scrollView_.lock();
    if (previous == scrollView) {
        return;
    }
    if (previous) {
        previous->removeScrollObserver(observer_);
    }
    scrollView_ = scrollView;
    if (scrollView) {
        scrollView->addScrollObserver(observer_);
    }
}

void ScrollTransitionInteraction::didMoveToView(const std::shared_ptr<View> &view) {
    phase_.reset();
    if (view && view->window()) {
        setNeedsAnimationUpdate();
    } else {
        observe(nullptr);
    }
}

void ScrollTransitionInteraction::didMoveToWindow(
    const std::shared_ptr<Window> &, const std::shared_ptr<Window> &newWindow
) {
    // A cell that is used again begins where it is.
    phase_.reset();
    if (newWindow) {
        setNeedsAnimationUpdate();
    } else {
        observe(nullptr);
    }
}

bool ScrollTransitionInteraction::advanceAnimations(double) {
    // The first frame after the layout.
    const auto target = view();
    std::shared_ptr<ScrollView> scrollView;
    for (auto ancestor = target ? target->superview() : nullptr; ancestor && !scrollView;
         ancestor = ancestor->superview()) {
        scrollView = std::dynamic_pointer_cast<ScrollView>(ancestor);
    }
    observe(scrollView);
    update();
    return false;
}

std::pair<double, double> ScrollTransitionInteraction::visibility(
    const View &view, const std::shared_ptr<ScrollView> &scrollView
) const {
    const auto parent = view.superview();
    const auto size = view.bounds().size;
    const auto center = view.center();
    // Without the transform, which the transition may change.
    const auto place = parent ? parent->convertPointToView(center, scrollView) : std::nullopt;
    if (!place) {
        return {1, 0};
    }
    const auto bounds = scrollView->bounds();
    const auto inset = scrollView->adjustedContentInset();
    const bool vertical = axis_ == Axis::Vertical;
    const double length = vertical ? size.height : size.width;
    const double middle = vertical ? place->y : place->x;
    const double start = vertical ? bounds.origin.y + inset.top_ : bounds.origin.x + inset.left_;
    const double end = vertical ? bounds.origin.y + bounds.size.height - inset.bottom_
                                : bounds.origin.x + bounds.size.width - inset.right_;
    if (length <= 0 || end <= start) {
        return {1, 0};
    }
    const double before = std::max(0.0, start - (middle - length / 2));
    const double after = std::max(0.0, middle + length / 2 - end);
    // One that is larger than what is seen is whole when it fills it.
    const double whole = std::min(length, end - start);
    const double seen = std::clamp((length - before - after) / whole, 0.0, 1.0);
    double side = before > after ? -1 : 1;
    if (!vertical &&
        view.effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft) {
        side = -side;
    }
    return {seen, side};
}

void ScrollTransitionInteraction::update() {
    const auto target = view();
    const auto scrollView = scrollView_.lock();
    if (!target || !scrollView) {
        return;
    }
    const auto [seen, side] = visibility(*target, scrollView);
    const double hidden =
        animation_ ? (seen >= threshold_ && seen > 0 ? 0 : 1) : ViewAnimation::progress(curve_, 1 - seen);
    const double phase = hidden == 0 ? 0 : side * hidden;
    if (phase_ == phase) {
        return;
    }
    const bool first = !phase_;
    phase_ = phase;
    if (animation_ && !first) {
        animation_->perform([&] { content_(*target, phase); });
    } else {
        View::performWithoutAnimation([&] { content_(*target, phase); });
    }
}
} // namespace morphglass
