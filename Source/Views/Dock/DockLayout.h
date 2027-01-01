//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include <algorithm>
#include <cmath>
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

// A number on its way to another, that eases in and out, or only out.
struct Ramp {
    double from = 0;
    double to = 0;
    double duration = 0;
    double start = -1;
    // It only slows down, and is fastest when it starts.
    bool slows = false;

    bool isRunning() const {
        return duration > 0;
    }

    double at(double time) const {
        if (!isRunning() || start < 0) {
            return isRunning() ? from : to;
        }
        const double t = std::clamp((time - start) / duration, 0.0, 1.0);
        return std::lerp(from, to, slows ? 1 - (1 - t) * (1 - t) * (1 - t) : t * t * (3 - 2 * t));
    }

    void set(double value) {
        *this = {value, value};
    }

    void go(double value, double time, double seconds) {
        if (value == to) {
            return;
        }
        *this = {at(time), value, seconds, -1};
    }

    // Starts with the first frame that it is in, and tells whether it goes on.
    bool advance(double time) {
        if (isRunning() && start < 0) {
            start = time;
        } else if (isRunning() && time - start >= duration) {
            set(to);
        }
        return isRunning();
    }
};
} // namespace morphglass::detail::dock
