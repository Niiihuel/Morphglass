//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Charts/PlottableValue.h"
#include "Morphglass/Colors/Color.h"
#include "Morphglass/Text/Font/Font.h"
#include "Morphglass/Views/ShapeView/ShapeView.h"
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace morphglass {
// How the values of a chart go to places in its plot.
struct ChartScale {
    enum class Type {
        Automatic,
        Linear,
        SquareRoot,
        Power,
        Logarithmic,
        SymmetricLogarithmic,
        Date,
        Category
    };

    // The first and the last value, or every category in order. The values of the marks give it when empty.
    std::vector<Plottable> domain;
    Type type = Type::Automatic;
    // The exponent of Power, or the slope at zero of SymmetricLogarithmic.
    double parameter = 1;
    // Whether a domain that the values give goes on to zero. It does unless said, but for dates.
    std::optional<bool> includesZero;
    bool isReversed = false;
    // Between the ends of the plot and those of the domain.
    double startPadding = 0;
    double endPadding = 0;
};

// Which values an axis marks.
struct AxisMarkValues {
    // About as many as asked for, at round numbers. The size of the chart does not change them.
    std::optional<int> desiredCount;
    std::optional<double> minimumStride;
    // Every so many of a number or of a unit.
    std::optional<double> stride;
    std::optional<CalendarUnit> unit;
    // The domain ends at a mark, when nobody gives the domain.
    std::optional<bool> roundsLowerBound;
    std::optional<bool> roundsUpperBound;
    // These, and no others.
    std::optional<std::vector<Plottable>> values;

    static AxisMarkValues automatic(std::optional<int> desiredCount = {}) {
        return {.desiredCount = desiredCount};
    }

    static AxisMarkValues every(double stride) {
        return {.stride = stride};
    }

    static AxisMarkValues every(CalendarUnit unit, int count = 1) {
        return {.stride = static_cast<double>(count), .unit = unit};
    }

    static AxisMarkValues exactly(std::vector<Plottable> values) {
        return {.values = std::move(values)};
    }
};

// One of the values an axis marks.
struct AxisValue {
    Plottable value;
    size_t index = 0;
    size_t count = 0;
};

// A line across the plot.
struct AxisGridLine {
    // In the middle between this value and the next one.
    std::optional<bool> isCentered;
    std::optional<StrokeStyle> stroke;
    std::optional<Color> color;
};

// A short line between the plot and the label.
struct AxisTick {
    enum class Length {
        Automatic,
        Fixed,
        // Along the label, or along the longest of them, and `length` more.
        Label,
        LongestLabel
    };

    std::optional<bool> isCentered;
    Length lengthKind = Length::Automatic;
    double length = 0;
    std::optional<StrokeStyle> stroke;
    std::optional<Color> color;
};

struct AxisValueLabel {
    enum class Orientation {
        Horizontal,
        // Read from top to bottom.
        Vertical,
        // Read from bottom to top.
        VerticalReversed
    };

    enum class CollisionResolution {
        Automatic,
        // A label that would lie on another does not show.
        Greedy,
        // It ends where its room does.
        Truncate,
        Disabled
    };

    // The value written in the application's language, without one.
    std::optional<std::string> text;
    std::optional<bool> isCentered;
    Orientation orientation = Orientation::Horizontal;
    CollisionResolution collisionResolution = CollisionResolution::Automatic;
    std::optional<double> horizontalSpacing;
    std::optional<double> verticalSpacing;
    std::optional<Font> font;
    std::optional<Color> color;
};

// What an axis draws at a value.
struct AxisMark {
    std::optional<AxisGridLine> gridLine;
    std::optional<AxisTick> tick;
    std::optional<AxisValueLabel> label;
};

enum class AxisMarkPreset {
    Automatic,
    // The first and the last label stay within the plot.
    Aligned,
    // The lines go on beyond the plot, up to the end of the labels.
    Extended,
    // The labels are inside of the plot.
    Inset
};

enum class AxisMarkPosition { Automatic, Leading, Trailing, Top, Bottom };

// A group of marks of an axis. An axis can have several: lines at each value, and labels at every other one.
struct AxisMarks {
    AxisMarkValues values{};
    AxisMarkPosition position = AxisMarkPosition::Automatic;
    AxisMarkPreset preset = AxisMarkPreset::Automatic;
    // What it draws at each value: what a chart does by itself, without one.
    std::function<AxisMark(const AxisValue &)> content;
};
} // namespace morphglass
