//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Source/Charts/Internal/AxisValues.h"
#include "Source/Charts/Internal/ChartData.h"
#include "Source/Charts/Internal/ChartOptions.h"
#include "Source/Charts/Internal/ChartPlot.h"
#include "Source/Charts/Internal/PositionScale.h"
#include <map>

namespace morphglass::detail {
// Everything a chart shows for its marks at a size, in its own coordinates.
class ChartPlan {
    public:
    struct Placement {
        std::shared_ptr<View> view;
        lightmorph::Rect frame;
    };

    struct Slice {
        double from = 0;
        double to = 0;
    };

    ChartPlan(
        const std::vector<ChartMark> &marks,
        const ChartOptions &options,
        lightmorph::Size size,
        const TraitCollection &traits
    );

    // The part of the chart that the plot shows through.
    lightmorph::Rect viewport;
    // All of the plot, which is larger when it scrolls.
    lightmorph::Rect plot;
    PositionScale x;
    PositionScale y;
    // The axes that stay while the plot scrolls, and what goes with it.
    std::vector<ChartItem> still;
    std::vector<ChartItem> moving;
    std::vector<Placement> annotations;
    std::optional<lightmorph::Rect> legendFrame;
    // The parts of a pie by their values.
    std::vector<Slice> slices;

    // One for each mark that is not hidden from them. Their words are only made when they are asked for,
    // while the marks are there.
    std::vector<AccessibilityElement> elements() const;

    private:
    // Where the element of a mark is.
    struct Spot {
        const ChartMark *mark = nullptr;
        bool isVertical = true;
        lightmorph::Rect frame;
    };

    // A value of an axis with what it draws there.
    struct Mark {
        Plottable value;
        AxisMark content;
        // Where the lines and the label go when they are in the middle of the value and the next.
        double position = 0;
        double middle = 0;
        // The sides of a category.
        double start = 0;
        double end = 0;
        AttributedString text;
        lightmorph::Size size;
    };

    struct Group {
        bool isVertical = false;
        // At the trailing side, or below.
        bool isAtEnd = true;
        // Its lines go on between its labels.
        bool extendsTicks = false;
        // Its labels are in the plot, at the top of their rows.
        bool isInRows = false;
        // Its labels go after their lines, and not around them.
        bool startsLabels = false;
        AxisMarkPreset preset = AxisMarkPreset::Automatic;
        std::vector<Mark> marks;
        // How much of the chart its labels and ticks take.
        double extent = 0;
    };

    struct Axis {
        const ChartScale *scale = nullptr;
        const std::optional<std::vector<AxisMarks>> *marks = nullptr;
        std::vector<Group> groups;
    };

    // The words at a side of the chart, that wait for the plot to be in its place.
    struct Title {
        ChartItem item;
        AnnotationPosition side = AnnotationPosition::Bottom;
        double alignment = 0;
        double length = 0;
        // Along the plot, and not along all of the chart.
        bool isAlongPlot = true;
        // How far those below go under the labels.
        double depth = 0;
    };

    // The values that the legend tells apart, and by what: a style, a symbol or a line.
    struct LegendGroup {
        std::vector<Plottable> values;
        bool hasStyles = false;
        bool hasSymbols = false;
        bool hasLines = false;
    };

    // A drawing of the legend with its words, from its corner.
    struct LegendEntry {
        std::vector<ChartItem> items;
        lightmorph::Size size;
    };

    PositionScale makeScale(const Axis &axis, bool isVertical, double length) const;

    AxisStride stride(const AxisMarkValues &values, const PositionScale &scale, bool isVertical) const;

    void makeGroups(Axis &axis, const PositionScale &scale, bool isVertical);

    void placeGroups(Axis &axis, const PositionScale &scale);

    void drawAxis(
        const Axis &axis, bool isVertical, std::vector<ChartItem> &lines, std::vector<ChartItem> &labels
    );

    // Lets the values go up for what is written over the marks.
    void makeRoom(double height);

    void drawMarks();

    // Take their room from the chart's.
    void makeLegend(lightmorph::Rect &room);

    void placeLegend();

    void makeTitles(const std::vector<ChartAxisLabel> &labels, bool isVertical, lightmorph::Rect &room);

    void placeTitles(const lightmorph::Rect &room, double extentBelow);

    std::vector<LegendGroup> legendGroups() const;

    std::vector<LegendEntry> legendEntries() const;

    std::vector<lightmorph::Color> scaleColors() const;

    // The line or the area of a function, in as many parts as the function has.
    void drawFunction(
        const ChartPiece &piece, const ChartItem &look, std::vector<std::pair<double, ChartItem>> &items
    );

    void annotate(const ChartMark &mark, lightmorph::Rect rect);

    ChartMark::Paint paint(const ChartMark &mark) const;

    ChartSymbol symbol(const ChartMark &mark) const;

    StrokeStyle line(const ChartMark &mark, double width) const;

    double symbolArea(const ChartMark &mark) const;

    // For a value among those that change the size.
    double sizedArea(double value) const;

    double symbolRadius(const ChartMark &mark) const;

    // From where to where a piece goes across its values.
    std::pair<double, double> band(const ChartPiece &piece, bool isHorizontal, MarkDimension size) const;

    AttributedString words(std::string text, const std::optional<Color> &color = {}) const;

    const ChartOptions &options_;
    const TraitCollection &traits_;
    lightmorph::Size size_;
    std::vector<ChartPiece> pieces_;
    std::vector<Plottable> styles_;
    std::vector<Plottable> symbols_;
    std::vector<Plottable> lines_;
    std::vector<Title> titles_;
    std::vector<Spot> spots_;
    std::vector<ChartItem> legendItems_;
    // The symbols that tell values apart are those of a line.
    bool symbolsAreOfLines_ = false;
    // What the names of rows take from the marks in them.
    double rowLabel_ = 0;
    // The value that the scale goes up to for the annotations.
    std::optional<double> roomAbove_;
    std::optional<std::pair<double, double>> styleAmounts_;
    std::optional<std::pair<double, double>> sizeAmounts_;
};
} // namespace morphglass::detail
