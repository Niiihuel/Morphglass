//
//  Created by ktiays on 2026/9/22.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Morphglass/Controllers/Presentation/PresentationController.h"
#include "Morphglass/Controllers/ViewController.h"
#include "Source/Controllers/Transition/Internal/TransitionView.h"
#include <utility>

namespace morphglass {
PresentationController::PresentationController(
    std::shared_ptr<ViewController> presented,
    std::shared_ptr<ViewController> presenting,
    PresentationStyle style
)
    : presented_(presented), presenting_(presenting), style_(style) {}

std::shared_ptr<View> PresentationController::containerView() const {
    return container_;
}

std::shared_ptr<View> PresentationController::presentedView() const {
    auto controller = presented_.lock();
    return controller ? controller->view() : nullptr;
}

lightmorph::Rect PresentationController::frameOfPresentedViewInContainerView() const {
    return container_ ? container_->bounds() : lightmorph::Rect{};
}

void PresentationController::changePreferredContentSize(const std::function<void()> &change) {
    change();
    if (container_) {
        container_->setNeedsLayout();
    }
}

void PresentationController::updateTintBeneath(bool presented, bool animated) {
    const auto view = beneath_.lock();
    if (!view || view->traitCollection().userInterfaceIdiom == UserInterfaceIdiom::Mac) {
        return;
    }
    const bool dims = presented && dimsTint();
    if (std::exchange(tintDimmed_, dims) == dims) {
        return;
    }
    const auto change = [&] {
        view->setTintAdjustmentMode(dims ? TintAdjustmentMode::Dimmed : TintAdjustmentMode::Automatic);
        view->layoutIfNeeded();
    };
    if (!animated) {
        change();
        return;
    }
    // Only the tint animates.
    view->layoutIfNeeded();
    View::animateSpring(0.345, 0.2, 0, 0, {}, change);
}

bool PresentationController::shouldRemovePresentersView() const {
    return style_ == PresentationStyle::FullScreen;
}
} // namespace morphglass
