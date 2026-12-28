//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Charts/ChartMark.h"
#include "Morphglass/Views/Canvas/Canvas.h"
#include <array>
#include <functional>
#include <span>
#include <string>
#include <vector>

namespace morphglass::detail {
// One drawing of a chart, in the coordinates of its view.
struct ChartItem {
    // What its numbers are.
    enum class Kind {
        // Its rectangle and the radius of its corners.
        Box,
        // The place of each corner.
        Line,
        // The place of each corner at one side, and the one across from it.
        Area,
        // Its center and its area.
        Symbol,
        // Its center, its two radii, its two angles from the top, half of its inset and the radius of its
        // corners.
        Sector,
        // Where its anchor goes.
        Text
    };

    Kind kind = Kind::Box;
    // Which one it is, before a change and after it.
    std::string key;
    std::vector<double> numbers;
    // The same for each corner of a line or an area.
    std::vector<std::string> corners;
    ChartMark::Paint paint = Color::label();
    double opacity = 1;
    // It draws the outline, and not what is inside.
    std::optional<StrokeStyle> stroke;
    InterpolationMethod interpolation;
    ChartSymbol symbol;
    // Which corners of a box are round, in the order of their radii.
    std::array<bool, 4> rounds{true, true, true, true};
    AttributedString text;
    // What it does not take more than, without one it takes what it needs.
    std::optional<lightmorph::Size> room;
    lightmorph::Point anchor{0.5, 0.5};
    // A quarter of a turn, for the labels that go up or down.
    double rotation = 0;
    // What a gradient goes along, instead of the drawing itself.
    std::optional<lightmorph::Rect> gradientBox;
    // What it does not go out of.
    std::optional<lightmorph::Rect> clip;
    double blur = 0;
    std::optional<GraphicsContext::Shadow> shadow;
    // The value of an axis it is at, and whether that axis goes up.
    Plottable axisValue;
    bool isVertical = false;
};

// Draws the items of a chart. Inside of an animation each one goes from where it was: those that were not
// there appear in their place, and those that are not there any more disappear in theirs.
class ChartPlot final : public View {
    public:
    static std::shared_ptr<ChartPlot> create();

    // `travel` is how far the place of an axis's value is from where it was. The lines and the labels of the
    // axes go along with their scale, also those that come and those that leave.
    void show(std::vector<ChartItem> items, const std::function<double(const ChartItem &)> &travel = {});

    // Those of the last change, where they go.
    const std::vector<ChartItem> &items() const {
        return items_;
    }

    // Those of every item as they are drawn now: its own, its opacity and its color.
    using View::animatableData;

    protected:
    void layoutSubviews() override;

    void animatableDataDidChange() override;

    private:
    ChartPlot() = default;

    void draw(GraphicsContext &context) const;

    static void draw(GraphicsContext &context, const ChartItem &item, std::span<const double> data);

    // A box with its corners as they fit in it, or the box around a circle.
    struct RoundBox {
        lightmorph::Rect rect;
        lightmorph::CornerRadii radii;
        lightmorph::CornerCurve curve = lightmorph::CornerCurve::Continuous;
    };

    // Nothing for the shapes that need a path.
    static std::optional<RoundBox> roundBox(const ChartItem &item, std::span<const double> numbers);

    // Which boxes share a side with another one. Drawn on their own, what is behind would show there.
    static std::vector<bool> joined(const std::vector<RoundBox> &boxes);

    // What an item draws, unless it is a text.
    static lightmorph::Path shape(const ChartItem &item, std::span<const double> numbers);

    // How many numbers of the animation are of an item.
    static size_t count(const ChartItem &item);

    void append(std::vector<double> &data, const ChartItem &item, bool isShown) const;

    std::vector<ChartItem> items_;
    std::shared_ptr<Canvas> canvas_;
};

// The outline of a symbol of this area around a point.
lightmorph::Path
symbolPath(ChartSymbol::Shape shape, lightmorph::Point center, double area, double inset = 0);

// A part of a donut, or of a pie without an inner radius. The angles go clockwise from the top.
lightmorph::Path sectorPath(
    lightmorph::Point center,
    double inner,
    double outer,
    double start,
    double end,
    double inset,
    double cornerRadius
);
} // namespace morphglass::detail
