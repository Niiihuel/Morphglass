//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Source/Views/Dock/DockLayout.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace morphglass::detail::dock {
namespace {
constexpr double smallestSize = 16;
// Smaller pictures are closer to each other and to the edges of the glass.
constexpr double regularSize = 48;
// What the items leave at both ends of the screen is a place less this.
constexpr double marginOverlap = 6;
} // namespace

Metrics metricsFor(double size) {
    return size < regularSize ? Metrics{size, 2, 12, size < 24 ? 6.0 : 3.0, size < 24 ? 11.0 : 14.0}
                              : Metrics{size, 4, 16, 8, size < 56 ? 22.0 : 28.0};
}

double fittingSize(double size, double places, double length) {
    if (places * metricsFor(size).place() <= length - 2 * (metricsFor(size).place() - marginOverlap)) {
        return size;
    }
    const double place = (length + 2 * marginOverlap) / (places + 2);
    const double regular = place - metricsFor(regularSize).spacing;
    return std::clamp(
        regular >= regularSize ? regular : place - metricsFor(smallestSize).spacing, smallestSize, size
    );
}

double magnified(double position, const Metrics &metrics, const std::optional<Magnification> &magnification) {
    if (!magnification) {
        return position;
    }
    const double growth = std::max(0.0, magnification->size - metrics.size) * magnification->amount;
    // So that the place under the pointer, half of it at each side, grows by all of it.
    const double furthest = growth / (2 * std::sin(std::numbers::pi / (4 * reach)));
    const double distance =
        std::clamp((position - magnification->pointer) / (metrics.place() * reach), -1.0, 1.0);
    return position + furthest * std::sin(distance * std::numbers::pi / 2);
}

Span magnified(const Span &span, const Metrics &metrics, const std::optional<Magnification> &magnification) {
    const double start = magnified(span.start, metrics, magnification);
    return {start, magnified(span.end(), metrics, magnification) - start};
}
} // namespace morphglass::detail::dock
