//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Path/Path.h"
#include <algorithm>

namespace morphglass::detail {
// The line of a check mark inside of a circle, as much of it as is drawn from its short end.
inline lightmorph::Path checkMark(lightmorph::Rect rect, double drawn) {
    const auto at = [&](double x, double y) {
        return lightmorph::path::Vec2{
            rect.origin.x + x * rect.size.width, rect.origin.y + y * rect.size.height
        };
    };
    const auto start = at(0.315, 0.525);
    const auto corner = at(0.445, 0.655);
    const auto end = at(0.695, 0.37);
    // Of its length, up to the corner.
    constexpr double first = 0.33;
    const auto between = [](auto from, auto to, double fraction) {
        return lightmorph::path::Vec2{
            from.x + (to.x - from.x) * fraction, from.y + (to.y - from.y) * fraction
        };
    };
    lightmorph::Path path;
    path.moveToPoint(start);
    path.addLineToPoint(between(start, corner, std::min(1.0, drawn / first)));
    if (drawn > first) {
        path.addLineToPoint(between(corner, end, (drawn - first) / (1 - first)));
    }
    return path;
}
} // namespace morphglass::detail
