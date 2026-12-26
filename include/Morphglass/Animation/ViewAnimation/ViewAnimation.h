//
//  Created by ktiays on 2026/9/22.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include <functional>
#include <memory>
#include <optional>

namespace morphglass {
class View;

namespace detail {
struct AdditiveModel;
class ViewAnimationState;
}

// The timing curve of a view animation. Default uses a cubic Bézier curve with control points
// (0.25, 0.1) and (0.25, 1.0).
enum class AnimationCurve { EaseInOut, EaseIn, EaseOut, Linear, Default };

// A curve of its own, from (0, 0) to (1, 1) with these control points.
struct CubicTimingCurve {
    double x1 = 0;
    double y1 = 0;
    double x2 = 1;
    double y2 = 1;

    bool operator==(const CubicTimingCurve &) const = default;
};

// How the values between two keyframes are found: on a line, not at all (each value is shown when its
// keyframe begins), or on a smooth curve that goes through them all.
enum class KeyframeCalculationMode { Linear, Discrete, Cubic };

enum class AnimatableProperty { Bounds, Center, Alpha, BackgroundColor, Transform, Contents, Data };

class AnimationOptions {
    public:
    // A nested animation scope inherits its enclosing scope's duration unless
    // overridesInheritedDuration is true, and its curve (or spring) unless
    // overridesInheritedCurve is true.
    AnimationOptions(
        AnimationCurve curve = AnimationCurve::EaseInOut,
        unsigned repeatCount = 1,
        bool autoreverses = false,
        bool overridesInheritedDuration = false,
        bool overridesInheritedCurve = false,
        bool beginsFromCurrentState = false
    )
        : curve_(curve), repeatCount_(repeatCount), autoreverses_(autoreverses),
          overridesInheritedDuration_(overridesInheritedDuration),
          overridesInheritedCurve_(overridesInheritedCurve), beginsFromCurrentState_(beginsFromCurrentState) {
    }

    AnimationCurve curve() const {
        return curve_;
    }

    // Takes the place of the curve. Throws std::invalid_argument unless both x are in [0, 1].
    AnimationOptions withTimingCurve(CubicTimingCurve curve) const;

    // The progress of the curve at a fraction of the duration.
    double progress(double fraction) const;

    // The curve of other options.
    void inheritCurve(const AnimationOptions &other) {
        curve_ = other.curve_;
        timingCurve_ = other.timingCurve_;
    }

    bool overridesInheritedDuration() const {
        return overridesInheritedDuration_;
    }

    bool overridesInheritedCurve() const {
        return overridesInheritedCurve_;
    }

    // Number of complete cycles; zero repeats indefinitely.
    unsigned repeatCount() const {
        return repeatCount_;
    }

    bool autoreverses() const {
        return autoreverses_;
    }

    // When true, a non-additive property animation starts from the current presented value instead
    // of the model value.
    bool beginsFromCurrentState() const {
        return beginsFromCurrentState_;
    }

    private:
    AnimationCurve curve_;
    std::optional<CubicTimingCurve> timingCurve_;
    unsigned repeatCount_;
    bool autoreverses_;
    bool overridesInheritedDuration_;
    bool overridesInheritedCurve_;
    bool beginsFromCurrentState_;
};

// An explicit animation handle. Dropping the handle does not cancel playback.
// Like View, every operation belongs to the owning UI thread.
class ViewAnimation {
    public:
    using Completion = std::function<void(bool finished)>;

    ViewAnimation() = default;

    bool isRunning() const;

    // Freeze at the current value, reporting finished=false exactly once.
    void cancel() const;

    // Apply the terminal value (the start for autoreversing cycles).
    void finish() const;

    static double progress(AnimationCurve curve, double fraction);

    private:
    friend class View;
    friend ViewAnimation detail_animateInProcess(std::shared_ptr<detail::ViewAnimationState> state);
    explicit ViewAnimation(std::shared_ptr<detail::ViewAnimationState> state);
    std::weak_ptr<detail::ViewAnimationState> state_;
};
} // namespace morphglass
