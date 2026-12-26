//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Animation/Animation.h"
#include <optional>
#include <vector>

namespace morphglass {
// The values a number takes in time, one keyframe after another. Speeds are in units per second, and where
// none is given the number keeps the one it has.
class KeyframeTrack {
    public:
    explicit KeyframeTrack(double initialValue = 0, double initialVelocity = 0)
        : initial_(initialValue), initialVelocity_(initialVelocity) {}

    KeyframeTrack &linear(double value, double duration, AnimationCurve curve = AnimationCurve::Linear);

    // On a smooth curve with the keyframes around it.
    KeyframeTrack &cubic(
        double value,
        double duration,
        std::optional<double> startVelocity = {},
        std::optional<double> endVelocity = {}
    );

    // Without a duration, until the spring settles.
    KeyframeTrack &spring(
        double value,
        std::optional<double> duration = {},
        Spring spring = Spring(),
        std::optional<double> startVelocity = {}
    );

    // At once.
    KeyframeTrack &move(double value);

    double duration() const;

    // The first value before it begins and the last one after it ends.
    double value(double time) const;

    double velocity(double time) const;

    // The same keyframes from another value.
    KeyframeTrack startingFrom(double value, double velocity) const;

    private:
    enum class Kind { Linear, Cubic, Spring, Move };

    struct Keyframe {
        Kind kind;
        double value = 0;
        double duration = 0;
        AnimationCurve curve = AnimationCurve::Linear;
        Spring spring;
        std::optional<double> startVelocity;
        std::optional<double> endVelocity;
    };

    struct Sample {
        double value = 0;
        double velocity = 0;
    };

    KeyframeTrack &add(Keyframe keyframe);

    Sample sample(double time) const;

    // The velocity where a keyframe ends, from those around it.
    double endVelocity(size_t index, double from) const;

    double initial_;
    double initialVelocity_;
    std::vector<Keyframe> keyframes_;
};
} // namespace morphglass
