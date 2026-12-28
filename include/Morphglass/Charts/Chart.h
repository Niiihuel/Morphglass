//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Charts/ChartAxis.h"
#include "Morphglass/Charts/ChartMark.h"
#include "Morphglass/Views/View/View.h"
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace morphglass {
class HoverGestureRecognizer;
class LongPressGestureRecognizer;
class PanGestureRecognizer;

namespace detail {
class ChartPlan;
struct ChartOptions;
} // namespace detail

struct ChartAxisLabel {
    std::string text;
    AnnotationPosition position = AnnotationPosition::Automatic;
    // From 0 at the start of its side to 1 at the end.
    std::optional<double> alignment;
    std::optional<double> spacing;
};

struct ChartLegend {
    bool isHidden = false;
    AnnotationPosition position = AnnotationPosition::Automatic;
    // From 0 to 1 along its side, or in both ways for one that goes over the plot.
    std::optional<lightmorph::Point> alignment;
    std::optional<double> spacing;
    // Instead of the one the chart makes.
    std::shared_ptr<View> content;
};

struct ChartPlotStyle {
    std::optional<ShapeView::Paint> background;
    std::optional<Color> borderColor;
    double borderWidth = 1;
};

// Draws marks in a plot with the axes, the scales and the legend that their values ask for. Setting the marks
// inside of View::animate moves each one from where it was: the axes, the bars, the corners of a line. The
// symbols of a line are filled with the background color of the chart, or that of the system without one.
class Chart : public View {
    public:
    using Paint = ShapeView::Paint;

    static std::shared_ptr<Chart> create(std::vector<ChartMark> marks = {});

    ~Chart() override;

    const std::vector<ChartMark> &marks() const {
        return marks_;
    }

    void setMarks(std::vector<ChartMark> marks);

    // MARK: Scales

    void setXScale(ChartScale scale);

    void setYScale(ChartScale scale);

    // The style of each value of ChartMark::foregroundStyleBy. The first of `styles` goes to the first value
    // of `domain`, or to the first one there is without a domain. Two colors or more go over a domain of
    // numbers.
    void setForegroundStyleScale(std::vector<Paint> styles, std::vector<Plottable> domain = {});

    void setSymbolScale(std::vector<ChartSymbol> symbols, std::vector<Plottable> domain = {});

    void setLineStyleScale(std::vector<StrokeStyle> styles, std::vector<Plottable> domain = {});

    // The areas of the symbols of the smallest and of the largest value.
    void setSymbolSizeScale(double smallest, double largest);

    // MARK: Axes and legend

    // The groups of marks of an axis. An empty list hides it, and none lets the chart choose.
    void setXAxis(std::optional<std::vector<AxisMarks>> marks);

    void setYAxis(std::optional<std::vector<AxisMarks>> marks);

    void setXAxisLabels(std::vector<ChartAxisLabel> labels);

    void setYAxisLabels(std::vector<ChartAxisLabel> labels);

    void setLegend(ChartLegend legend);

    void setPlotStyle(ChartPlotStyle style);

    // MARK: Selection

    // Tells the value under a finger that stays on the plot and then moves, or under the pointer, and an
    // empty one when it leaves.
    void setXSelectionHandler(std::function<void(const Plottable &)> handler);

    void setYSelectionHandler(std::function<void(const Plottable &)> handler);

    // The same between two fingers, or as the pointer drags. Empty values clear it.
    void setXRangeSelectionHandler(std::function<void(const Plottable &, const Plottable &)> handler);

    // The value along the turn of a pie, from zero to the sum of its sectors.
    void setAngleSelectionHandler(std::function<void(std::optional<double>)> handler);

    // MARK: Scrolling

    // A chart that scrolls shows a part of its domain, as long as `visible`: in numbers, in seconds or in
    // categories. None shows all of it.
    void setXVisibleDomain(std::optional<double> visible);

    void setYVisibleDomain(std::optional<double> visible);

    // The value at the leading edge, or at the top.
    void setXScrollPosition(const Plottable &value, bool animated = false);

    Plottable xScrollPosition() const;

    void setScrollPositionHandler(std::function<void(const Plottable &)> handler);

    // Where it stops: at a multiple of `unit`, or at the start of a unit of the calendar.
    void setXScrollAlignment(std::optional<double> unit);

    void setXScrollAlignment(CalendarUnit unit);

    // MARK: Places

    // Where the plot is, without the axes. It is wider than the chart when it scrolls.
    lightmorph::Rect plotFrame() const;

    // The place of a value in the plot, or nullopt when its axis does not have it.
    std::optional<double> positionForX(const Plottable &value) const;

    std::optional<double> positionForY(const Plottable &value) const;

    // From where to where a category or a unit goes, and twice the same place for a number.
    std::optional<std::pair<double, double>> rangeForX(const Plottable &value) const;

    std::optional<std::pair<double, double>> rangeForY(const Plottable &value) const;

    Plottable valueAtX(double position) const;

    Plottable valueAtY(double position) const;

    // The first and the last value of an axis, or its categories.
    std::vector<Plottable> xDomain() const;

    std::vector<Plottable> yDomain() const;

    std::vector<AccessibilityElement> accessibilityElements() const override;

    protected:
    Chart();

    void layoutSubviews() override;

    void traitCollectionDidChange(const TraitCollection &previous) override;

    private:
    struct State;

    template <typename Value> void change(Value detail::ChartOptions::*option, Value value);

    void setNeedsPlan();

    void makePlan();

    void placeScroll();

    // Listens to the fingers and to the pointer once somebody asks for a selection.
    void addGestures();

    void pointerMoved(HoverGestureRecognizer &hover);

    void fingerMoved(LongPressGestureRecognizer &press);

    void fingersMoved(LongPressGestureRecognizer &press);

    void pointerDragged(PanGestureRecognizer &drag);

    // Tells the values at a place of the plot, or that there are none.
    void select(std::optional<lightmorph::Point> place);

    void selectRange(std::optional<std::pair<double, double>> places);

    // Where a scroll that would end at a place ends.
    lightmorph::Point aligned(lightmorph::Point target) const;

    const detail::ChartPlan &plan() const;

    std::vector<ChartMark> marks_;
    std::unique_ptr<State> state_;
};
} // namespace morphglass
