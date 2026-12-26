//
//  Created by ktiays on 2026/11/14.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Morphglass/Views/View/View.h"
#include <algorithm>
#include <cmath>
#include <optional>

namespace morphglass::detail::pointerInteraction {

inline lightmorph::Point rectCenter(lightmorph::Rect rect) {
    return {rect.origin.x + rect.size.width * 0.5, rect.origin.y + rect.size.height * 0.5};
}

// Half-open containment test: minimum edges are inside, maximum edges outside.
inline bool rectContainsPoint(lightmorph::Rect rect, lightmorph::Point point) {
    return rect.size.width > 0 && rect.size.height > 0 && point.x >= rect.origin.x &&
           point.y >= rect.origin.y && point.x < rect.origin.x + rect.size.width &&
           point.y < rect.origin.y + rect.size.height;
}

inline bool rectIsEmpty(lightmorph::Rect rect) {
    return !(rect.size.width > 0) || !(rect.size.height > 0);
}

// Insets a rectangle symmetrically by dx and dy.
inline lightmorph::Rect insetRect(lightmorph::Rect rect, double dx, double dy) {
    return {rect.origin.x + dx, rect.origin.y + dy, rect.size.width - 2 * dx, rect.size.height - 2 * dy};
}

// Bounding union of two rectangles, returning the other when one is empty.
inline lightmorph::Rect unionRect(lightmorph::Rect a, lightmorph::Rect b) {
    if (rectIsEmpty(a)) {
        return b;
    }
    if (rectIsEmpty(b)) {
        return a;
    }
    const double minX = std::min(a.origin.x, b.origin.x);
    const double minY = std::min(a.origin.y, b.origin.y);
    const double maxX = std::max(a.origin.x + a.size.width, b.origin.x + b.size.width);
    const double maxY = std::max(a.origin.y + a.size.height, b.origin.y + b.size.height);
    return {minX, minY, maxX - minX, maxY - minY};
}

// Returns an exact rectangle of `size` centered on `center`.
inline lightmorph::Rect rectCenteredAboutPoint(lightmorph::Size size, lightmorph::Point center) {
    return {center.x - size.width * 0.5, center.y - size.height * 0.5, size.width, size.height};
}

inline std::optional<lightmorph::Point>
convertPoint(const View &from, lightmorph::Point point, const std::shared_ptr<View> &to) {
    if (!to) {
        return std::nullopt;
    }
    if (to.get() == &from) {
        return point;
    }
    return from.convertPointToView(point, to);
}

// The bounding box of the converted corners.
inline std::optional<lightmorph::Rect>
convertRect(const View &from, lightmorph::Rect rect, const std::shared_ptr<View> &to) {
    if (!to) {
        return std::nullopt;
    }
    if (to.get() == &from) {
        return rect;
    }
    const lightmorph::Point corners[4] = {
        rect.origin,
        {rect.origin.x + rect.size.width, rect.origin.y},
        {rect.origin.x, rect.origin.y + rect.size.height},
        {rect.origin.x + rect.size.width, rect.origin.y + rect.size.height},
    };
    double minX = INFINITY;
    double minY = INFINITY;
    double maxX = -INFINITY;
    double maxY = -INFINITY;
    for (const auto &corner : corners) {
        const auto converted = from.convertPointToView(corner, to);
        if (!converted) {
            return std::nullopt;
        }
        minX = std::min(minX, converted->x);
        minY = std::min(minY, converted->y);
        maxX = std::max(maxX, converted->x);
        maxY = std::max(maxY, converted->y);
    }
    return lightmorph::Rect{minX, minY, maxX - minX, maxY - minY};
}

// The topmost ancestor of `view`: its window, or the root of a detached tree.
inline std::shared_ptr<View> rootView(const View &view) {
    auto current = std::const_pointer_cast<View>(view.shared_from_this());
    while (auto parent = current->superview()) {
        current = parent;
    }
    return current;
}

} // namespace morphglass::detail::pointerInteraction
