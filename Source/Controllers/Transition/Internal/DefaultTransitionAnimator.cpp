//
//  Created by ktiays on 2026/9/22.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Source/Controllers/Transition/Internal/DefaultTransitionAnimator.h"
#include "Morphglass/Animation/Animation.h"

namespace morphglass {
double DefaultTransitionAnimator::transitionDuration(const TransitionContext &) const {
    return crossFades_ ? 0.5 : 0.35;
}

void DefaultTransitionAnimator::animateTransition(const std::shared_ptr<TransitionContext> &context) {
    auto from = context->viewForKey(TransitionKey::From);
    auto to = context->viewForKey(TransitionKey::To);
    const auto weakContext = std::weak_ptr(context);
    const auto operation = crossFades_ ? TransitionOperation::Replace : context->operation();
    const auto fade = crossFades_ ? Animation::easeInOut(1) : Animation::linear(1);
    const double fromAlpha = from->alpha();
    const double toAlpha = to->alpha();
    context->animate(transitionDuration(*context), [=](double progress) {
        auto current = weakContext.lock();
        if (!current) {
            return;
        }
        const auto extent = current->containerView()->bounds().size;
        from->setFrame(
            current->finalFrameForViewController(current->viewControllerForKey(TransitionKey::From))
        );
        to->setFrame(current->finalFrameForViewController(current->viewControllerForKey(TransitionKey::To)));
        const auto fromCenter = from->center();
        const auto toCenter = to->center();
        switch (operation) {
            case TransitionOperation::Present:
                to->setCenter({toCenter.x, toCenter.y + extent.height * (1 - progress)});
                break;
            case TransitionOperation::Dismiss:
                from->setCenter({fromCenter.x, fromCenter.y + extent.height * progress});
                break;
            case TransitionOperation::Push:
                from->setCenter({fromCenter.x - extent.width * 0.3 * progress, fromCenter.y});
                to->setCenter({toCenter.x + extent.width * (1 - progress), toCenter.y});
                break;
            case TransitionOperation::Pop:
                from->setCenter({fromCenter.x + extent.width * progress, fromCenter.y});
                to->setCenter({toCenter.x - extent.width * 0.3 * (1 - progress), toCenter.y});
                break;
            case TransitionOperation::Replace:
                from->setAlpha(fromAlpha * (1 - fade.progress(progress)));
                to->setAlpha(toAlpha * fade.progress(progress));
                break;
        }
    });
}
} // namespace morphglass
