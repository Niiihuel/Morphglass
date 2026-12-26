//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Interactions/KeyframeAnimator/KeyframeAnimator.h"
#include "Morphglass/Views/View/View.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace morphglass {
KeyframeAnimator::KeyframeAnimator(std::vector<KeyframeTrack> tracks, Update update, bool repeating)
    : tracks_(std::move(tracks)), current_(tracks_), update_(std::move(update)), repeating_(repeating) {}

std::shared_ptr<KeyframeAnimator>
KeyframeAnimator::create(std::vector<KeyframeTrack> tracks, Update update, bool repeating) {
    if (!update) {
        throw std::invalid_argument("A keyframe animator needs something to update");
    }
    return std::shared_ptr<KeyframeAnimator>(
        new KeyframeAnimator(std::move(tracks), std::move(update), repeating)
    );
}

double KeyframeAnimator::duration() const {
    double result = 0;
    for (const auto &track : tracks_) {
        result = std::max(result, track.duration());
    }
    return result;
}

void KeyframeAnimator::didMoveToView(const std::shared_ptr<View> &view) {
    if (view) {
        show(time_);
        if (repeating_) {
            trigger();
        }
    }
}

void KeyframeAnimator::didMoveToWindow(
    const std::shared_ptr<Window> &, const std::shared_ptr<Window> &newWindow
) {
    if (newWindow && playing_) {
        // The time out of the window does not count.
        start_.reset();
        setNeedsAnimationUpdate();
    }
}

void KeyframeAnimator::trigger() {
    for (size_t index = 0; index < tracks_.size(); ++index) {
        current_[index] =
            playing_
                ? tracks_[index].startingFrom(current_[index].value(time_), current_[index].velocity(time_))
                : tracks_[index];
    }
    playing_ = true;
    start_.reset();
    time_ = 0;
    setNeedsAnimationUpdate();
}

void KeyframeAnimator::stop() {
    playing_ = false;
}

void KeyframeAnimator::show(double time) {
    time_ = time;
    const auto target = view();
    if (!target) {
        return;
    }
    std::vector<double> values;
    for (const auto &track : current_) {
        values.push_back(track.value(time));
    }
    update_(*target, values);
}

bool KeyframeAnimator::advanceAnimations(double timestamp) {
    const auto target = view();
    if (!playing_ || !target || !target->window()) {
        return false;
    }
    if (!start_) {
        start_ = timestamp - time_;
    }
    double time = timestamp - *start_;
    const double length = duration();
    if (time >= length && repeating_ && length > 0) {
        time = std::fmod(time, length);
        start_ = timestamp - time;
        current_ = tracks_;
    }
    playing_ = time < length;
    show(std::min(time, length));
    return playing_;
}
} // namespace morphglass
