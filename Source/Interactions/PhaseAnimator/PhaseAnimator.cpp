//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Interactions/PhaseAnimator/PhaseAnimator.h"
#include "Morphglass/Views/View/View.h"
#include <algorithm>
#include <stdexcept>
#include <utility>

namespace morphglass {
PhaseAnimator::PhaseAnimator(size_t phases, Content content, AnimationProvider animation, bool repeating)
    : phases_(phases), content_(std::move(content)), animation_(std::move(animation)), repeating_(repeating),
      playing_(repeating) {}

std::shared_ptr<PhaseAnimator>
PhaseAnimator::create(size_t phases, Content content, AnimationProvider animation, bool repeating) {
    if (phases == 0 || !content) {
        throw std::invalid_argument("A phase animator needs phases and something to show them");
    }
    return std::shared_ptr<PhaseAnimator>(
        new PhaseAnimator(phases, std::move(content), std::move(animation), repeating)
    );
}

void PhaseAnimator::didMoveToView(const std::shared_ptr<View> &view) {
    if (view) {
        content_(*view, phase_);
        setNeedsAnimationUpdate();
    }
}

void PhaseAnimator::didMoveToWindow(
    const std::shared_ptr<Window> &, const std::shared_ptr<Window> &newWindow
) {
    if (newWindow) {
        next_.reset();
        setNeedsAnimationUpdate();
    }
}

void PhaseAnimator::trigger() {
    // Again from the first phase, from where the view is.
    phase_ = 0;
    next_.reset();
    playing_ = true;
    setNeedsAnimationUpdate();
}

bool PhaseAnimator::advanceAnimations(double timestamp) {
    const auto target = view();
    if (!playing_ || phases_ < 2 || !target || !target->window()) {
        return false;
    }
    if (next_ && timestamp < *next_) {
        return true;
    }
    if (next_ && phase_ == 0 && !repeating_) {
        playing_ = false;
        return false;
    }
    phase_ = (phase_ + 1) % phases_;
    const auto animation = animation_ ? animation_(phase_) : Animation();
    // A phase takes a frame at least.
    next_ = timestamp + std::max(animation.delay() + animation.duration(), 1.0 / 120);
    animation.perform([&] { content_(*target, phase_); });
    return true;
}
} // namespace morphglass
