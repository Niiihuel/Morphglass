//
//  Created by ktiays on 2026/9/22.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Morphglass/Animation/SpringState.h"
#include "Morphglass/Animation/ViewAnimation/ViewAnimation.h"
#include "Morphglass/Animation/Spring.h"
#include "Morphglass/Colors/Color.h"
#include <memory>
#include <optional>
#include <set>
#include <unordered_map>
#include <utility>
#include "Scene/Layer.h"
#include "Scene/LayerContent.h"
#include "Scene/Color.h"
#include <variant>
#include <vector>

namespace morphglass::detail {
using AnimatedProperty = AnimatableProperty;
// Background colors are recorded as colors and resolved with the view's traits on each update.
// Contents are the layer's images; between them the layer shows their interpolation.
using AnimatedValue = std::variant<
    lightmorph::Rect,
    lightmorph::Point,
    double,
    lightmorph::Color,
    lightmorph::Transform3D,
    Color,
    std::shared_ptr<lightmorph::LayerContent>,
    std::vector<double>>;

// The model value of a property animated additively: the value last set, in a block or not. Running
// additive animations add their offsets to it.
struct AdditiveModel {
    AnimatedProperty property;
    AnimatedValue value;
};

class ViewAnimationState : public std::enable_shared_from_this<ViewAnimationState> {
    public:
    // The part of an animation a keyframe takes.
    struct KeyframeWindow {
        double start = 0;
        double end = 1;

        bool operator==(const KeyframeWindow &) const = default;
    };

    static std::shared_ptr<ViewAnimationState> capture(
        double duration,
        double delay,
        AnimationOptions options,
        std::optional<Spring> spring,
        double velocity,
        const std::function<void()> &animations,
        ViewAnimation::Completion completion,
        std::optional<KeyframeWindow> window = {},
        KeyframeCalculationMode mode = KeyframeCalculationMode::Linear
    );

    // An animation without a clock of its own: each frame calls the driver, which presents it. It begins at
    // what the views show.
    static std::shared_ptr<ViewAnimationState> captureDriven(
        double duration,
        AnimationOptions options,
        const std::function<void()> &animations,
        std::function<void(double timestamp)> driver,
        ViewAnimation::Completion completion
    );

    // For driven animations: shows them at a progress, which may go past the ends.
    void present(double progress);

    // A paused animation does not ask for frames.
    void setPaused(bool paused);

    bool isPaused() const {
        return paused_;
    }

    // Leaves the views at the end, at the start or, without either, where they are.
    void end(std::optional<bool> atEnd);

    // The time of the scene of the views, if they are in one.
    std::optional<double> mediaTime() const;

    // Runs the changes of a keyframe of the animation that is being captured.
    static void keyframe(KeyframeWindow window, const std::function<void()> &animations);

    static std::shared_ptr<ViewAnimationState> captureInProcess(
        double dampingRatio,
        double response,
        const std::function<void()> &animations,
        ViewAnimation::Completion completion
    );

    static void record(View &view, AnimatedProperty property, AnimatedValue from, AnimatedValue to);

    // After a setter stores a value that record took as a change without animation, shows what the
    // property's running animation draws now: the new model plus the offsets of its running additive
    // animations, or the running animation's value on its way to the new model. Commits the presented
    // value directly so no frame displays the bare model while an animation is active.
    static void presentRunningAnimation(View &view, AnimatedProperty property);

    static void withoutAnimation(const std::function<void()> &changes);

    // While `view` lays its subviews out, from bounds that may be animating.
    class Layout {
        public:
        explicit Layout(View &view);

        Layout(const Layout &) = delete;
        Layout &operator=(const Layout &) = delete;

        ~Layout();

        private:
        View *previous_;
    };

    // Whether supported property setters currently record animations inside an active animation block.
    static bool isCapturing();

    // Whether what is set now is the frame of an animation, and not a new value.
    static bool isPresenting();

    static bool areAnimationsEnabled();

    static double currentAnimationDuration();

    // How far the animation that is being captured is at each time since now, for what is not drawn from a
    // property of a view: from 0 to 1, or past it on a spring, and 1 when it ends. Empty without one.
    static std::function<double(double time)> currentAnimationCurve();

    // The target value a running animation of the view's `property` ends at (the stored model value
    // while the presentation animates). Empty when no animation is running.
    static std::optional<AnimatedValue> targetValue(const View &view, AnimatedProperty property);

    static std::optional<lightmorph::Rect> targetBounds(const View &view);

    // Where the view is once its animations end. bounds() and center() are where it is drawn now: a view
    // that lays its subviews out from them while it animates moves them twice, with it and on their own.
    static lightmorph::Rect finalBounds(const View &view);

    static lightmorph::Point finalCenter(const View &view);

    void advance(double timestamp);

    void stop(bool finished);

