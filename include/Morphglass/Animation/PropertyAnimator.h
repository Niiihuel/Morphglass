//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Animation/Animation.h"
#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace morphglass {
namespace detail {
class ViewAnimationState;
}

enum class AnimatingState {
    // Nothing has played yet, or everything has ended.
    Inactive,
    // Running or paused.
    Active,
    // Out of the views but not finished: only finishAnimation may follow.
    Stopped
};

// Where an animation is left.
enum class AnimatingPosition { End, Start, Current };

// An animation that can be paused, moved by hand, turned back and changed while it plays. Animations that
// begin inside its blocks go on their own clocks.
class PropertyAnimator final : public std::enable_shared_from_this<PropertyAnimator> {
    public:
    using Completion = std::function<void(AnimatingPosition)>;

    static std::shared_ptr<PropertyAnimator>
    create(Animation animation, std::function<void()> animations = {});

    // Already running.
    static std::shared_ptr<PropertyAnimator>
    run(Animation animation, std::function<void()> animations, Completion completion = {});

    // Leaves the views where they are.
    ~PropertyAnimator();

    AnimatingState state() const {
        return state_;
    }

    bool isRunning() const {
        return state_ == AnimatingState::Active && !paused_;
    }

    const Animation &animation() const {
        return animation_;
    }

    // Changes added to an active animator take the time that is left. The delay is a fraction of it.
    void addAnimations(std::function<void()> animations, double delayFactor = 0);

    void addCompletion(Completion completion);

    void startAnimation(double afterDelay = 0);

    // Ready to be moved, also before it starts.
    void pauseAnimation();

    // Goes on from where it is to the end it was going to. The factor is of the whole duration; zero is what
    // was left of it.
    void continueAnimation(std::optional<Animation> animation = {}, double durationFactor = 0);

    // Leaves the views where they are. Without finishing the animator forgets its animations and does not
    // call its completions; otherwise it expects finishAnimation.
    void stopAnimation(bool withoutFinishing);

    void finishAnimation(AnimatingPosition position);

    double fractionComplete() const {
        return progress_;
    }

    // Moves the animation; it is paused if it was running.
    void setFractionComplete(double fraction);

    bool isReversed() const {
        return reversed_;
    }

    void setReversed(bool reversed);

    // Whether it stays active when it gets to an end, to be played back.
    bool pausesOnCompletion() const {
        return pausesOnCompletion_;
    }

    void setPausesOnCompletion(bool pauses) {
        pausesOnCompletion_ = pauses;
    }

    private:
    // What plays now: from one progress to another in some time.
    struct Leg {
        double from = 0;
        double to = 1;
        Animation animation;
        double elapsed = 0;
        bool backwards = false;
    };

    struct Group {
        std::shared_ptr<detail::ViewAnimationState> state;
        // The progress it begins at.
        double start = 0;
    };

    struct Pending {
        std::function<void()> animations;
        double delayFactor = 0;
    };

    explicit PropertyAnimator(Animation animation);

    void activate();

    void capture(const Pending &pending);

    void setPaused(bool paused);

    void advance(double timestamp);

    void present(double progress);

    // Makes the leg go to the end that is asked for.
    void aim();

    void arrive();

    void groupDidEnd();

    void finish(AnimatingPosition position);

    Animation animation_;
    std::vector<Pending> pending_;
    std::vector<Completion> completions_;
    std::vector<Group> groups_;
    Leg leg_;
    AnimatingState state_ = AnimatingState::Inactive;
    double progress_ = 0;
    double delay_ = 0;
    std::optional<double> lastTimestamp_;
    bool paused_ = true;
    bool reversed_ = false;
    bool pausesOnCompletion_ = false;
    // Alive while it runs, as nobody else may hold it.
    std::shared_ptr<PropertyAnimator> self_;
};
} // namespace morphglass
