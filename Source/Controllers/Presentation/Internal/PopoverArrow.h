//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Events/PointerEvent.h"
#include "Morphglass/Views/ShapeView/Shape.h"
#include "Path/Path.h"
#include <algorithm>
#include <optional>
#include <string>

// The arrow of popovers and of tips, measured in Apple's pictures of both.
namespace morphglass::detail::popover {
// What UIKit adds to the size of a popover's content.
constexpr double arrowLength = 13;
// The arrow is the corner of a square turned by an eighth, and this much narrower.
constexpr double arrowNarrowing = 0.88;
constexpr double arrowRadius = 4;

// Without glass, where its sides would meet, how far from its middle they do with the edge, and how much
// further it curves into it.
constexpr double tip = arrowLength + 1.65;
constexpr double half = tip * arrowNarrowing;
constexpr double joint = 5;

// On its own, for a shape without glass: it points up from the origin, which is the middle of its base.
inline lightmorph::Path arrowPath() {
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

// A rounded box with the arrow at an edge, at its middle or `position` along it, in one outline.
inline Shape
balloon(ScreenEdge edge, lightmorph::CornerRadii radii, std::optional<double> position = std::nullopt) {
    const auto corners = radii.values();
    std::vector<double> parameters(corners.begin(), corners.end());
    if (position) {
        parameters.push_back(*position);
    }
    return Shape::custom(
        "balloon " + std::to_string(static_cast<int>(edge)),
        [edge](lightmorph::Rect rect, const std::vector<double> &parameters) {
            const bool vertical = edge == ScreenEdge::Top || edge == ScreenEdge::Bottom;
            const bool before = edge == ScreenEdge::Top || edge == ScreenEdge::Left;
            auto &size = vertical ? rect.size.height : rect.size.width;
            auto &origin = vertical ? rect.origin.y : rect.origin.x;
            size = std::max(0.0, size - arrowLength);
            origin += before ? arrowLength : 0;
            const auto box =
                Shape::unevenRoundedRectangle({parameters[0], parameters[1], parameters[2], parameters[3]})
                    .path(rect);
            auto arrow = arrowPath();
            const bool isPlaced = parameters.size() > 4;
            const double x = rect.origin.x + (isPlaced ? parameters[4] : rect.size.width / 2);
            const double y = rect.origin.y + (isPlaced ? parameters[4] : rect.size.height / 2);
            switch (edge) {
                case ScreenEdge::Top:
                    arrow.applyTransform(1, 0, 0, 1, x, rect.origin.y);
                    break;
                case ScreenEdge::Left:
                    arrow.applyTransform(0, 1, 1, 0, rect.origin.x, y);
                    break;
                case ScreenEdge::Right:
                    arrow.applyTransform(0, 1, -1, 0, rect.origin.x + rect.size.width, y);
                    break;
                default:
                    arrow.applyTransform(1, 0, 0, -1, x, rect.origin.y + rect.size.height);
                    break;
            }
            lightmorph::PathError error;
            return box
                .booleanWithPath(
                    &arrow,
                    lightmorph::path::BooleanOperation::Union,
                    lightmorph::path::FillRule::NonZero,
                    lightmorph::Path::defaultTolerance,
                    &error
                )
                .value_or(box);
        },
        std::move(parameters)
    );
}
} // namespace morphglass::detail::popover
