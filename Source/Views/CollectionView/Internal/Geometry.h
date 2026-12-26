//
//  Created by ktiays on 2026/9/25.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Scene/Layer.h"
#include <algorithm>
#include <cmath>
#include <optional>

// Half-open rectangle arithmetic used by collection view layout decisions: rectangles that only touch
// do not intersect, a zero-size rectangle strictly inside another intersects it, and a point on the
// maximum edge is outside.
namespace morphglass::detail::collectionView::geometry {

inline double minX(const lightmorph::Rect &rect) {
    return rect.origin.x;
}

inline double minY(const lightmorph::Rect &rect) {
    return rect.origin.y;
}

inline double maxX(const lightmorph::Rect &rect) {
    return rect.origin.x + rect.size.width;
}

inline double maxY(const lightmorph::Rect &rect) {
    return rect.origin.y + rect.size.height;
}

inline double midX(const lightmorph::Rect &rect) {
    return rect.origin.x + rect.size.width * 0.5;
}

inline double midY(const lightmorph::Rect &rect) {
    return rect.origin.y + rect.size.height * 0.5;
}

inline bool isEmpty(const lightmorph::Rect &rect) {
    return rect.size.width <= 0 || rect.size.height <= 0;
}

inline bool isFinite(const lightmorph::Rect &rect) {
    return std::isfinite(rect.origin.x) && std::isfinite(rect.origin.y) && std::isfinite(rect.size.width) &&
           std::isfinite(rect.size.height);
}

// Returns whether two rectangles strictly overlap.
inline bool intersects(const lightmorph::Rect &a, const lightmorph::Rect &b) {
    return minX(a) < maxX(b) && minX(b) < maxX(a) && minY(a) < maxY(b) && minY(b) < maxY(a);
}

// Returns the intersection rectangle, or std::nullopt when disjoint.
inline std::optional<lightmorph::Rect> intersection(const lightmorph::Rect &a, const lightmorph::Rect &b) {
    const double x1 = std::max(minX(a), minX(b));
    const double x2 = std::min(maxX(a), maxX(b));
    const double y1 = std::max(minY(a), minY(b));
    const double y2 = std::min(maxY(a), maxY(b));
    if (x2 < x1 || y2 < y1) {
        return std::nullopt;
    }
    return lightmorph::Rect{x1, y1, x2 - x1, y2 - y1};
}

// Returns the bounding union of two valid rectangles.
inline lightmorph::Rect unionRect(const lightmorph::Rect &a, const lightmorph::Rect &b) {
    const double x1 = std::min(minX(a), minX(b));
    const double y1 = std::min(minY(a), minY(b));
    return {x1, y1, std::max(maxX(a), maxX(b)) - x1, std::max(maxY(a), maxY(b)) - y1};
}

// Returns whether rectangle `a` encloses rectangle `b`.
inline bool contains(const lightmorph::Rect &a, const lightmorph::Rect &b) {
    return minX(b) >= minX(a) && minY(b) >= minY(a) && maxX(b) <= maxX(a) && maxY(b) <= maxY(a);
}

// Returns whether `point` lies inside the half-open rectangle `rect`.
inline bool contains(const lightmorph::Rect &rect, lightmorph::Point point) {
    return point.x >= minX(rect) && point.x < maxX(rect) && point.y >= minY(rect) && point.y < maxY(rect);
}

inline lightmorph::Rect offset(const lightmorph::Rect &rect, double dx, double dy) {
    return {rect.origin.x + dx, rect.origin.y + dy, rect.size.width, rect.size.height};
}

inline lightmorph::Rect
inset(const lightmorph::Rect &rect, double top, double left, double bottom, double right) {
    return {
        rect.origin.x + left,
        rect.origin.y + top,
        std::max(0.0, rect.size.width - left - right),
        std::max(0.0, rect.size.height - top - bottom),
    };
}

// Pixel-grid rounding: round(value * scale) / scale.
inline double roundToScale(double value, double scale) {
    if (scale <= 0 || scale == 1) {
        return std::round(value);
    }
    return std::round(value * scale) / scale;
}

inline double floorToScale(double value, double scale) {
    if (scale <= 0 || scale == 1) {
        return std::floor(value);
    }
    return std::floor(value * scale) / scale;
}

} // namespace morphglass::detail::collectionView::geometry
