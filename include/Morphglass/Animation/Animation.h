//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Animation/Spring.h"
#include "Morphglass/Animation/ViewAnimation/ViewAnimation.h"
#include <functional>
#include <optional>

namespace morphglass {
// How a change plays: the curve or the spring it follows, how long it takes and when it begins.
class Animation {
    public:
    // The default of SwiftUI: a spring that does not bounce, a little slower than the smooth one.
    Animation() : Animation(Spring::fromResponse(0.55, 1)) {}

    // The velocity is that at the start, in the whole change per second.
    Animation(Spring spring, double velocity = 0);

    Animation(AnimationCurve curve, double duration);

    Animation(CubicTimingCurve curve, double duration);

    static Animation linear(double duration = 0.35) {
        return {AnimationCurve::Linear, duration};
    }

    static Animation easeIn(double duration = 0.35) {
        return {AnimationCurve::EaseIn, duration};
    }

    static Animation easeOut(double duration = 0.35) {
        return {AnimationCurve::EaseOut, duration};
    }

    static Animation easeInOut(double duration = 0.35) {
        return {AnimationCurve::EaseInOut, duration};
    }

    static Animation smooth(double duration = 0.5, double extraBounce = 0) {
        return Spring::smooth(duration, extraBounce);
    }

    static Animation snappy(double duration = 0.5, double extraBounce = 0) {
        return Spring::snappy(duration, extraBounce);
    }

    static Animation bouncy(double duration = 0.5, double extraBounce = 0) {
        return Spring::bouncy(duration, extraBounce);
    }

    Animation delay(double delay) const;

    // Twice the speed is half the time. Throws std::invalid_argument unless it is positive.
    Animation speed(double speed) const;

    // Zero repeats for ever. An animation that autoreverses goes there and back each time.
    Animation repeated(unsigned count, bool autoreverses = true) const;

    // What the change seems to take: a spring still settles after its own.
    double duration() const;

    // Until nothing moves.
    double settlingDuration() const;

    double delay() const {
        return delay_;
    }

    const std::optional<Spring> &spring() const {
        return spring_;
    }

    double velocity() const {
        return velocity_;
    }

    const AnimationOptions &options() const {
        return options_;
    }

    // How far the change is some seconds after it began, without its delay or its repetitions.
    double progress(double time) const;

    // Animates what the block changes in the views.
    ViewAnimation
    perform(const std::function<void()> &changes, ViewAnimation::Completion completion = {}) const;

    private:
    std::optional<Spring> spring_;
    double velocity_ = 0;
    double duration_ = 0;
    double delay_ = 0;
    AnimationOptions options_;
};
} // namespace morphglass
