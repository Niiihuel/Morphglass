//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Animation/ViewAnimation/ViewAnimation.h"
#include <algorithm>
#include <cmath>

// How a television's alerts, sheets and popovers come and go, in the middle of the screen: they grow from
// nine tenths, and are opaque before they stop.
namespace morphglass::detail::televisionCard {
inline constexpr double cornerRadius = 64;
inline constexpr double presentation = 0.333;
inline constexpr double dismissal = 0.25;

inline constexpr double duration(bool presenting) {
    return presenting ? presentation : dismissal;
}

struct State {
    double alpha = 1;
    double scale = 1;
};

// With less motion it only fades.
inline State state(bool presenting, double progress, bool reducesMotion) {
    static const auto growth = AnimationOptions().withTimingCurve({0.13, 0.38, 0.18, 1});
    static const auto fade = AnimationOptions().withTimingCurve({0.35, 0, 0.18, 1});
    const double faded = fade.progress(std::min(1.0, progress * duration(presenting) / dismissal));
    const double grown = presenting ? growth.progress(progress) : 1 - growth.progress(progress);
    return {presenting ? faded : 1 - faded, reducesMotion ? 1 : std::lerp(0.9, 1.0, grown)};
}
} // namespace morphglass::detail::televisionCard
