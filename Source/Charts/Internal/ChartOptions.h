//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Charts/Chart.h"

namespace morphglass::detail {
// What an application says of a chart, besides its marks.
struct ChartOptions {
    ChartScale xScale;
    ChartScale yScale;
    std::vector<Chart::Paint> styles;
    std::vector<Plottable> styleDomain;
    std::vector<ChartSymbol> symbols;
    std::vector<Plottable> symbolDomain;
    std::vector<StrokeStyle> lines;
    std::vector<Plottable> lineDomain;
    std::optional<std::pair<double, double>> symbolSizes;
    std::optional<std::vector<AxisMarks>> xAxis;
    std::optional<std::vector<AxisMarks>> yAxis;
    std::vector<ChartAxisLabel> xLabels;
    std::vector<ChartAxisLabel> yLabels;
    ChartLegend legend;
    ChartPlotStyle plotStyle;
    // Inside of the symbols that are outlines.
    Color background = Color::systemBackground();
    std::optional<double> visibleX;
    std::optional<double> visibleY;
};
} // namespace morphglass::detail
