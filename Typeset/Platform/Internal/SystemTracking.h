//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

// Where Apple's system font is not to be had, the free faces closest to it stand in for it: Inter, or Adwaita
// Sans, which derives from it.
namespace typeset::detail::canvas {
// Of the drawings that Inter and Adwaita Sans have for each size, the one for a font's.
inline double opticalSize(double pointSize) {
    return std::round(std::clamp(pointSize, 14.0, 32.0));
}

// What sets the faces closest to Apple's as wide as it, in thousandths of the size: measured with
// script/fonts/Widths.swift.
inline double systemTracking(double pointSize, int weight) {
    static constexpr std::array<std::pair<double, double>, 13> bySize{{
        {8, 21.5},
        {11, 2},
        {14, -14.6},
        {17, -22.5},
        {19, -21.4},
        {20, -26.6},
        {22, -28.2},
        {24, -25.9},
        {28, -16.7},
        {32, -8.8},
        {36, -11.2},
        {48, -14.1},
        {96, -21.5},
    }};
    // More for each weight from 100 to 900, at the smallest and the largest optical size.
    static constexpr std::array<double, 9> small{-1.7, -3.9, -0.8, 0, 6.9, 11.1, 18, 28.9, 37.5};
    static constexpr std::array<double, 9> large{5.1, -0.2, 1.5, 0, 4.4, 5.7, 10.1, 18.3, 23.6};
    const double size = std::clamp(pointSize, bySize.front().first, bySize.back().first);
    const auto next = std::ranges::lower_bound(
        bySize.begin() + 1, bySize.end(), size, {}, &std::pair<double, double>::first
    );
    const auto previous = next - 1;
    const auto index = static_cast<size_t>(std::clamp(weight / 100, 1, 9) - 1);
    return (std::lerp(
                previous->second, next->second, (size - previous->first) / (next->first - previous->first)
            ) +
            std::lerp(small[index], large[index], (opticalSize(pointSize) - 14) / 18)) *
           pointSize / 1000;
}
} // namespace typeset::detail::canvas
