//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Path/Path.h"
#include "Path/PathGeometry.h"
#include <vector>

namespace morphglass::detail {
// Measures along a path, to draw only a part of it.
class PathMeasure {
    public:
    explicit PathMeasure(const lightmorph::Path &path);

    // Of every subpath, one after the other.
    double length() const {
        return length_;
    }

    // Adds the part between two distances to a path.
    void append(double from, double to, lightmorph::Path &result) const;

    // Every subpath split in dashes and the gaps between them.
    lightmorph::Path dashed(const std::vector<double> &lengths, double phase) const;

    private:
    struct Piece {
        lightmorph::path::Cubic curve;
        double start;
        double length;
        // The length up to each of the equal steps of the curve's parameter.
        std::vector<double> table;
    };

    struct Subpath {
        double start;
        double end;
    };

    static double parameter(const Piece &piece, double distance);

    std::vector<Piece> pieces_;
    std::vector<Subpath> subpaths_;
    double length_ = 0;
};
} // namespace morphglass::detail
