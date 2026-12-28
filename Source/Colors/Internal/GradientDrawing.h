//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Scene/GradientLayer.h"
#include "Morphglass/Colors/Gradient.h"
#include <span>
#include <vector>

namespace morphglass::detail {
struct ColorStop {
    double location;
    lightmorph::Color color;
};

// From one color to the other by how they look.
lightmorph::Color mixed(const lightmorph::Color &from, const lightmorph::Color &to, double fraction);

// Gives a layer the colors, which it mixes as SwiftUI does, by how they look: more of them go in between.
void setColorStops(lightmorph::GradientLayer &layer, const std::vector<ColorStop> &stops);

// What a gradient draws, in numbers that can be animated: its geometry, and the location and the four
// components of each stop.
void appendGradientData(std::vector<double> &data, const Gradient &gradient, const TraitCollection &traits);

size_t gradientDataSize(const Gradient &gradient);

// Lays the layer out in its superlayer to fill a rectangle of it. The layer may be larger than the rectangle.
void drawGradient(
    lightmorph::GradientLayer &layer,
    Gradient::Kind kind,
    std::span<const double> data,
    lightmorph::Rect rect,
    lightmorph::Rect covered
);
} // namespace morphglass::detail
