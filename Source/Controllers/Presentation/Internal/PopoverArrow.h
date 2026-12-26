//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Path/Path.h"

// The arrow of popovers and of tips, measured in Apple's pictures of both.
namespace morphglass::detail::popover {
// What UIKit adds to the size of a popover's content.
constexpr double arrowLength = 13;
// The arrow is the corner of a square turned by an eighth, and this much narrower.
constexpr double arrowNarrowing = 0.88;
constexpr double arrowRadius = 4;

// On its own, for a shape without glass: it points up from the origin, which is the middle of its base.
inline lightmorph::Path arrowPath() {
    // Where its sides would meet.
    constexpr double tip = arrowLength + 1.65;
    constexpr double half = tip * arrowNarrowing;
    constexpr double joint = 5;
    constexpr double round = 3.4;
    lightmorph::Path path;
    path.moveToPoint({-half - joint, 1});
    path.addLineToPoint({-half - joint, 0});
    path.addQuadCurveToPoint({-half + joint * 0.66, -joint * 0.75}, {-half, 0});
    path.addLineToPoint({-round * arrowNarrowing, round - tip});
    path.addQuadCurveToPoint({round * arrowNarrowing, round - tip}, {0, -tip});
    path.addLineToPoint({half - joint * 0.66, -joint * 0.75});
    path.addQuadCurveToPoint({half + joint, 0}, {half, 0});
    path.addLineToPoint({half + joint, 1});
    path.closeSubpath();
    return path;
}
} // namespace morphglass::detail::popover
