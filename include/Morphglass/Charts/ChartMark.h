//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Charts/PlottableValue.h"
#include "Morphglass/Views/Canvas/Canvas.h"
#include "Morphglass/Views/ShapeView/ShapeView.h"
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace morphglass {
enum class ChartMarkKind {
    Bar,
    // Those of a series make one line, in the order they are given.
    Line,
    // The region between a line and zero, or between two lines.
    Area,
    Point,
    // A line across the plot, or between a start and an end.
    Rule,
    Rectangle,
    // A part of a pie, or of a donut when it has an inner radius.
    Sector
};

enum class ChartAxisDirection { Horizontal, Vertical };

// A width, a height or a radius.
struct MarkDimension {
    enum class Kind { Automatic, Fixed, Inset, Ratio };

    Kind kind = Kind::Automatic;
    double value = 0;

    MarkDimension() = default;

    MarkDimension(Kind kind, double value) : kind(kind), value(value) {}

    // As many points.
    MarkDimension(double points) : kind(Kind::Fixed), value(points) {}

    static MarkDimension fixed(double points) {
        return {Kind::Fixed, points};
    }

    // What there is, less so many points at each side.
    static MarkDimension inset(double points) {
        return {Kind::Inset, points};
    }

    // A part of what there is, from 0 to 1.
    static MarkDimension ratio(double part) {
        return {Kind::Ratio, part};
    }

    bool operator==(const MarkDimension &) const = default;
};

// What marks at the same place do.
enum class MarkStackingMethod {
    // One on the other, from zero.
    Standard,
    // The same, as parts of their sum.
    Normalized,
    // The same, around the middle.
    Center,
    Unstacked
};

// How a line goes from a value to the next one.
struct InterpolationMethod {
    enum class Kind { Linear, Monotone, CatmullRom, Cardinal, StepStart, StepCenter, StepEnd };

    Kind kind = Kind::Linear;
    double parameter = 0;

    static InterpolationMethod linear() {
        return {};
    }

    // A curve that never goes beyond the values.
    static InterpolationMethod monotone() {
        return {Kind::Monotone, 0};
    }

    static InterpolationMethod catmullRom(double alpha = 0.5) {
        return {Kind::CatmullRom, alpha};
    }

    static InterpolationMethod cardinal(double tension = 0) {
        return {Kind::Cardinal, tension};
    }

    static InterpolationMethod stepStart() {
        return {Kind::StepStart, 0};
    }

    static InterpolationMethod stepCenter() {
        return {Kind::StepCenter, 0};
    }

    static InterpolationMethod stepEnd() {
        return {Kind::StepEnd, 0};
    }

    bool operator==(const InterpolationMethod &) const = default;
};

struct ChartSymbol {
    enum class Shape { Circle, Square, Triangle, Diamond, Pentagon, Plus, Cross, Asterisk };

    Shape shape = Shape::Circle;
    // Its outline, inside of the shape, and not the whole of it.
    std::optional<double> strokeWidth;

    bool operator==(const ChartSymbol &) const = default;
};

enum class AnnotationPosition {
    Automatic,
    Overlay,
    Top,
    Bottom,
    Leading,
    Trailing,
    TopLeading,
    TopTrailing,
    BottomLeading,
    BottomTrailing
};

// What an annotation does when there is no room for it.
enum class AnnotationOverflow {
    Automatic,
    // It moves to stay in the plot, or in the chart.
    FitToPlot,
    FitToChart,
    // The scale makes room for it.
    PadScale,
    // It goes out.
    Disabled
};

struct ChartAnnotation {
    std::shared_ptr<View> content;
    AnnotationPosition position = AnnotationPosition::Automatic;
    // The part of the content that meets the same part of the mark's side: 0 at its start, 1 at its end.
    double alignment = 0.5;
    std::optional<double> spacing;
    AnnotationOverflow overflowX = AnnotationOverflow::Automatic;
    AnnotationOverflow overflowY = AnnotationOverflow::Automatic;
};

// A piece of a chart: a bar, a point, a corner of a line. A chart takes them all in one list, and the marks
// of one kind can lie over those of another.
struct ChartMark {
    using Paint = ShapeView::Paint;

    ChartMarkKind kind = ChartMarkKind::Bar;

    // Where it is. Without one of them, it takes all of that side of the plot.
    PlottableValue x{};
    PlottableValue xStart{};
    PlottableValue xEnd{};
    PlottableValue y{};
    PlottableValue yStart{};
    PlottableValue yEnd{};
    // How much of the pie a sector takes.
    PlottableValue angle{};
    // The line or the area it belongs to, when neither its style nor its symbol tells.
    PlottableValue series{};

    MarkDimension width{};
    MarkDimension height{};
    MarkDimension innerRadius = 0;
    MarkDimension outerRadius{};
    // Between a sector and the next one, half at each.
    double angularInset = 0;

    MarkStackingMethod stacking = MarkStackingMethod::Standard;
    InterpolationMethod interpolation{};
    // A line or an area of a function instead of values: x of the plot to y.
    std::function<double(double)> function;

    // How it looks, the same for all or by a value: each one takes the next of the chart's scale and is in
    // its legend.
    std::optional<Paint> foregroundStyle;
    PlottableValue foregroundStyleBy{};
    std::optional<StrokeStyle> lineStyle;
    PlottableValue lineStyleBy{};
    std::optional<ChartSymbol> symbol;
    PlottableValue symbolBy{};
    // The area of a symbol, in square points.
    std::optional<double> symbolSize;
    PlottableValue symbolSizeBy{};

    // Marks of one place side by side instead of stacked.
    PlottableValue positionBy{};
    std::optional<ChartAxisDirection> positionAxis;
    MarkDimension positionSpan{};

    std::optional<double> cornerRadius;
    // A gradient goes along the plot, and not along each mark.
    bool alignsStyleWithPlot = false;
    double opacity = 1;
    double blur = 0;
    std::optional<GraphicsContext::Shadow> shadow;
    lightmorph::Point offset{0, 0};
    // Those with more go over the others, whatever their order.
    double zIndex = 0;
    std::vector<ChartAnnotation> annotations;

    // What a reader says of it instead of its values.
    std::optional<std::string> accessibilityLabel;
    std::optional<std::string> accessibilityValue;
    bool isAccessibilityHidden = false;

    // Which one it was before a change, to go from there to here. Its place in the list, without one.
    std::string identifier;
};
} // namespace morphglass
