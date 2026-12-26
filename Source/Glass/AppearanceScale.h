//
//  Created by ktiays on 2026/11/8.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Scene/Layer.h"
#include <algorithm>

namespace morphglass::detail::glass {
// Computes the appearance scale of glass at visibility `shown`: 1 + (1 - shown) * (s - 1).
// Glass that materializes starts up to 1.2x taller and at most 16 points wider when hidden; glass merging
// with a neighbor scales toward 0.2x.
inline lightmorph::Point appearanceScale(double shown, double width, bool matched) {
    const double hidden = 1 - shown;
    if (matched) {
        return {1 + (0.2 - 1) * hidden, 1 + (0.2 - 1) * hidden};
    }
    const double horizontal = width > 0 ? std::min(1.2, (width + 16) / width) : 1.2;
    return {1 + (horizontal - 1) * hidden, 1 + 0.2 * hidden};
}
} // namespace morphglass::detail::glass
