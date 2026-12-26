//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Views/ViewThatFits/ViewThatFits.h"
#include "Source/Animation/ViewAnimation/Internal/ViewAnimationState.h"
#include <stdexcept>

namespace morphglass {
namespace {
constexpr double unlimited = 1e9;
} // namespace

std::shared_ptr<ViewThatFits> ViewThatFits::create(std::vector<std::shared_ptr<View>> views, Axes axes) {
    if (views.empty()) {
        throw std::invalid_argument("There is at least one view to show");
    }
    auto result = std::make_shared<ViewThatFits>();
    result->views_ = std::move(views);
    result->axes_ = axes;
    for (const auto &view : result->views_) {
        view->setHidden(true);
        result->addSubview(view);
    }
    return result;
}

std::shared_ptr<View> ViewThatFits::viewForSize(lightmorph::Size size) const {
    const auto axes = static_cast<unsigned>(axes_);
    const bool horizontal = axes & static_cast<unsigned>(Axes::Horizontal);
    const bool vertical = axes & static_cast<unsigned>(Axes::Vertical);
    for (const auto &view : views_) {
        const auto ideal =
            view->sizeThatFits({horizontal || size.width <= 0 ? unlimited : size.width, unlimited});
        // A view that takes all the room it is offered fits in any.
        const bool wide = horizontal && size.width > 0 && ideal.width > size.width && ideal.width < unlimited;
        const bool tall =
            vertical && size.height > 0 && ideal.height > size.height && ideal.height < unlimited;
        if (!wide && !tall) {
            return view;
        }
    }
    return views_.back();
}

lightmorph::Size ViewThatFits::sizeThatFits(lightmorph::Size size) const {
    return viewForSize(size)->sizeThatFits(size);
}

void ViewThatFits::layoutSubviews() {
    View::layoutSubviews();
    // The view lays itself out during its own animations, so it goes by where they end.
    const auto bounds = detail::ViewAnimationState::finalBounds(*this);
    visible_ = viewForSize(bounds.size);
    for (const auto &view : views_) {
        view->setHidden(view != visible_);
    }
    visible_->setFrame({0, 0, bounds.size.width, bounds.size.height});
}

void ViewThatFits::subviewIntrinsicContentSizeDidChange(View &) {
    invalidateIntrinsicContentSize();
    setNeedsLayout();
}
} // namespace morphglass
