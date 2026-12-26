//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Scene/Layer.h"
#include <algorithm>
#include <cmath>

namespace morphglass::detail {
// A spring takes the fraction out of 0 and 1, but no size below nothing.
inline lightmorph::Rect
interpolateRect(const lightmorph::Rect &from, const lightmorph::Rect &to, double fraction) {
    return {
        std::lerp(from.origin.x, to.origin.x, fraction),
        std::lerp(from.origin.y, to.origin.y, fraction),
        std::max(0.0, std::lerp(from.size.width, to.size.width, fraction)),
        std::max(0.0, std::lerp(from.size.height, to.size.height, fraction))
    };
}
} // namespace morphglass::detail
