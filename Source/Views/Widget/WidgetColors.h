//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Colors/Color.h"

namespace morphglass::detail::widget {
// A gray with its opacity, in light and in dark.
Color tone(float light, float dark, float lightAlpha, float darkAlpha);
} // namespace morphglass::detail::widget
