//
//  Created by ktiays on 2026/9/22.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Morphglass/Controllers/Transition/AnimatedTransitioning.h"

namespace morphglass {
class PercentDrivenInteractiveTransition : public InteractiveTransitioning {
    public:
    void startInteractiveTransition(const std::shared_ptr<TransitionContext> &context) override;

    void update(double progress);

    void finish();

    void cancel();

    double percentComplete() const;

    void setCompletionSpeed(double speed);

    double completionSpeed() const {
        return speed_;
    }

    private:
    std::weak_ptr<TransitionContext> context_;
    double speed_ = 1;
};
} // namespace morphglass
