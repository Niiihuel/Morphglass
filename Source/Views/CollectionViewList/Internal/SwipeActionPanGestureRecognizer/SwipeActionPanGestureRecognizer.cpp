//
//  Created by ktiays on 2026/12/5.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Source/Views/CollectionViewList/Internal/SwipeActionPanGestureRecognizer/SwipeActionPanGestureRecognizer.h"

namespace morphglass::detail::list {
SwipeActionPanGestureRecognizer::SwipeActionPanGestureRecognizer() {
    setAllowedPointerKinds({PointerKind::Touch, PointerKind::Pen});
    setMaximumNumberOfTouches(1);
    setAllowedScrollTypesMask(ScrollTypeMask::All);
}

bool SwipeActionPanGestureRecognizer::isGestureType(GestureType type) const {
    return type == GestureType::SwipeActionPan || PanGestureRecognizer::isGestureType(type);
}

bool SwipeActionPanGestureRecognizer::shouldTryToBegin(lightmorph::Point movement) {
    const auto scroll = activeEventOfType(EventType::Scroll);
    if (scroll && static_cast<const detail::ScrollEvent &>(*scroll).scrollType() == ScrollType::Discrete &&
        velocity().x == 0) {
        return false;
    }
    return PanGestureRecognizer::shouldTryToBegin(movement);
}

void SwipeActionPanGestureRecognizer::scrollingChangedWithEvent(const detail::ScrollEvent &event) {
    PanGestureRecognizer::scrollingChangedWithEvent(event);
    // The list waits for this gesture to fail, and a wheel that turns up or down will not swipe.
    const auto delta = event.adjustedDeltaForPan(true, true);
    if (event.scrollType() == ScrollType::Discrete && state() == GestureState::Possible && delta.x == 0 &&
        delta.y != 0) {
        setState(GestureState::Failed);
    }
}
} // namespace morphglass::detail::list
