//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Path/Path.h"
#include "Scene/Layer.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace morphglass::detail {
// Adds a part of a circle from an angle, both as fractions of a turn: clockwise from the right, or back with
// a negative length. It starts a path that is empty, and otherwise goes on from it with a line.
inline void
addArc(lightmorph::Path &path, lightmorph::Point center, double radius, double start, double length) {
    const int pieces = std::max(1, static_cast<int>(std::ceil(std::abs(length) * 4)));
    const double step = length * 2 * std::numbers::pi / pieces;
    const double handle = 4.0 / 3 * std::tan(step / 4) * radius;
    double angle = start * 2 * std::numbers::pi;
    const auto at = [&](double angle) {
        return lightmorph::path::Vec2{
            center.x + std::cos(angle) * radius, center.y + std::sin(angle) * radius
        };
    };
    if (path.empty()) {
        path.moveToPoint(at(angle));
    } else {
        path.addLineToPoint(at(angle));
    }
    for (int piece = 0; piece < pieces; ++piece, angle += step) {
        const auto from = at(angle);
        const auto to = at(angle + step);
        path.addCurveToPoint(
            to,
            {from.x - std::sin(angle) * handle, from.y + std::cos(angle) * handle},
            {to.x + std::sin(angle + step) * handle, to.y - std::cos(angle + step) * handle}
        );
    }
}
} // namespace morphglass::detail
