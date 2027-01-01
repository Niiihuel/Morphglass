//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Source/Views/Dock/DockLayout.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace morphglass::detail::dock {
double magnified(double position, double size, const Magnification &magnification) {
    const double place = size + itemSpacing;
    const double growth = std::max(0.0, magnification.size - size) * magnification.amount;
    // So that the place under the pointer, half of it at each side, grows by all of it.
    const double furthest = growth / (2 * std::sin(std::numbers::pi / (4 * reach)));
    const double distance = std::clamp((position - magnification.pointer) / (place * reach), -1.0, 1.0);
    return position + furthest * std::sin(distance * std::numbers::pi / 2);
}

std::vector<Span> spans(
    const std::vector<double> &places,
    double start,
    double size,
    const std::optional<Magnification> &magnification
) {
    std::vector<Span> result;
    result.reserve(places.size());
    const auto edge = [&](double position) {
        return magnification ? magnified(position, size, *magnification) : position;
    };
    for (const double taken : places) {
        const double end = start + taken * (size + itemSpacing);
        const double first = edge(start);
        result.push_back({first, edge(end) - first});
        start = end;
    }
    return result;
}
} // namespace morphglass::detail::dock
