//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Scene/GradientLayer.h"
#include "UiUi/Colors/Gradient.h"
#include <span>
#include <vector>

namespace uiui::detail {
// What a gradient draws, in numbers that can be animated: its geometry, and the location and the four
// components of each stop.
void appendGradientData(std::vector<double> &data, const Gradient &gradient, const TraitCollection &traits);

size_t gradientDataSize(const Gradient &gradient);

// Lays the layer out in its superlayer to fill a rectangle of it. The layer may be larger than the rectangle.
void drawGradient(
    ipr::GradientLayer &layer,
    Gradient::Kind kind,
    std::span<const double> data,
    ipr::Rect rect,
    ipr::Rect covered
);
} // namespace uiui::detail
