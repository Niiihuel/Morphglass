//
//  Created by ktiays on 2026/9/22.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once
#include "Morphglass/Controllers/Transition/AnimatedTransitioning.h"

namespace morphglass {
class DefaultTransitionAnimator final : public AnimatedTransitioning {
    public:
    // One page gives way to the other in its place, whatever the operation, for a person who prefers that.
    explicit DefaultTransitionAnimator(bool crossFades = false) : crossFades_(crossFades) {}

    double transitionDuration(const TransitionContext &context) const override;
    void animateTransition(const std::shared_ptr<TransitionContext> &context) override;

    private:
    bool crossFades_;
};
} // namespace morphglass
