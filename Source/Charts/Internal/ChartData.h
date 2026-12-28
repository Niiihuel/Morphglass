//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Charts/ChartMark.h"
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace morphglass::detail {
// A side of a mark in its scale: a category, or from one number to another.
struct ChartSide {
    std::optional<std::string> category;
    std::optional<std::pair<double, double>> amounts;
    bool areMoments = false;
    bool areWhole = false;
    // A whole hour, day or month, and not a point of the scale.
    bool isUnit = false;

    bool empty() const {
        return !category && !amounts;
    }

    bool operator==(const ChartSide &) const = default;
};

// A mark where its values and the others put it.
struct ChartPiece {
    const ChartMark *mark = nullptr;
    // Its place in the list.
    size_t index = 0;
    ChartSide x;
    ChartSide y;
    // Whether its values go up, as those of columns, and not to a side.
    bool isVertical = true;
    // The line or the area it is a corner of.
    std::string series;
    // Its turn among those side by side.
    size_t position = 0;
    size_t positions = 1;
    // Which ends of its values are round: those of a stack only where it ends.
    bool roundsStart = false;
    bool roundsEnd = true;
};

ChartSide side(const PlottableValue &value, const PlottableValue &start, const PlottableValue &end);

// The marks in place, with the bars and the areas of one place stacked.
std::vector<ChartPiece> chartPieces(const std::vector<ChartMark> &marks);

// The different values of a mark's property, in the order they appear.
std::vector<Plottable>
differentValues(const std::vector<ChartMark> &marks, PlottableValue ChartMark::*property);
} // namespace morphglass::detail
