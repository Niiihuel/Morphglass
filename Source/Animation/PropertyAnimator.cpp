//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Animation/PropertyAnimator.h"
#include "Source/Animation/ViewAnimation/Internal/ViewAnimationState.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace morphglass {
using State = detail::ViewAnimationState;

PropertyAnimator::PropertyAnimator(Animation animation) : animation_(std::move(animation)) {}

std::shared_ptr<PropertyAnimator>
PropertyAnimator::create(Animation animation, std::function<void()> animations) {
    auto result = std::shared_ptr<PropertyAnimator>(new PropertyAnimator(std::move(animation)));
    if (animations) {
        result->addAnimations(std::move(animations));
    }
    return result;
}

std::shared_ptr<PropertyAnimator>
PropertyAnimator::run(Animation animation, std::function<void()> animations, Completion completion) {
    auto result = create(std::move(animation), std::move(animations));
    if (completion) {
        result->addCompletion(std::move(completion));
    }
    result->startAnimation(result->animation_.delay());
    return result;
}

PropertyAnimator::~PropertyAnimator() {
    for (const auto &group : std::exchange(groups_, {})) {
        group.state->end({});
    }
}

void PropertyAnimator::addAnimations(std::function<void()> animations, double delayFactor) {
    if (!animations || !(delayFactor >= 0 && delayFactor < 1)) {
        throw std::invalid_argument("Animations need a block and a delay in [0, 1)");
    }
    if (state_ == AnimatingState::Stopped) {
        throw std::logic_error("A stopped animator takes no animations");
    }
    if (state_ == AnimatingState::Active) {
        capture({std::move(animations), delayFactor});
    } else {
        pending_.push_back({std::move(animations), delayFactor});
    }
}

void PropertyAnimator::addCompletion(Completion completion) {
    completions_.push_back(std::move(completion));
}

void PropertyAnimator::capture(const Pending &pending) {
    // What is added at the end has no time left.
    const double begin = std::clamp(progress_, 0.0, 0.999);
    auto options = animation_.options();
    // Never replaces what the views show by the values they had.
    options = AnimationOptions(options.curve(), 1, false, true, true, true);
    options.inheritCurve(animation_.options());
    const auto state = State::captureDriven(
        animation_.settlingDuration(),
        options,
        pending.animations,
        [weak = weak_from_this()](double timestamp) {
            if (const auto self = weak.lock()) {
                self->advance(timestamp);
            }
        },
        [weak = weak_from_this()](bool) {
            if (const auto self = weak.lock()) {
                self->groupDidEnd();
            }
        }
    );
    state->setPaused(paused_);
    groups_.push_back({state, begin + (1 - begin) * pending.delayFactor});
}

void PropertyAnimator::activate() {
    if (state_ == AnimatingState::Stopped) {
        throw std::logic_error("A stopped animator has to finish before it plays again");
    }
    if (state_ == AnimatingState::Active) {
        return;
    }
    state_ = AnimatingState::Active;
    progress_ = reversed_ ? 1 : 0;
    leg_ = {0, 1, animation_, reversed_ ? animation_.settlingDuration() : 0, reversed_};
    const double shown = std::exchange(progress_, 0);
    for (const auto &pending : std::exchange(pending_, {})) {
        capture(pending);
    }
    present(shown);
}

void PropertyAnimator::setPaused(bool paused) {
    paused_ = paused;
    lastTimestamp_.reset();
    self_ = paused ? nullptr : shared_from_this();
    for (const auto &group : groups_) {
        group.state->setPaused(paused);
        if (!lastTimestamp_) {
            lastTimestamp_ = group.state->mediaTime();
        }
    }
}

void PropertyAnimator::startAnimation(double afterDelay) {
    if (!std::isfinite(afterDelay) || afterDelay < 0) {
        throw std::invalid_argument("Animation time must be finite and nonnegative");
    }
    const auto lifetime = shared_from_this();
    activate();
    if (!paused_) {
        return;
    }
    delay_ = afterDelay;
    aim();
    setPaused(false);
    if (groups_.empty()) {
        finish(reversed_ ? AnimatingPosition::Start : AnimatingPosition::End);
    }
}

void PropertyAnimator::pauseAnimation() {
    const auto lifetime = shared_from_this();
    activate();
    setPaused(true);
}

void PropertyAnimator::continueAnimation(std::optional<Animation> animation, double durationFactor) {
    if (!std::isfinite(durationFactor) || durationFactor < 0) {
        throw std::invalid_argument("The duration factor must be finite and nonnegative");
    }
    if (state_ != AnimatingState::Active) {
        throw std::logic_error("Only an active animator goes on");
    }
    if (animation || durationFactor > 0) {
        const double target = reversed_ ? 0 : 1;
        auto next = animation.value_or(animation_);
        const double factor = durationFactor > 0 ? durationFactor : std::abs(target - progress_);
        // A spring takes what it takes from wherever it is, unless it is told how long.
        if (factor > 0 && (!next.spring() || durationFactor > 0) && next.duration() > 0) {
            next = next.speed(next.duration() / std::max(animation_.duration() * factor, 0.001));
        }
        leg_ = {progress_, target, next};
        delay_ = 0;
        setPaused(false);
        return;
    }
    startAnimation();
}

