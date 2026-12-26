//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <algorithm>
#include <array>
#include <cmath>

namespace morphglass::detail {
// Measured on iOS 26.2: while the edge of a dragged row is this far past the edge of the table, or inside it
// when negative, the table scrolls these whole points in every tick.
constexpr double autoscrollTick = 0.02;
constexpr double autoscrollInset = 8;

inline double autoscrollStep(double depth) {
    constexpr std::array depths{-3.0, 6.0, 8.0, 10.0, 12.0, 16.0, 20.0, 22.0};
    constexpr std::array steps{2.0, 2.0, 3.0, 3.0, 4.0, 6.0, 8.0, 10.0};
    if (depth < -autoscrollInset) {
        return 0;
    }
    for (size_t index = 1; index < depths.size(); ++index) {
        const double from = depths[index - 1];
        if (depth < depths[index]) {
            const double progress = std::max(0.0, (depth - from) / (depths[index] - from));
            return std::round(std::lerp(steps[index - 1], steps[index], progress));
        }
    }
    return steps.back();
}
} // namespace morphglass::detail
