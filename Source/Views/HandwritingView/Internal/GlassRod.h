//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Path/Path.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace morphglass::detail::handwriting {
// Where a pen goes, in small even steps.
struct PenPoint {
    double x = 0;
    double y = 0;
    // Where it is heading, as a unit vector.
    double headingX = 1;
    double headingY = 0;
    // How far it has gone.
    double along = 0;
    // Its first point after it was lifted.
    bool isStart = false;
    // It turns here at once.
    bool isCorner = false;
};

std::vector<PenPoint> penPoints(const lightmorph::Path &path, double step);

// Draws a line as a round rod of glass that goes over itself, up to where the pen is: how each pixel bends
// what lies behind, and the light on it.
class GlassRod {
    public:
    // In pixels. The rod is `radius` thick to each side, and its shadow goes further. A clear one reflects
    // the light as a window does, and a milky one as wax.
    GlassRod(size_t width, size_t height, double radius, bool isClear);

    // How far a rod reaches from its line.
    static double reach(double radius);

    // The farthest a point of the rod sees, in radii. The map holds from 0 to 1 what goes from minus this to
    // this.
    static constexpr double bend = 2.8;

    // Goes on along the points, in pixels, to a distance. Only what it draws changes.
    void draw(const std::vector<PenPoint> &points, double distance);

    // Keeps only what it has drawn: it cannot go on.
    void finish();

    size_t width() const {
        return width_;
    }

    size_t height() const {
        return height_;
    }

    // The pixels it has drawn on: left, top, right and bottom.
    const std::array<size_t, 4> &written() const {
        return written_;
    }

    // Red and green are where to look, blue how much of the pixel the rod covers.
    const std::vector<uint8_t> &map() const {
        return map_;
    }

    const std::vector<uint8_t> &light() const {
        return light_;
    }

    private:
    // The nearest point of the line that the pen passed last by a pixel.
    struct Sample {
        float distance = -1;
        float normalX = 0;
        float normalY = 0;
        float along = 0;
    };

    struct Shade {
        std::array<float, 3> map{0.5f, 0.5f, 0};
        // Premultiplied.
        std::array<float, 3> color{};
        float alpha = 0;
    };

    void drawPart(const PenPoint &from, const PenPoint &to, bool continues);

    void drawEnd(const PenPoint &point);

    // Whether a line it drew long ago goes on from here in the same direction, and so hides its end.
    bool goesOver(const PenPoint &point) const;

    void take(size_t x, size_t y, const Sample &sample);

    Shade shade(const Sample &sample, const Shade &under) const;

    void refresh();

    size_t width_;
    size_t height_;
    double radius_;
    bool isClear_;
    size_t next_ = 0;
    std::vector<Sample> samples_;
    // What the pen had drawn at a pixel before it passed again.
    std::vector<Shade> under_;
    std::vector<uint8_t> map_;
    std::vector<uint8_t> light_;
    std::array<size_t, 4> written_;
    // Since the last time.
    std::array<size_t, 4> changed_{};
};
} // namespace morphglass::detail::handwriting
