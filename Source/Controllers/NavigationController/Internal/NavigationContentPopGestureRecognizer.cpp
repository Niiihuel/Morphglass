//
//  Created by ktiays on 2026/9/24.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Source/Controllers/NavigationController/Internal/NavigationContentPopGestureRecognizer.h"
#include "Source/Gestures/ScreenEdgePanGestureRecognizer/Internal/GestureFeature.h"
#include "Source/Interactions/PassthroughScrollInteraction/PassthroughScrollGestureRecognizer.h"
#include "Source/Views/ScrollView/Internal/ScrollPhysics.h"
#include "Source/Views/ScrollView/Internal/ScrollViewPanGestureRecognizer.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include <algorithm>
#include <cmath>

namespace morphglass {
namespace {
// 30 points for touches, 50 for scroll events.
constexpr double touchHysteresis = 30;
constexpr double scrollHysteresis = 50;
// Resting hysteresis restored when the recognizer resets.
constexpr double restingHysteresis = 15;
} // namespace

NavigationContentPopGestureRecognizer::NavigationContentPopGestureRecognizer() {
    setRecognizesWithoutEdge(true);
    setDelaysTouchesBegan(false);
    setAllowedScrollTypesMask(ScrollTypeMask::Continuous);
    setEdges(ScreenEdge::Left);
}

bool NavigationContentPopGestureRecognizer::acceptsPointer(const PointerEvent &event) const {
    return event.kind != PointerKind::Mouse && ScreenEdgePanGestureRecognizer::acceptsPointer(event);
}

bool NavigationContentPopGestureRecognizer::shouldTryToBegin(lightmorph::Point translation) {
    // The content swipe recognizes without an edge, so it always uses the complex hysteresis.
    const double hysteresis =
        shouldTryToBeginEventType() == EventType::Scroll ? scrollHysteresis : touchHysteresis;
    setHysteresis(hysteresis);
    const double verticalLimit = std::min(25.0, (hysteresis - 10) / 25 * std::abs(translation.x) + 10);
    if (std::abs(translation.y) >= verticalLimit) {
        // exceededYTranslation
        setState(GestureState::Failed);
        return false;
    }
    const double away = direction() * translation.x;
    if (away >= hysteresis) {
        return true;
    }
    if (away <= -hysteresis) {
        // unsupportedEdge
        setState(GestureState::Failed);
    }
    return false;
}

void NavigationContentPopGestureRecognizer::pointerEvent(const PointerEvent &event) {
    timestamp_ = event.timestamp;
    ScreenEdgePanGestureRecognizer::pointerEvent(event);
}

void NavigationContentPopGestureRecognizer::scrollingChangedWithEvent(const detail::ScrollEvent &event) {
    timestamp_ = event.timestamp();
    ScreenEdgePanGestureRecognizer::scrollingChangedWithEvent(event);
}

void NavigationContentPopGestureRecognizer::reset() {
    setHysteresis(restingHysteresis);
    ScreenEdgePanGestureRecognizer::reset();
}

bool NavigationContentPopGestureRecognizer::shouldRequireFailureOf(
    const GestureRecognizer &, const GestureRecognizer &other
) {
    return dynamic_cast<const detail::PassthroughScrollGestureRecognizer *>(&other) != nullptr;
}

bool NavigationContentPopGestureRecognizer::needsDynamicDependentRequirementForGestureRecognizer(
    const GestureRecognizer &other
) {
    // While active touches are pending with the root feature possible, defer to the base screen-edge
    // pan requirement rather than forcing a dynamic failure dependency.
    const bool touching =
        hasActiveTouchesEvent() && rootFeatureState() != detail::GestureFeatureState::Failed;
    if (touching || !other.isGestureType(GestureType::Pan)) {
        return ScreenEdgePanGestureRecognizer::needsDynamicDependentRequirementForGestureRecognizer(other);
    }
    const auto scroll = std::dynamic_pointer_cast<ScrollView>(other.view());
    if (dynamic_cast<const detail::ScrollViewPanGestureRecognizer *>(&other) && scroll) {
        // Treat an offset outside the scrollable range as bouncing.
        const auto offset = scroll->contentOffset();
        const auto minimum = scroll->minimumContentOffset();
        const auto maximum = scroll->maximumContentOffset();
        const lightmorph::Point nearest{
            std::clamp(offset.x, minimum.x, maximum.x), std::clamp(offset.y, minimum.y, maximum.y)
        };
        const double scale = scroll->pixelScale();
        if (scroll->isDecelerating() || detail::isPastLimit(offset, nearest, scale)) {
            return false;
        }
        const double edge = edges() == ScreenEdge::Left ? minimum.x : maximum.x;
        return !scroll->canScrollHorizontally() || !detail::isPastLimit({offset.x, 0}, {edge, 0}, scale);
    }
    return false;
}
} // namespace morphglass
