//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Views/ShapeView/Shape.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include <string>

namespace morphglass {
namespace {
struct CornerPoint {
    double along;
    double across;
};

// A corner in units of its radius, from the edge before it to the edge after it: the distances from the
// corner along the first edge and along the second. Three curves draw it.
constexpr std::array<CornerPoint, 10> continuousCorner{
    {{1.52866483, 0},
     {1.08849296, 0},
     {0.86840694, 0},
     {0.63149379, 0.07491139},
     {0.37282383, 0.16905956},
     {0.16905956, 0.37282383},
     {0.07491139, 0.63149379},
     {0, 0.86840694},
     {0, 1.08849296},
     {0, 1.52866483}}
};

// The same three curves along an arc of a circle.
constexpr std::array<CornerPoint, 10> circularCorner{
    {{1, 0},
     {0.82446774, 0},
     {0.65201349, 0.04620848},
     {0.5, 0.1339746},
     {0.34798651, 0.22174072},
     {0.22174072, 0.34798651},
     {0.1339746, 0.5},
     {0.04620848, 0.65201349},
     {0, 0.82446774},
     {0, 1}}
};

lightmorph::Path
roundedPath(lightmorph::Rect rect, const std::vector<double> &radii, lightmorph::CornerCurve curve) {
    lightmorph::Path path;
    const double side = std::max(0.0, std::min(rect.size.width, rect.size.height) / 2);
    const double left = rect.origin.x;
    const double top = rect.origin.y;
    const double right = left + rect.size.width;
    const double bottom = top + rect.size.height;

    // Where each corner is, clockwise from the top left, and the direction of its edges away from it.
    struct Corner {
        double x;
        double y;
        lightmorph::path::Vec2 before;
        lightmorph::path::Vec2 after;
    };

    const std::array<Corner, 4> corners{
        {{left, top, {0, 1}, {1, 0}},
         {right, top, {-1, 0}, {0, 1}},
         {right, bottom, {0, -1}, {-1, 0}},
         {left, bottom, {1, 0}, {0, -1}}}
    };
    for (size_t index = 0; index < corners.size(); ++index) {
        const auto &corner = corners[index];
        const double radius = std::clamp(radii[index % radii.size()], 0.0, side);
        // A smooth corner is longer than its radius. Where it does not fit, it nears the arc.
        const double extent = continuousCorner.front().along;
        const double smooth = curve != lightmorph::CornerCurve::Continuous || radius <= 0
                                  ? 0
                                  : std::clamp((side / radius - 1) / (extent - 1), 0.0, 1.0);
        std::array<lightmorph::path::Vec2, 10> points;
        for (size_t point = 0; point < points.size(); ++point) {
            const double along =
                std::lerp(circularCorner[point].along, continuousCorner[point].along, smooth) * radius;
            const double across =
                std::lerp(circularCorner[point].across, continuousCorner[point].across, smooth) * radius;
            points[point] = {
                corner.x + corner.before.x * along + corner.after.x * across,
                corner.y + corner.before.y * along + corner.after.y * across
            };
        }
        if (index == 0) {
            path.moveToPoint(points[0]);
        } else {
            path.addLineToPoint(points[0]);
        }
        for (size_t point = 0; radius > 0 && point < 9; point += 3) {
            path.addCurveToPoint(points[point + 3], points[point + 1], points[point + 2]);
        }
    }
    path.closeSubpath();
    return path;
}
} // namespace

Shape::Shape(std::string name, Builder builder, std::vector<double> parameters, bool parametersAreRadii)
    : name_(std::move(name)), builder_(std::make_shared<Builder>(std::move(builder))),
      parameters_(std::move(parameters)), parametersAreRadii_(parametersAreRadii) {
    if (!*builder_) {
        throw std::invalid_argument("A shape needs a function that draws it");
    }
}

Shape Shape::rectangle() {
    // A rounded rectangle without corners, so that it may animate to one with them.
    return roundedRectangle(0);
}

Shape Shape::roundedRectangle(double radius, lightmorph::CornerCurve curve) {
    return unevenRoundedRectangle({radius, radius, radius, radius}, curve);
}

Shape Shape::unevenRoundedRectangle(lightmorph::CornerRadii radii, lightmorph::CornerCurve curve) {
    return {
        curve == lightmorph::CornerCurve::Continuous ? "rounded" : "rounded with arcs",
        [curve](lightmorph::Rect rect, const std::vector<double> &values) {
            return roundedPath(rect, values, curve);
        },
        {radii.topLeft, radii.topRight, radii.bottomRight, radii.bottomLeft},
        true
    };
}

Shape Shape::circle() {
    return {
        "circle",
        [](lightmorph::Rect rect, const std::vector<double> &) {
            const double side = std::min(rect.size.width, rect.size.height);
            return lightmorph::Path::ellipse(
                {rect.origin.x + (rect.size.width - side) / 2,
                 rect.origin.y + (rect.size.height - side) / 2,
                 side,
                 side}
            );
        },
        {},
        false
    };
}

Shape Shape::ellipse() {
    return {
        "ellipse",
        [](lightmorph::Rect rect, const std::vector<double> &) { return lightmorph::Path::ellipse(rect); },
        {},
        false
    };
}

Shape Shape::capsule() {
    return {
        "capsule",
        [](lightmorph::Rect rect, const std::vector<double> &) {
            const double radius = std::min(rect.size.width, rect.size.height) / 2;
            return roundedPath(rect, {radius}, lightmorph::CornerCurve::Circular);
        },
        {},
        false
    };
}

Shape Shape::custom(std::string name, Builder builder, std::vector<double> parameters) {
    return {"custom " + name, std::move(builder), std::move(parameters), false};
}

lightmorph::Path Shape::path(lightmorph::Rect rect) const {
    return path(rect, parameters_, 0);
}

lightmorph::Path
Shape::path(lightmorph::Rect rect, const std::vector<double> &parameters, double inset) const {
    const lightmorph::Rect inner{
        rect.origin.x + inset,
        rect.origin.y + inset,
        std::max(0.0, rect.size.width - 2 * inset),
        std::max(0.0, rect.size.height - 2 * inset)
    };
    if (!parametersAreRadii_ || inset == 0) {
        return (*builder_)(inner, parameters);
    }
    auto radii = parameters;
    for (auto &radius : radii) {
        radius = std::max(0.0, radius - inset);
    }
    return (*builder_)(inner, radii);
}
} // namespace morphglass
