//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <array>
#include <cstdint>

namespace morphglass {
// How round a corner is.
struct CornerRadius {
    enum class Kind : uint8_t { Fixed, ContainerConcentric, Capsule };

    Kind kind = Kind::Fixed;
    // The radius, the smallest one, or the largest one.
    double value = 0;

    CornerRadius() = default;

    // NOLINTNEXTLINE(google-explicit-constructor): a number is a fixed radius.
    CornerRadius(double radius) : value(radius) {}

    CornerRadius(Kind kind, double value) : kind(kind), value(value) {}

    static CornerRadius fixed(double radius) {
        return {Kind::Fixed, radius};
    }

    // With the center of the container's corner, so that the gap between them is even around it: the
    // container's radius less the distance to its edges. The container is the closest view around it with
    // round corners, or the display.
    static CornerRadius containerConcentric(double minimum = 0) {
        return {Kind::ContainerConcentric, minimum};
    }

    bool operator==(const CornerRadius &) const = default;
};

// The corners of a view, which stay as they are told to be when it or its container changes. None is rounder
// than half of the shorter side.
struct CornerConfiguration {
    // The corners of a group are all as round as the roundest of them.
    enum class Uniformity : uint8_t { None, Edges, All };

    CornerRadius topLeft;
    CornerRadius topRight;
    CornerRadius bottomLeft;
    CornerRadius bottomRight;
    Uniformity uniformity = Uniformity::None;

    static CornerConfiguration corners(CornerRadius radius) {
        return {radius, radius, radius, radius};
    }

    static CornerConfiguration
    corners(CornerRadius topLeft, CornerRadius topRight, CornerRadius bottomLeft, CornerRadius bottomRight) {
        return {topLeft, topRight, bottomLeft, bottomRight};
    }

    static CornerConfiguration uniformCorners(CornerRadius radius) {
        return {radius, radius, radius, radius, Uniformity::All};
    }

    // The two corners of the top are alike, and the two of the bottom.
    static CornerConfiguration uniformEdges(CornerRadius top, CornerRadius bottom) {
        return {top, top, bottom, bottom, Uniformity::Edges};
    }

    // Half of the shorter side, up to `maximum`: a taller view then has straight sides.
    static CornerConfiguration capsule(double maximum = 1e9) {
        return corners({CornerRadius::Kind::Capsule, maximum});
    }

    bool operator==(const CornerConfiguration &) const = default;
};
} // namespace morphglass
