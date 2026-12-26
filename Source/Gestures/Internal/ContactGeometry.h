//
//  Created by ktiays on 2026/9/21.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once
#include "Scene/Layer.h"
#include <map>
#include <cstdint>
#include <cmath>

namespace morphglass::detail {
inline lightmorph::Point contactCentroid(const std::map<uint64_t, lightmorph::Point> &points) {
    lightmorph::Point result;
    for (const auto &[id, p] : points) {
        result.x += p.x;
        result.y += p.y;
    }
    if (!points.empty()) {
        result.x /= points.size();
        result.y /= points.size();
    }
    return result;
}

inline double contactDistance(lightmorph::Point a, lightmorph::Point b) {
    return std::hypot(a.x - b.x, a.y - b.y);
}
} // namespace morphglass::detail
