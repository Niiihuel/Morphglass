//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include <optional>

// Measured on macOS 27.
namespace morphglass::detail::dock {
// Between the glass and the edge of the screen.
inline constexpr double edgeGap = 5;
// What a separator takes, in the places of an item.
inline constexpr double separatorPlaces = 0.45;
// How far the pointer makes items larger, in places.
inline constexpr double reach = 3;

// What depends on the side of the pictures.
struct Metrics {
    double size = 0;
    // What an item takes along the Dock besides its picture.
    double spacing = 0;
    // What the glass has across it besides the place of an item.
    double across = 0;
    // Of the glass, before the first item and after the last one.
    double padding = 0;
    double cornerRadius = 0;

    double place() const {
        return size + spacing;
    }

    double thickness() const {
        return place() + across;
    }
};

Metrics metricsFor(double size);

// The side of pictures that take `places` within a length, no larger than `size`.
double fittingSize(double size, double places, double length);

struct Span {
    double start = 0;
    double length = 0;

    double end() const {
        return start + length;
    }

    double middle() const {
        return start + length / 2;
    }

    bool operator==(const Span &) const = default;
};

struct Magnification {
    // Along the Dock, where its items are at rest.
    double pointer = 0;
    // The side of the picture under the pointer.
    double size = 0;
    // From none, at 0, to all of it.
    double amount = 1;
};

// Where a point of the Dock at rest goes. An item in the middle of the pointer is as large as it is asked
// for.
double magnified(double position, const Metrics &metrics, const std::optional<Magnification> &magnification);

Span magnified(const Span &span, const Metrics &metrics, const std::optional<Magnification> &magnification);
} // namespace morphglass::detail::dock
