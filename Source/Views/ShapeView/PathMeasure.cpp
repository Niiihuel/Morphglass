//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Views/ShapeView/PathMeasure.h"
#include <algorithm>
#include <cmath>
#include <numeric>

namespace morphglass::detail {
namespace {
constexpr int steps = 24;
}

PathMeasure::PathMeasure(const lightmorph::Path &path) {
    for (const auto &subpath : lightmorph::path::subpathsOf(path.data())) {
        const double start = length_;
        for (const auto &curve : subpath.segments) {
            Piece piece{curve, length_, 0, {0}};
            auto previous = curve.p[0];
            for (int step = 1; step <= steps; ++step) {
                const auto point = curve.at(static_cast<double>(step) / steps);
                piece.length += (point - previous).length();
                piece.table.push_back(piece.length);
                previous = point;
            }
            length_ += piece.length;
            pieces_.push_back(std::move(piece));
        }
        if (length_ > start) {
            subpaths_.push_back({start, length_});
        }
    }
}

double PathMeasure::parameter(const Piece &piece, double distance) {
    const auto next = std::upper_bound(piece.table.begin(), piece.table.end(), distance);
    if (next == piece.table.end()) {
        return 1;
    }
    const auto index = static_cast<double>(next - piece.table.begin());
    const double before = *(next - 1);
    return (index - 1 + (distance - before) / (*next - before)) / steps;
}

void PathMeasure::append(double from, double to, lightmorph::Path &result) const {
    std::optional<lightmorph::path::Vec2> last;
    for (const auto &piece : pieces_) {
        const double start = std::max(0.0, from - piece.start);
        const double end = std::min(piece.length, to - piece.start);
        if (end <= start) {
            continue;
        }
        auto curve = piece.curve;
        const double first = parameter(piece, start);
        const double second = parameter(piece, end);
        lightmorph::path::Cubic rest;
        lightmorph::path::Cubic ignored;
        if (second < 1) {
            curve.split(second, rest, ignored);
            curve = rest;
        }
        if (first > 0 && second > 0) {
            curve.split(first / second, ignored, rest);
            curve = rest;
        }
        if (!last || (*last - curve.p[0]).length() > 1e-6) {
            result.moveToPoint(curve.p[0]);
        }
        result.addCurveToPoint(curve.p[3], curve.p[1], curve.p[2]);
        last = curve.p[3];
    }
}

lightmorph::Path PathMeasure::dashed(const std::vector<double> &lengths, double phase) const {
    lightmorph::Path result;
    const double pattern = std::accumulate(lengths.begin(), lengths.end(), 0.0);
    // An odd count goes on with dashes and gaps exchanged.
    const double period = lengths.size() % 2 == 0 ? pattern : 2 * pattern;
    // shortcut: a dash per half point at most, for a pattern too small to be seen.
    if (!(pattern >= 0.5)) {
        append(0, length_, result);
        return result;
    }
    for (const auto &subpath : subpaths_) {
        double position = subpath.start - (phase - std::floor(phase / period) * period);
        for (size_t index = 0; position < subpath.end; ++index) {
            const double next = position + lengths[index % lengths.size()];
            if (index % 2 == 0 && next > subpath.start) {
                append(std::max(position, subpath.start), std::min(next, subpath.end), result);
            }
            position = next;
        }
    }
    return result;
}
} // namespace morphglass::detail
