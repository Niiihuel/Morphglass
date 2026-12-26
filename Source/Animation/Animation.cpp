//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Animation/Animation.h"
#include "Morphglass/Views/View/View.h"
#include <cmath>
#include <stdexcept>
#include <utility>

namespace morphglass {
namespace {
double validated(double time) {
    if (!std::isfinite(time) || time < 0) {
        throw std::invalid_argument("Animation time must be finite and nonnegative");
    }
    return time;
}

AnimationOptions withRepetition(const AnimationOptions &options, unsigned count, bool autoreverses) {
    AnimationOptions result(options.curve(), count, autoreverses, true, true);
    result.inheritCurve(options);
    return result;
}
} // namespace

Animation::Animation(Spring spring, double velocity)
    : spring_(spring), velocity_(velocity), duration_(spring.duration()),
      options_(AnimationCurve::EaseInOut, 1, false, true, true) {
    if (!std::isfinite(velocity)) {
        throw std::invalid_argument("Spring velocity must be finite");
    }
}

Animation::Animation(AnimationCurve curve, double duration)
    : duration_(validated(duration)), options_(curve, 1, false, true, true) {}

Animation::Animation(CubicTimingCurve curve, double duration)
    : duration_(validated(duration)),
      options_(AnimationOptions(AnimationCurve::Linear, 1, false, true, true).withTimingCurve(curve)) {}

Animation Animation::delay(double delay) const {
    auto result = *this;
    result.delay_ = validated(delay_ + delay);
    return result;
}

Animation Animation::speed(double speed) const {
    if (!std::isfinite(speed) || speed <= 0) {
        throw std::invalid_argument("The speed of an animation must be positive");
    }
    auto result = *this;
    result.duration_ /= speed;
    result.delay_ /= speed;
    result.velocity_ *= speed;
    if (spring_) {
        result.spring_ = Spring(result.duration_, spring_->bounce());
    }
    return result;
}

Animation Animation::repeated(unsigned count, bool autoreverses) const {
    auto result = *this;
    result.options_ = withRepetition(options_, count, autoreverses);
    return result;
}

double Animation::duration() const {
    return duration_;
}

double Animation::settlingDuration() const {
    if (!spring_) {
        return duration_;
    }
    const double settling = spring_->settlingDuration(1.0, velocity_, 0.001);
    return std::isfinite(settling) && settling > 0 ? settling : duration_;
}

double Animation::progress(double time) const {
    if (spring_) {
        return spring_->value(1.0, velocity_, std::max(time, 0.0));
    }
    return duration_ > 0 ? options_.progress(time / duration_) : 1;
}

ViewAnimation
Animation::perform(const std::function<void()> &changes, ViewAnimation::Completion completion) const {
    return spring_
               ? View::animateSpring(
                     duration_, spring_->bounce(), velocity_, delay_, options_, changes, std::move(completion)
                 )
               : View::animate(duration_, delay_, options_, changes, std::move(completion));
}
} // namespace morphglass
