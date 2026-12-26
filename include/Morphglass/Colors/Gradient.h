//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Scene/Layer.h"
#include "Morphglass/Colors/Color.h"
#include <numbers>
#include <vector>

namespace morphglass {
struct GradientStop {
    Color color;
    // Where the color is, from 0 at the start of the gradient to 1 at its end.
    double location = 0;

    bool operator==(const GradientStop &) const = default;
};

// Colors that blend along a line, out of a center or around it. Points go from 0 to 1 across what the
// gradient fills.
class Gradient {
    public:
    enum class Kind { Linear, Radial, Elliptical, Angular };

    using Stops = std::vector<GradientStop>;

    // Colors at equal distances.
    static Stops evenly(const std::vector<Color> &colors);

    static Gradient linear(Stops stops, lightmorph::Point start = {0.5, 0}, lightmorph::Point end = {0.5, 1});

    // The radii are in points.
    static Gradient
    radial(Stops stops, double startRadius, double endRadius, lightmorph::Point center = {0.5, 0.5});

    // An ellipse with the proportions of what it fills. The radii are fractions of its size: 0.5 reaches its
    // edges.
    static Gradient elliptical(
        Stops stops, double startRadius = 0, double endRadius = 0.5, lightmorph::Point center = {0.5, 0.5}
    );

    // Around the center, clockwise from the right, in radians. What a sweep of less than a turn leaves takes
    // the color of the end that is nearer.
    static Gradient angular(
        Stops stops,
        double startAngle = 0,
        double endAngle = 2 * std::numbers::pi,
        lightmorph::Point center = {0.5, 0.5}
    );

    Kind kind() const {
        return kind_;
    }

    const Stops &stops() const {
        return stops_;
    }

    // The start and end points of a linear gradient, or the center and the two radii or angles.
    const std::vector<double> &geometry() const {
        return geometry_;
    }

    bool operator==(const Gradient &) const = default;

    private:
    Gradient(Kind kind, Stops stops, std::vector<double> geometry);

    Kind kind_;
    Stops stops_;
    std::vector<double> geometry_;
};
} // namespace morphglass
