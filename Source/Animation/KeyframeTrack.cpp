//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Animation/KeyframeTrack.h"
#include <cmath>
#include <stdexcept>
#include <utility>

namespace morphglass {
KeyframeTrack &KeyframeTrack::add(Keyframe keyframe) {
    if (!std::isfinite(keyframe.value) || !std::isfinite(keyframe.duration) || keyframe.duration < 0) {
        throw std::invalid_argument("A keyframe needs a finite value and a nonnegative duration");
    }
    keyframes_.push_back(std::move(keyframe));
    return *this;
}

KeyframeTrack &KeyframeTrack::linear(double value, double duration, AnimationCurve curve) {
    return add({Kind::Linear, value, duration, curve, Spring(), {}, {}});
}

KeyframeTrack &KeyframeTrack::cubic(
    double value, double duration, std::optional<double> startVelocity, std::optional<double> endVelocity
) {
    return add({Kind::Cubic, value, duration, AnimationCurve::Linear, Spring(), startVelocity, endVelocity});
}

KeyframeTrack &KeyframeTrack::spring(
    double value, std::optional<double> duration, Spring spring, std::optional<double> startVelocity
) {
    return add(
        {Kind::Spring,
         value,
         duration.value_or(spring.settlingDuration()),
         AnimationCurve::Linear,
         spring,
         startVelocity,
         {}}
    );
}

KeyframeTrack &KeyframeTrack::move(double value) {
    return add({Kind::Move, value, 0, AnimationCurve::Linear, Spring(), {}, {}});
}

double KeyframeTrack::duration() const {
    double result = 0;
    for (const auto &keyframe : keyframes_) {
        result += keyframe.duration;
    }
    return result;
}

KeyframeTrack KeyframeTrack::startingFrom(double value, double velocity) const {
    auto result = *this;
    result.initial_ = value;
    result.initialVelocity_ = velocity;
    return result;
}

double KeyframeTrack::endVelocity(size_t index, double from) const {
    const auto &keyframe = keyframes_[index];
    if (keyframe.endVelocity) {
        return *keyframe.endVelocity;
    }
    // Only a cubic keyframe goes on with the curve.
    if (index + 1 == keyframes_.size() || keyframes_[index + 1].kind != Kind::Cubic) {
        return 0;
    }
    const auto &next = keyframes_[index + 1];
    const double time = keyframe.duration + next.duration;
    return next.startVelocity.value_or(time > 0 ? (next.value - from) / time : 0);
}

KeyframeTrack::Sample KeyframeTrack::sample(double time) const {
    Sample at{initial_, initialVelocity_};
    if (time < 0) {
        return {initial_, 0};
    }
    for (size_t index = 0; index < keyframes_.size(); ++index) {
        const auto &keyframe = keyframes_[index];
        const double duration = keyframe.duration;
        const bool ends = time >= duration;
        const double local = ends ? duration : time;
        const double change = keyframe.value - at.value;
        const double start = keyframe.startVelocity.value_or(at.velocity);
        Sample next{keyframe.value, 0};
        if (duration > 0) {
            const double fraction = local / duration;
            switch (keyframe.kind) {
                case Kind::Linear: {
                    next.value = at.value + change * ViewAnimation::progress(keyframe.curve, fraction);
                    constexpr double step = 1e-4;
                    const double before = std::max(fraction - step, 0.0);
                    const double after = std::min(fraction + step, 1.0);
                    next.velocity = change *
                                    (ViewAnimation::progress(keyframe.curve, after) -
                                     ViewAnimation::progress(keyframe.curve, before)) /
                                    ((after - before) * duration);
                    break;
                }
                case Kind::Cubic: {
                    const double m = start * duration;
                    const double n = endVelocity(index, at.value) * duration;
                    const double b = 3 * change - 2 * m - n;
                    const double c = m + n - 2 * change;
                    next.value = at.value + fraction * (m + fraction * (b + fraction * c));
                    next.velocity = (m + fraction * (2 * b + fraction * 3 * c)) / duration;
                    break;
                }
                case Kind::Spring:
                    next.value = at.value + keyframe.spring.value(change, start, local);
                    next.velocity = keyframe.spring.velocity(change, start, local);
                    break;
                case Kind::Move:
                    break;
            }
        }
        if (!ends) {
            return next;
        }
        time -= duration;
        // A spring that is cut short goes on from where it is.
        at = {keyframe.kind == Kind::Spring ? next.value : keyframe.value, next.velocity};
    }
    return {keyframes_.empty() ? initial_ : keyframes_.back().value, 0};
}

double KeyframeTrack::value(double time) const {
    return sample(time).value;
}

double KeyframeTrack::velocity(double time) const {
    return sample(time).velocity;
}
} // namespace morphglass
