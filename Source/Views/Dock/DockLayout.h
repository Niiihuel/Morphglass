//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include <optional>
#include <vector>

namespace morphglass::detail::dock {
// Measured on macOS 27. What an item takes along the Dock besides its picture.
inline constexpr double itemSpacing = 4;
// What a separator takes, in the places of an item.
inline constexpr double separatorPlaces = 0.45;
// How far the pointer makes items larger, in places.
inline constexpr double reach = 3;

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
double magnified(double position, double size, const Magnification &magnification);

// Items one after the other from `start`. `places` is what each one takes, 1 for a picture, less while it
// comes or goes.
std::vector<Span> spans(
    const std::vector<double> &places,
    double start,
    double size,
    const std::optional<Magnification> &magnification = std::nullopt
);
} // namespace morphglass::detail::dock
