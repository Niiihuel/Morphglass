//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Charts/ChartMark.h"
#include "Path/Path.h"
#include <span>

namespace morphglass::detail {
// Adds the line through the points, from where the path is when it `continues`. Backwards it goes over the
// same curve from the last point to the first, which closes an area.
void addCurve(
    lightmorph::Path &path,
    std::span<const lightmorph::Point> points,
    InterpolationMethod method,
    bool continues = false,
    bool backwards = false
);
} // namespace morphglass::detail