void PropertyAnimator::setFractionComplete(double fraction) {
    if (!std::isfinite(fraction)) {
        throw std::invalid_argument("Animation fraction must be finite");
    }
    const auto lifetime = shared_from_this();
    pauseAnimation();
    fraction = std::clamp(fraction, 0.0, 1.0);
    // Where the curve has this progress: it goes on from there as if it had played until it.
    leg_ = {0, 1, animation_};
    if (animation_.spring()) {
        leg_.from = fraction;
        leg_.to = reversed_ ? 0 : 1;
    } else {
        double low = 0;
        double high = animation_.duration();
        for (int step = 0; step < 48; ++step) {
            const double middle = (low + high) / 2;
            (animation_.progress(middle) < fraction ? low : high) = middle;
        }
        leg_.elapsed = high;
        leg_.backwards = reversed_;
    }
    present(fraction);
}

void PropertyAnimator::setReversed(bool reversed) {
    if (reversed == reversed_) {
        return;
    }
    reversed_ = reversed;
    if (state_ == AnimatingState::Active) {
        aim();
    }
}

void PropertyAnimator::aim() {
    const double target = reversed_ ? 0 : 1;
    if (leg_.to == target) {
        leg_.backwards = false;
    } else if (leg_.from == target) {
        leg_.backwards = true;
    } else {
        leg_ = {progress_, target, animation_};
    }
}

void PropertyAnimator::advance(double timestamp) {
    // Every view of the animation asks for the same frame.
    if (paused_ || state_ != AnimatingState::Active || (lastTimestamp_ && timestamp <= *lastTimestamp_)) {
        return;
    }
    const auto lifetime = shared_from_this();
    double step = timestamp - lastTimestamp_.value_or(timestamp);
    lastTimestamp_ = timestamp;
    const double waited = std::min(delay_, step);
    delay_ -= waited;
    step -= waited;
    leg_.elapsed += leg_.backwards ? -step : step;
    const double duration = leg_.animation.settlingDuration();
    if (leg_.backwards ? leg_.elapsed <= 0 : leg_.elapsed >= duration) {
        arrive();
        return;
    }
    present(std::lerp(leg_.from, leg_.to, leg_.animation.progress(leg_.elapsed)));
}

void PropertyAnimator::present(double progress) {
    progress_ = progress;
    const auto groups = groups_;
    for (const auto &[state, start] : groups) {
        // Before its place a group waits at its start.
        const double own = (progress - start) / (1 - start);
        state->present(start > 0 ? std::max(own, 0.0) : own);
    }
}

void PropertyAnimator::arrive() {
    const auto position = reversed_ ? AnimatingPosition::Start : AnimatingPosition::End;
    if (pausesOnCompletion_) {
        leg_.elapsed = leg_.backwards ? 0 : leg_.animation.settlingDuration();
        present(reversed_ ? 0 : 1);
        setPaused(true);
        return;
    }
    finish(position);
}

void PropertyAnimator::groupDidEnd() {
    std::erase_if(groups_, [](const Group &group) { return !group.state->isRunning(); });
    // Other animations took all of its properties.
    if (groups_.empty() && state_ == AnimatingState::Active) {
        finish(AnimatingPosition::Current);
    }
}

void PropertyAnimator::stopAnimation(bool withoutFinishing) {
    if (state_ != AnimatingState::Active) {
        return;
    }
    const auto lifetime = shared_from_this();
    if (!withoutFinishing) {
        setPaused(true);
        state_ = AnimatingState::Stopped;
        return;
    }
    completions_.clear();
    finish(AnimatingPosition::Current);
}

void PropertyAnimator::finishAnimation(AnimatingPosition position) {
    if (state_ != AnimatingState::Stopped) {
        throw std::logic_error("Only a stopped animator can be finished");
    }
    finish(position);
}

void PropertyAnimator::finish(AnimatingPosition position) {
    const auto lifetime = shared_from_this();
    state_ = AnimatingState::Inactive;
    paused_ = true;
    self_.reset();
    for (const auto &group : std::exchange(groups_, {})) {
        group.state->end(
            position == AnimatingPosition::Current ? std::nullopt
                                                   : std::optional(position == AnimatingPosition::End)
        );
    }
    for (const auto &completion : std::exchange(completions_, {})) {
        completion(position);
    }
}
} // namespace morphglass
