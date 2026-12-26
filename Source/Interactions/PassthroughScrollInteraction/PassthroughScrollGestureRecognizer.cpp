//
//  Created by ktiays on 2026/9/24.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Source/Interactions/PassthroughScrollInteraction/PassthroughScrollGestureRecognizer.h"
#include "Morphglass/Events/Internal/ScrollEvent/ScrollEvent.h"
#include "Morphglass/Events/Touch.h"
#include <cmath>

namespace morphglass::detail {
namespace {
constexpr double hysteresis = 10;
constexpr double tapDuration = 1.5;
} // namespace

PassthroughScrollGestureRecognizer::PassthroughScrollGestureRecognizer() {
    setCancelsTouchesInView(false);
    setDelaysTouchesBegan(false);
    setDelaysTouchesEnded(false);
}

bool PassthroughScrollGestureRecognizer::canBePreventedBy(const std::shared_ptr<GestureRecognizer> &) const {
    return false;
}

bool PassthroughScrollGestureRecognizer::shouldReceiveEvent(const Event &event) const {
    if (event.type() != EventType::Scroll) {
        return GestureRecognizer::shouldReceiveEvent(event);
    }
    const auto location = static_cast<const ScrollEvent &>(event).locationInView(nullptr);
    return location && shouldReceiveScroll_ && shouldReceiveScroll_(*location);
}

void PassthroughScrollGestureRecognizer::scrollingChangedWithEvent(const ScrollEvent &event) {
    const auto delta = event.adjustedDeltaForPan(true, true);
    if (state() == GestureState::Possible && (delta.x != 0 || delta.y != 0)) {
        start_ = event.locationInView(nullptr).value_or(lightmorph::Point{});
        end(PassthroughEndReason::Drag);
    }
}

void PassthroughScrollGestureRecognizer::touchesBegan(const Touches &touches, const Event &) {
    if (identifier_ || touches.empty() || state() != GestureState::Possible) {
        return;
    }
    identifier_ = touches.front()->identifier();
    start_ = touches.front()->pointerEvent().location;
    startTime_ = touches.front()->timestamp();
}

void PassthroughScrollGestureRecognizer::touchesMoved(const Touches &touches, const Event &) {
    for (const auto &touch : touches) {
        if (touch->identifier() != identifier_) {
            continue;
        }
        const auto location = touch->pointerEvent().location;
        if (std::hypot(location.x - start_.x, location.y - start_.y) > hysteresis) {
            end(PassthroughEndReason::Drag);
        }
    }
}

void PassthroughScrollGestureRecognizer::touchesEnded(const Touches &touches, const Event &) {
    for (const auto &touch : touches) {
        if (touch->identifier() != identifier_) {
            continue;
        }
        const auto location = touch->pointerEvent().location;
        if (std::hypot(location.x - start_.x, location.y - start_.y) > hysteresis) {
            end(PassthroughEndReason::Drag);
        } else {
            end(touch->timestamp() - startTime_ <= tapDuration ? PassthroughEndReason::Tap
                                                               : PassthroughEndReason::Hold);
        }
    }
}

void PassthroughScrollGestureRecognizer::touchesCancelled(const Touches &, const Event &) {
    identifier_.reset();
    setState(GestureState::Failed);
}

void PassthroughScrollGestureRecognizer::end(PassthroughEndReason reason) {
    identifier_.reset();
    endReason_ = reason;
    setState(GestureState::Ended);
}

void PassthroughScrollGestureRecognizer::reset() {
    GestureRecognizer::reset();
    identifier_.reset();
    endReason_ = PassthroughEndReason::None;
}
} // namespace morphglass::detail