    // A destroyed view ends its own part: the animation goes on while it has other views.
    void viewWasDestroyed();

    // So does one that is out of every window, where it gets no frames. Its properties take their final
    // values. What a driver moves goes on.
    void viewLeftWindow(View &view);

    bool isRunning() const;

    bool affects(const View &view, AnimatedProperty property) const;

    private:
    struct Keyframe {
        KeyframeWindow window;
        AnimatedValue to;
    };

    struct Track {
        std::weak_ptr<View> view_;
        const View *target_;
        AnimatedProperty property_;
        AnimatedValue from_;
        AnimatedValue to_;
        // In process: one spring state per component of the value, presented values composed back into
        // the property each frame.
        std::vector<SpringState> springs_;
        SpringTolerance tolerance_ = SpringTolerance::standard();
        SpringTolerance transformTolerance_ = SpringTolerance::standard();
        // Animated additively: the property shows its model value plus, for every running additive
        // animation of it, (from − to) × (1 − progress).
        bool additive_ = false;
        // A change without animation made in the same block after the property was set: the model
        // value the additive animation's offset is added to.
        std::optional<AnimatedValue> model_;
        // In the order they begin. Without any the value goes from one end to the other.
        std::vector<Keyframe> keyframes_;
    };

    // The tracks in the order they were recorded. A property of a view has one at most, which is looked up
    // for every value set while something animates.
    class Tracks {
        public:
        // None for a view that is gone, whose address another view may have now.
        Track *find(const View &view, AnimatedProperty property) const;

        bool has(const View &view) const;

        void add(Track track);

        void erase(const Track *track);

        void clear();

        bool empty() const {
            return tracks_.empty();
        }

        auto begin() const {
            return tracks_.begin();
        }

        auto end() const {
            return tracks_.end();
        }

        private:
        using Key = std::pair<const View *, AnimatedProperty>;

        struct Hash {
            size_t operator()(const Key &key) const {
                return std::hash<const View *>()(key.first) * 31 + static_cast<size_t>(key.second);
            }
        };

        std::vector<std::shared_ptr<Track>> tracks_;
        std::unordered_map<Key, Track *, Hash> index_;
    };

    void capture(const std::function<void()> &animations);

    void attach(View &view);

    static const AnimatedValue *additiveModel(const View &view, AnimatedProperty property);

    static void setAdditiveModel(View &view, AnimatedProperty property, AnimatedValue value);

    static void clearAdditiveModel(View &view, AnimatedProperty property);

    // The additive animation of the property, if this one runs and has it.
    const Track *additiveTrack(const View &view, AnimatedProperty property) const;

    AnimatedValue value(const Track &track, double progress) const;

    AnimatedValue cubicValue(const Track &track, double progress) const;

    static bool shouldAnimateAdditively(const View &view, AnimatedProperty property, const AnimatedValue &to);

    // Applies the model value of an additively animated property (the newest additive animation's
    // target) plus every running additive animation's remaining offset, this one's included while it
    // runs.
    void applyAdditive(const Track &track) const;

    // After an additive animation ends: the other running additive animations of the property show
    // their sum, or, when none is left, the property shows its model value if the animation finished
    // and `value` (what it shows) if it was cancelled.
    void settleAdditive(const Track &track, const AnimatedValue &value, bool finished) const;

    void advanceInProcess(double timestamp);

    void startInProcessTrack(Track &track, std::vector<SpringState> running);

    static AnimatedValue resolved(const Track &track, const AnimatedValue &value);

    // Frames change what a view displays; `updatesModel` also restores the property a setter
    // stores separately, such as the background color.
    static void apply(const Track &track, const AnimatedValue &value, bool updatesModel = false);

    // The animation of `view` that also resizes the view being laid out.
    static std::shared_ptr<ViewAnimationState>
    animationAlongLayout(const View &view, AnimatedProperty property);

    void complete(bool finished);

    // The views whose layout gave way to this animation. They are laid out again when it ends.
    std::set<std::weak_ptr<View>, std::owner_less<>> heldLayouts_;
    Tracks tracks_;
    double duration_ = 0;
    double delay_ = 0;
    double velocity_ = 0;
    AnimationOptions options_;
    std::optional<Spring> spring_;
    std::optional<double> start_;
    std::optional<double> lastTimestamp_;
    ViewAnimation::Completion completion_;
    bool running_ = true;
    bool inProcess_ = false;
    bool paused_ = false;
    std::function<void(double)> driver_;
    // The keyframe that is being captured; empty in an animation without keyframes.
    std::optional<KeyframeWindow> window_;
    KeyframeCalculationMode mode_ = KeyframeCalculationMode::Linear;
    // The progress the last frame applied (0 before the start).
    double progress_ = 0;
    double dampingRatio_ = 1;
    double response_ = 0;
};
} // namespace morphglass::detail
