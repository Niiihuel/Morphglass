//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Path/Path.h"
#include "Scene/Layer.h"
#include <functional>
#include <memory>
#include <vector>

namespace morphglass {
// An outline that fits any rectangle.
class Shape {
    public:
    // Draws the outline in a rectangle, with the numbers the shape was made with, or with those in between
    // while it animates to another one.
    using Builder =
        std::function<lightmorph::Path(lightmorph::Rect rect, const std::vector<double> &parameters)>;

    static Shape rectangle();

    // With the smooth corners of the system, or with arcs of a circle.
    static Shape
    roundedRectangle(double radius, lightmorph::CornerCurve curve = lightmorph::CornerCurve::Continuous);

    static Shape unevenRoundedRectangle(
        lightmorph::CornerRadii radii, lightmorph::CornerCurve curve = lightmorph::CornerCurve::Continuous
    );

    // In the middle of the rectangle, and as large as its shorter side.
    static Shape circle();

    static Shape ellipse();

    static Shape capsule();

    // Shapes that share a name animate from one to another.
    static Shape custom(std::string name, Builder builder, std::vector<double> parameters = {});

    lightmorph::Path path(lightmorph::Rect rect) const;

    lightmorph::Path path(lightmorph::Rect rect, const std::vector<double> &parameters, double inset) const;

    const std::string &name() const {
        return name_;
    }

    const std::vector<double> &parameters() const {
        return parameters_;
    }

    private:
    Shape(std::string name, Builder builder, std::vector<double> parameters, bool parametersAreRadii);

    std::string name_;
    std::shared_ptr<const Builder> builder_;
    std::vector<double> parameters_;
    // The corners of an inset shape stay concentric.
    bool parametersAreRadii_;
};
} // namespace morphglass
