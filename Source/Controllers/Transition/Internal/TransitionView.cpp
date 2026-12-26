//
//  Created by ktiays on 2026/9/22.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Source/Controllers/Transition/Internal/TransitionView.h"

namespace morphglass {
bool TransitionView::advanceAnimations(double timestamp) {
    auto current = context_.lock();

    return current && current->advance(timestamp);
}

std::shared_ptr<View> TransitionView::hitTest(lightmorph::Point point) {
    const auto hit = View::hitTest(point);
    const auto presentation = presentation_.lock();
    return hit && presentation && presentation->isPassthrough() &&
                   !hit->isDescendantOfView(presentation->presentedView())
               ? nullptr
               : hit;
}

void TransitionView::layoutSubviews() {
    auto controller = presentation_.lock();

    if (controller) {
        controller->containerViewWillLayoutSubviews();
    }
    auto current = context_.lock();

    if (current && !current->isCompleted() && current->containerBounds_ != bounds()) {
        current->containerBounds_ = bounds();
        current->fromFinal_ = bounds();
        current->toFinal_ = bounds();
        if (childFrame_) {
            current->fromFinal_ = childFrame_(current->viewControllerForKey(TransitionKey::From));
            current->toFinal_ = childFrame_(current->viewControllerForKey(TransitionKey::To));
        }
        if (controller) {
            if (current->operation() == TransitionOperation::Present) {
                current->toFinal_ = controller->frameOfPresentedViewInContainerView();
            } else {
                current->fromFinal_ = controller->frameOfPresentedViewInContainerView();
            }
        }
        current->applyProgress(current->percentComplete());
    } else if ((!current || current->isCompleted()) && controller) {
        if (auto content = controller->presentedView()) {
            // A sheet that floats at its detent has a transform.
            const auto frame = controller->frameOfPresentedViewInContainerView();
            const auto origin = content->bounds().origin;
            content->setBounds({origin.x, origin.y, frame.size.width, frame.size.height});
            content->setCenter(
                {frame.origin.x + frame.size.width / 2, frame.origin.y + frame.size.height / 2}
            );
        }
    }
    if (controller) {
        controller->containerViewDidLayoutSubviews();
    }
}
} // namespace morphglass
