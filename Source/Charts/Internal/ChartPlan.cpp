//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Charts/Internal/ChartPlan.h"
#include "Morphglass/Text/StringLayout/StringLayout.h"
#include "Source/Colors/Internal/GradientDrawing.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numbers>
#include <numeric>

namespace morphglass::detail {
namespace {
// Measured from Swift Charts in iOS 27.
constexpr double labelSize = 11;
constexpr double labelSpacing = 4;
// How far a label goes out of the plot before it is better without it, and the least it keeps when it is cut.
constexpr double labelOverflow = 8;
constexpr double leastLabel = 12;
constexpr double gridWidth = 0.5;
constexpr double legendSpacing = 4;
constexpr double legendSymbol = 8;
constexpr double legendTextSpacing = 5;
constexpr double legendItemSpacing = 8;
constexpr double barRatio = 0.7;
constexpr double barRadius = 2;
constexpr double lineWidth = 2;
constexpr double ruleWidth = 2;
// Eight points across.
constexpr double pointArea = 16 * std::numbers::pi;
// Of the largest value.
constexpr double largestArea = 1200;
constexpr double annotationSpacing = 4;
constexpr double titleSpacing = 8;
constexpr double legendMargin = 8;
constexpr lightmorph::Size scaleBar{120, 12};
constexpr double scaleTop = 4;
constexpr double scaleTick = 4;
constexpr double scaleTextSpacing = 2;
constexpr double legendLine = 16;

std::vector<Color> palette() {
    return {
        Color::systemBlue(),
        Color::systemGreen(),
        Color::systemOrange(),
        Color::systemPurple(),
        Color::systemRed(),
        Color::systemTeal(),
        Color::systemYellow()
    };
}

constexpr std::array pointShapes{
    ChartSymbol::Shape::Circle,
    ChartSymbol::Shape::Cross,
    ChartSymbol::Shape::Triangle,
    ChartSymbol::Shape::Plus,
    ChartSymbol::Shape::Square,
    ChartSymbol::Shape::Asterisk,
    ChartSymbol::Shape::Diamond
};

// Those of a line are outlines.
constexpr std::array lineShapes{
    ChartSymbol::Shape::Circle,
    ChartSymbol::Shape::Square,
    ChartSymbol::Shape::Triangle,
    ChartSymbol::Shape::Diamond,
    ChartSymbol::Shape::Pentagon
};

// As a screen with three pixels in a point rounds it.
lightmorph::Size textSize(const AttributedString &text, const TraitCollection &traits) {
    const auto layout = StringLayout::create(text, traits);
    const auto size = layout ? layout->size() : lightmorph::Size{};
    return {std::ceil(size.width * 3 - 1e-6) / 3, std::ceil(size.height * 3 - 1e-6) / 3};
}

std::string text(const Plottable &value) {
    if (const auto *name = value.category()) {
        return *name;
    }
    if (const auto *moment = value.moment()) {
        return CalendarLocale::current().mediumDate(
            CalendarDay(std::chrono::floor<std::chrono::days>(*moment))
        );
    }
    const auto number = amount(value).value_or(0);
    return numberText(number, std::abs(number - std::round(number)) < 1e-9 ? 1 : 0.01);
}

// The values of a scale of styles: those it was given, and then the ones that appear.
std::vector<Plottable> joined(std::vector<Plottable> domain, const std::vector<Plottable> &values) {
    for (const auto &value : values) {
        if (std::ranges::find(domain, value) == domain.end()) {
            domain.push_back(value);
        }
    }
    return domain;
}

std::optional<std::pair<double, double>> ends(const std::vector<Plottable> &values) {
    std::optional<std::pair<double, double>> result;
    for (const auto &value : values) {
        if (const auto number = amount(value)) {
            result = result ? std::pair(std::min(result->first, *number), std::max(result->second, *number))
                            : std::pair(*number, *number);
        }
    }
    return result;
}

// A function at each point of the plot that its domain has.
std::vector<std::pair<double, double>>
functionPlaces(const ChartMark &mark, const PositionScale &scale, double length) {
    const double least = amount(mark.xStart.value).value_or(-std::numeric_limits<double>::infinity());
    const double most = amount(mark.xEnd.value).value_or(std::numeric_limits<double>::infinity());
    std::vector<std::pair<double, double>> result;
    for (double place = 0; place <= length; ++place) {
        const auto value = amount(scale.value(place));
        if (value && *value >= least && *value <= most) {
            result.emplace_back(place, mark.function(*value));
        }
    }
    return result;
}

size_t place(const std::vector<Plottable> &values, const Plottable &value) {
    return static_cast<size_t>(std::ranges::find(values, value) - values.begin());
}

ChartItem moved(ChartItem item, double x, double y) {
    // A symbol, a box and a text have their place first.
    const size_t places = item.kind == ChartItem::Kind::Line ? item.numbers.size() : 2;
    for (size_t index = 0; index < places; ++index) {
        item.numbers[index] += index % 2 == 0 ? x : y;
    }
    return item;
}
} // namespace

AttributedString ChartPlan::words(std::string text, const std::optional<Color> &color) const {
    return AttributedString(
        std::move(text),
        {.font = Font::systemFont(labelSize), .foregroundColor = color.value_or(Color::secondaryLabel())}
    );
}

ChartPlan::ChartPlan(
    const std::vector<ChartMark> &marks,
    const ChartOptions &options,
    lightmorph::Size size,
    const TraitCollection &traits
)
    : options_(options), traits_(traits), size_(size), pieces_(chartPieces(marks)) {
    styles_ = joined(options.styleDomain, differentValues(marks, &ChartMark::foregroundStyleBy));
    symbols_ = joined(options.symbolDomain, differentValues(marks, &ChartMark::symbolBy));
    lines_ = joined(options.lineDomain, differentValues(marks, &ChartMark::lineStyleBy));
    const auto marked = std::ranges::find_if(marks, [](const auto &mark) { return bool(mark.symbolBy); });
    symbolsAreOfLines_ = marked != marks.end() && marked->kind == ChartMarkKind::Line;
    if (std::ranges::none_of(styles_, [](const auto &value) { return value.category(); })) {
        styleAmounts_ = ends(styles_);
    }
    if (const auto sizes = ends(differentValues(marks, &ChartMark::symbolSizeBy))) {
        sizeAmounts_ = {std::min(0.0, sizes->first), std::max(0.0, sizes->second)};
    }

    lightmorph::Rect room{0, 0, size.width, size.height};
    makeLegend(room);
    makeTitles(options.xLabels, false, room);
    makeTitles(options.yLabels, true, room);
    Axis horizontal{&options.xScale, &options.xAxis, {}};
    Axis vertical{&options.yScale, &options.yAxis, {}};
    // The labels of each axis take from the length of the other. Those below are as tall whatever they say.
    x = makeScale(horizontal, false, room.size.width);
    makeGroups(horizontal, x, false);
    const auto extent = [](const Axis &axis, bool atEnd) {
        double most = 0;
        for (const auto &group : axis.groups) {
            if (group.isAtEnd == atEnd) {
                most = std::max(most, group.extent);
            }
        }
        return most;
    };
    // An axis leaves the plot in whole points.
    const auto placed = [&](const Axis &axis, double from, double length) {
        const double before = extent(axis, false);
        const double after = extent(axis, true);
        if (before == 0 && after == 0 && from == std::round(from)) {
            return std::pair(from, std::max(1.0, length));
        }
        const double start = std::ceil(from + before - 1e-6);
        return std::pair(start, std::max(1.0, std::floor(from + length - std::ceil(after - 1e-6) - start)));
    };
    const auto [top, height] = placed(horizontal, room.origin.y, room.size.height);
    y = makeScale(vertical, true, height);
    makeRoom(height);
    makeGroups(vertical, y, true);
    const auto [left, width] = placed(vertical, room.origin.x, room.size.width);
    viewport = {left, top, width, height};
    plot = viewport;
    const auto lengthen = [](double &length, const PositionScale &scale, std::optional<double> visible) {
        const double all =
            scale.isCategorical() ? static_cast<double>(scale.names().size()) : scale.upper() - scale.lower();
        if (visible && *visible > 0 && all > *visible) {
            length *= all / *visible;
        }
    };
    lengthen(plot.size.width, x, options.visibleX);
    lengthen(plot.size.height, y, options.visibleY);
    const auto range = [](PositionScale &scale, const ChartScale &given, double length, bool goesUp) {
        const double start = given.startPadding;
        const double end = length - given.endPadding;
        // Numbers go up, and categories down.
        const bool flips = (goesUp && !scale.isCategorical()) != given.isReversed;
        scale.setRange(flips ? end : start, flips ? start : end);
    };
    range(x, options.xScale, plot.size.width, false);
    range(y, options.yScale, plot.size.height, true);
    placeGroups(horizontal, x);
    placeGroups(vertical, y);
    placeTitles(room, extent(horizontal, true));

    if (options.plotStyle.background) {
        still.push_back(
            {.kind = ChartItem::Kind::Box,
             .key = "plot",
             .numbers = {viewport.origin.x, viewport.origin.y, viewport.size.width, viewport.size.height, 0},
             .paint = *options.plotStyle.background}
        );
    }
    drawAxis(vertical, true, options.visibleY ? moving : still, still);
    drawAxis(horizontal, false, moving, moving);
    drawMarks();
    if (options.plotStyle.borderColor) {
        const double half = options.plotStyle.borderWidth / 2;
        still.push_back(
            {.kind = ChartItem::Kind::Box,
             .key = "border",
             .numbers =
                 {viewport.origin.x + half,
                  viewport.origin.y + half,
                  viewport.size.width - 2 * half,
                  viewport.size.height - 2 * half,
                  0},
             .paint = *options.plotStyle.borderColor,
             .stroke = StrokeStyle{.lineWidth = options.plotStyle.borderWidth}}
        );
    }
    placeLegend();
}

// MARK: - Scales

AxisStride
ChartPlan::stride(const AxisMarkValues &values, const PositionScale &scale, bool isVertical) const {
    if (values.unit) {
        return {.unit = values.unit, .count = std::max(1, static_cast<int>(values.stride.value_or(1)))};
    }
    if (values.stride) {
        return {.number = *values.stride};
    }
    const int count = values.desiredCount.value_or(usualSteps);
    // For what shows at once, when the plot scrolls.
    const auto visible = isVertical ? options_.visibleY : options_.visibleX;
    const double upper = std::min(scale.upper(), scale.lower() + visible.value_or(HUGE_VAL));
    auto minimum = values.minimumStride;
    const bool areWhole = std::ranges::all_of(pieces_, [&](const auto &piece) {
        const auto &side = isVertical ? piece.y : piece.x;
        return side.empty() ? !piece.mark->function : side.areWhole;
    });
    if (areWhole) {
        minimum = std::max(minimum.value_or(0), 1.0);
    }
    return scale.areMoments() ? momentStride(scale.lower(), upper, count)
                              : roundStride(scale.lower(), upper, count, minimum);
}

PositionScale ChartPlan::makeScale(const Axis &axis, bool isVertical, double length) const {
    const auto &given = *axis.scale;
    const auto sideOf = [&](const ChartPiece &piece) -> const ChartSide & {
        return isVertical ? piece.y : piece.x;
    };
    std::vector<std::string> names;
    for (const auto &value : given.domain) {
        if (const auto *name = value.category()) {
            names.push_back(*name);
        }
    }
    const bool isGiven = !given.domain.empty();
    std::optional<std::pair<double, double>> found = isGiven ? ends(given.domain) : std::nullopt;
    bool areMoments =
        std::ranges::any_of(given.domain, [](const auto &value) { return value.moment() != nullptr; });
    bool startsAtZero = given.includesZero.value_or(true);
    for (const auto &piece : pieces_) {
        if (isVertical && !isGiven && piece.mark->function) {
            for (const auto &[at, value] : functionPlaces(*piece.mark, x, length)) {
                if (std::isfinite(value)) {
                    found = found ? std::pair(std::min(found->first, value), std::max(found->second, value))
                                  : std::pair(value, value);
                }
            }
        }
        const auto &side = sideOf(piece);
        if (side.category && !isGiven && std::ranges::find(names, *side.category) == names.end()) {
            names.push_back(*side.category);
        }
        if (!side.amounts) {
            continue;
        }
        areMoments |= side.areMoments;
        if (!isGiven) {
            const auto [low, high] = std::minmax(side.amounts->first, side.amounts->second);
            found = found ? std::pair(std::min(found->first, low), std::max(found->second, high))
                          : std::pair(low, high);
        }
    }
    if (!names.empty()) {
        return PositionScale::categories(std::move(names));
    }
    auto [lower, upper] = found.value_or(std::pair(0.0, 1.0));
    const bool isLogarithmic = given.type == ChartScale::Type::Logarithmic;
    if (!isGiven && !areMoments && startsAtZero && !isLogarithmic) {
        lower = std::min(lower, 0.0);
        upper = std::max(upper, 0.0);
    }
    if (isVertical && !isGiven && !areMoments) {
        upper = std::max(upper, roomAbove_.value_or(upper));
    }
    auto scale = PositionScale::continuous(lower, upper, given.type, given.parameter, areMoments);
    // Without marks nothing has to end at one.
    if (isGiven || areMoments || lower == upper || (*axis.marks && (*axis.marks)->empty())) {
        return scale;
    }
    const auto first = *axis.marks ? (*axis.marks)->front().values : AxisMarkValues();
    if (isLogarithmic || given.type == ChartScale::Type::SymmetricLogarithmic) {
        return PositionScale::continuous(
            decadeBeyond(lower, false, !isLogarithmic),
            decadeBeyond(upper, true, !isLogarithmic),
            given.type,
            given.parameter,
            areMoments
        );
    }
    const auto step = stride(first, scale, isVertical);
    if (first.roundsLowerBound.value_or(true)) {
        lower = multipleBelow(lower, step);
    }
    if (first.roundsUpperBound.value_or(true)) {
        upper = multipleAbove(upper, step);
    }
    return PositionScale::continuous(lower, upper, given.type, given.parameter, areMoments);
}

// MARK: - Axes

void ChartPlan::makeGroups(Axis &axis, const PositionScale &scale, bool isVertical) {
    axis.groups.clear();
    const auto automatic = std::vector<AxisMarks>(1);
    const bool hasSide = std::ranges::any_of(pieces_, [&](const auto &piece) {
        return piece.mark->function || !(isVertical ? piece.y : piece.x).empty();
    });
    const auto &groups = *axis.marks ? **axis.marks : automatic;
    for (const auto &given : groups) {
        if (!hasSide && !*axis.marks) {
            break;
        }
        auto &group = axis.groups.emplace_back();
        group.isVertical = isVertical;
        group.isAtEnd =
            given.position != AxisMarkPosition::Leading && given.position != AxisMarkPosition::Top;
        group.preset = given.preset;
        const bool isAligned = given.preset == AxisMarkPreset::Aligned;
        group.startsLabels = !isVertical && !scale.isCategorical() && !isAligned;
        // The names of rows go in them, over what they are of.
        group.isInRows = isVertical && scale.isCategorical() && given.preset == AxisMarkPreset::Automatic &&
                         given.position == AxisMarkPosition::Automatic;
        group.extendsTicks = given.preset == AxisMarkPreset::Extended ||
                             (!isVertical && given.preset == AxisMarkPreset::Automatic);
        AxisStride step;
        std::vector<Plottable> values;
        if (given.values.values) {
            values = *given.values.values;
        } else if (scale.isCategorical()) {
            values = scale.domain();
        } else if (
            const auto type = axis.scale->type;
            type == ChartScale::Type::Logarithmic || type == ChartScale::Type::SymmetricLogarithmic
        ) {
            for (const double value :
                 decades(scale.lower(), scale.upper(), type == ChartScale::Type::SymmetricLogarithmic)) {
                values.push_back(Plottable(value));
            }
        } else {
            step = stride(given.values, scale, isVertical);
            for (const double value : multiples(scale.lower(), scale.upper(), step)) {
                values.push_back(scale.areMoments() ? Plottable(momentOf(value)) : Plottable(value));
            }
        }
        const auto locale = CalendarLocale::current();
        const auto year = [](const Plottable &value) {
            const auto *moment = value.moment();
            return moment ? std::chrono::year_month_day(std::chrono::floor<std::chrono::days>(*moment)).year()
                          : std::chrono::year();
        };
        const bool hasYears = !values.empty() && year(values.front()) != year(values.back());
        for (size_t index = 0; index < values.size(); ++index) {
            const auto &value = values[index];
            auto &mark = group.marks.emplace_back();
            mark.value = value;
            mark.content =
                given.content
                    ? given.content({value, index, values.size()})
                    : AxisMark{.gridLine = AxisGridLine{}, .tick = AxisTick{}, .label = AxisValueLabel{}};
            const auto &tick = mark.content.tick;
            const double fixed = tick && tick->lengthKind == AxisTick::Length::Fixed ? tick->length : 0;
            group.extent = std::max(group.extent, fixed);
            if (!mark.content.label) {
                continue;
            }
            const auto &label = *mark.content.label;
            const auto *moment = value.moment();
            auto words = label.text ? *label.text
                         : moment   ? momentText(*moment, step, locale, hasYears)
                         : value.number()
                             ? numberText(*value.number(), step.number > 0 ? step.number : *value.number())
                             : text(value);
            mark.text = AttributedString(
                std::move(words),
                {.font = label.font.value_or(Font::systemFont(labelSize)),
                 .foregroundColor = label.color.value_or(Color::secondaryLabel()),
                 .paragraphStyle = ParagraphStyle{.lineBreakMode = LineBreakMode::TruncatingTail}}
            );
            mark.size = textSize(mark.text, traits_);
            if (label.orientation != AxisValueLabel::Orientation::Horizontal) {
                std::swap(mark.size.width, mark.size.height);
            }
            const double spacing =
                (isVertical ? label.horizontalSpacing : label.verticalSpacing).value_or(labelSpacing);
            if (group.isInRows) {
                rowLabel_ = std::max(rowLabel_, labelSpacing + mark.size.height);
            } else if (given.preset != AxisMarkPreset::Inset) {
                group.extent = std::max(
                    group.extent, fixed + spacing + (isVertical ? mark.size.width : mark.size.height)
                );
            }
        }
    }
}

void ChartPlan::placeGroups(Axis &axis, const PositionScale &scale) {
    for (auto &group : axis.groups) {
        for (size_t index = 0; index < group.marks.size(); ++index) {
            auto &mark = group.marks[index];
            mark.position = scale.position(mark.value).value_or(0);
            const auto range = scale.range(mark.value).value_or(std::pair(mark.position, mark.position));
            mark.start = range.first;
            mark.end = range.second;
            const auto next =
                index + 1 < group.marks.size() ? scale.position(group.marks[index + 1].value) : std::nullopt;
            const auto end =
                scale.isCategorical() ? std::nullopt : std::optional(scale.position(scale.upper()));
            mark.middle = (mark.position + next.value_or(end.value_or(mark.position))) / 2;
        }
    }
}

void ChartPlan::drawAxis(
    const Axis &axis, bool isVertical, std::vector<ChartItem> &lines, std::vector<ChartItem> &labels
) {
    const std::string name = isVertical ? "y" : "x";
    const double start = isVertical ? plot.origin.y : plot.origin.x;
    for (size_t number = 0; number < axis.groups.size(); ++number) {
        const auto &group = axis.groups[number];
        const auto key = [&](const char *part, const Mark &mark) {
            return name + std::to_string(number) + part + text(mark.value) +
                   (mark.value.moment() ? std::to_string(secondsOf(*mark.value.moment())) : std::string());
        };
        // Where the labels start, out of the plot.
        const double side =
            isVertical ? (group.isAtEnd ? viewport.origin.x + viewport.size.width : viewport.origin.x)
                       : (group.isAtEnd ? viewport.origin.y + viewport.size.height : viewport.origin.y);
        const double out = group.isAtEnd ? 1 : -1;
        // From where to where the labels that show go.
        std::vector<std::pair<double, double>> taken;
        for (const auto &mark : group.marks) {
            const auto line =
                [&](double from, double to, double at, StrokeStyle stroke, Color color, const char *part) {
                    lines.push_back(
                        {.kind = ChartItem::Kind::Line,
                         .key = key(part, mark),
                         .numbers =
                             isVertical ? std::vector{from, at, to, at} : std::vector{at, from, at, to},
                         .corners = {"0", "1"},
                         .paint = color,
                         .stroke = std::move(stroke),
                         .axisValue = mark.value,
                         .isVertical = isVertical}
                    );
                };
            // The lines of a horizontal axis are dashed.
            const auto usual = isVertical ? StrokeStyle{.lineWidth = gridWidth}
                                          : StrokeStyle{.lineWidth = gridWidth, .dash = {2, 2}};
            const bool isLast = &mark == &group.marks.back();
            const auto &whole = isVertical && !options_.visibleY ? viewport : plot;
            // Lines that stay go across what shows.
            const double across = isVertical ? whole.origin.x : whole.origin.y;
            const double breadth = isVertical ? whole.size.width : whole.size.height;
            if (const auto &grid = mark.content.gridLine) {
                const bool isCentered = grid->isCentered.value_or(false);
                const auto stroke = grid->stroke.value_or(usual);
                const auto color = grid->color.value_or(Color::tertiaryLabel());
                line(
                    across,
                    across + breadth,
                    start + (isCentered ? mark.middle : mark.start),
                    stroke,
                    color,
                    " grid "
                );
                if (isLast && mark.end > mark.start && !isCentered) {
                    line(across, across + breadth, start + mark.end, stroke, color, " grid end ");
                }
            }
            if (const auto &tick = mark.content.tick) {
                const bool isCentered = tick->isCentered.value_or(false);
                const bool isAutomatic = tick->lengthKind == AxisTick::Length::Automatic;
                const double label = isVertical ? mark.size.width : mark.size.height;
                const double length = isAutomatic ? (group.extendsTicks ? group.extent : 0)
                                      : tick->lengthKind == AxisTick::Length::Fixed ? tick->length
                                      : tick->lengthKind == AxisTick::Length::LongestLabel
                                          ? group.extent + tick->length
                                          : labelSpacing + label + tick->length;
                auto stroke =
                    tick->stroke.value_or(isAutomatic ? usual : StrokeStyle{.lineWidth = gridWidth});
                if (!tick->stroke && isAutomatic) {
                    // It goes on where the dashes of the line across the plot end.
                    stroke.dashPhase = breadth;
                }
                const auto color = tick->color.value_or(Color::tertiaryLabel());
                if (length > 0) {
                    line(
                        side,
                        side + out * length,
                        start + (isCentered ? mark.middle : mark.start),
                        stroke,
                        color,
                        " tick "
                    );
                    if (isLast && mark.end > mark.start && !isCentered) {
                        line(side, side + out * length, start + mark.end, stroke, color, " tick end ");
                    }
                }
            }
            if (!mark.content.label || mark.text.empty()) {
                continue;
            }
            const auto &label = *mark.content.label;
            const bool isCentered = label.isCentered.value_or(false);
            const bool isFree = label.collisionResolution == AxisValueLabel::CollisionResolution::Disabled;
            const double at = start + (isCentered ? mark.middle : mark.position);
            double extent = isVertical ? mark.size.height : mark.size.width;
            // Next to its line, or around it.
            const bool isBeside = group.isInRows || (group.startsLabels && !isCentered);
            const double from = isBeside ? start + mark.start + labelSpacing : at - extent / 2;
            const double most = start + (isVertical ? plot.size.height : plot.size.width);
            if (!isFree && ((isBeside && from + extent > most + labelOverflow) ||
                            (isCentered && mark.middle - mark.position < 0.5))) {
                continue;
            }
            std::optional<lightmorph::Size> room;
            if (!isFree && isBeside && !isVertical && !isLast) {
                // Up to the next line.
                const double free = start + (&mark + 1)->start - from - labelSpacing / 2;
                if (free < std::min(extent, leastLabel)) {
                    continue;
                }
                if (free < extent && label.orientation == AxisValueLabel::Orientation::Horizontal) {
                    extent = free;
                    room = {free, mark.size.height};
                }
            }
            if (!isFree && std::ranges::any_of(taken, [&](const auto &other) {
                    return from < other.second && from + extent > other.first;
                })) {
                continue;
            }
            taken.emplace_back(from, from + extent);
            const double spacing =
                (isVertical ? label.horizontalSpacing : label.verticalSpacing).value_or(labelSpacing);
            const double half = (isVertical ? mark.size.width : mark.size.height) / 2;
            // Within the plot or out of it.
            const double middle = group.isInRows                          ? viewport.origin.x + spacing + half
                                  : group.preset == AxisMarkPreset::Inset ? side - out * (spacing + half)
                                                                          : side + out * (spacing + half);
            labels.push_back(
                {.kind = ChartItem::Kind::Text,
                 .key = key(" label ", mark),
                 .numbers = isVertical ? std::vector{middle, from + extent / 2}
                                       : std::vector{from + extent / 2, middle},
                 .text = mark.text,
                 .room = room,
                 .rotation = label.orientation == AxisValueLabel::Orientation::Horizontal ? 0
                             : label.orientation == AxisValueLabel::Orientation::Vertical
                                 ? std::numbers::pi / 2
                                 : -std::numbers::pi / 2,
                 .axisValue = mark.value,
                 .isVertical = isVertical}
            );
        }
    }
}

// How far up from the values of the marks what is written over them goes.
void ChartPlan::makeRoom(double height) {
    if (y.isCategorical() || y.areMoments() || !options_.yScale.domain.empty() ||
        options_.yScale.isReversed) {
        return;
    }
    const double lower = y.lower();
    const double upper = y.upper();
    double needed = upper;
    for (const auto &piece : pieces_) {
        const auto &values = piece.y.amounts;
        if (!values || !piece.isVertical) {
            continue;
        }
        for (const auto &annotation : piece.mark->annotations) {
            const auto position = annotation.position;
            const bool isAbove =
                position == AnnotationPosition::Automatic || position == AnnotationPosition::Top ||
                position == AnnotationPosition::TopLeading || position == AnnotationPosition::TopTrailing;
            const bool grows = annotation.overflowY == AnnotationOverflow::Automatic ||
                               annotation.overflowY == AnnotationOverflow::PadScale;
            if (annotation.content && isAbove && grows) {
                const double length =
                    annotation.content->sizeThatFits(size_).height +
                    annotation.spacing.value_or(annotationSpacing) +
                    (piece.mark->kind == ChartMarkKind::Point ? symbolRadius(*piece.mark) : 0);
                const double value = std::max(values->first, values->second);
                // As the scale grows, what the annotation takes of it does too.
                const double part = std::min(length / height, 0.9);
                needed = std::max(needed, (value - part * lower) / (1 - part));
            }
        }
    }
    if (needed > upper) {
        roomAbove_ = needed;
        const Axis vertical{&options_.yScale, &options_.yAxis, {}};
        y = makeScale(vertical, true, height);
    }
}

// MARK: - Styles

// From the least value to the greatest one.
std::vector<lightmorph::Color> ChartPlan::scaleColors() const {
    std::vector<lightmorph::Color> colors;
    for (const auto &style : options_.styles) {
        if (const auto *color = std::get_if<Color>(&style)) {
            colors.push_back(color->components(traits_));
        }
    }
    if (colors.size() < 2) {
        const auto blue = Color::systemBlue().components(traits_);
        const bool isDark = traits_.userInterfaceStyle == UserInterfaceStyle::Dark;
        colors = {
            isDark ? lightmorph::Color{8 / 255.0F, 14 / 255.0F, 33 / 255.0F, 1}
                   : lightmorph::Color{210 / 255.0F, 231 / 255.0F, 1, 1},
            blue
        };
    }
    return colors;
}

ChartMark::Paint ChartPlan::paint(const ChartMark &mark) const {
    if (const auto &value = mark.foregroundStyleBy.value) {
        if (styleAmounts_) {
            const auto [low, high] = *styleAmounts_;
            const double part = high > low ? (*amount(value) - low) / (high - low) : 1;
            const auto colors = scaleColors();
            const double place = std::clamp(part, 0.0, 1.0) * static_cast<double>(colors.size() - 1);
            const auto index = std::min(static_cast<size_t>(place), colors.size() - 2);
            const auto color = mixed(colors[index], colors[index + 1], place - static_cast<double>(index));
            return Color(color.red, color.green, color.blue, color.alpha);
        }
        const auto index = place(styles_, value);
        if (!options_.styles.empty()) {
            return options_.styles[index % options_.styles.size()];
        }
        const auto colors = palette();
        return colors[index % colors.size()];
    }
    return mark.foregroundStyle.value_or(Color::systemBlue());
}

ChartSymbol ChartPlan::symbol(const ChartMark &mark) const {
    if (mark.symbolBy) {
        const auto index = place(symbols_, mark.symbolBy.value);
        if (!options_.symbols.empty()) {
            return options_.symbols[index % options_.symbols.size()];
        }
        return symbolsAreOfLines_ ? ChartSymbol{lineShapes[index % lineShapes.size()], lineWidth}
                                  : ChartSymbol{pointShapes[index % pointShapes.size()]};
    }
    return mark.symbol.value_or(ChartSymbol{});
}

StrokeStyle ChartPlan::line(const ChartMark &mark, double width) const {
    if (mark.lineStyleBy) {
        const auto index = place(lines_, mark.lineStyleBy.value);
        if (!options_.lines.empty()) {
            return options_.lines[index % options_.lines.size()];
        }
        const std::array<std::vector<double>, 4> dashes{{{}, {4, 4}, {8, 4}, {8, 4, 0, 4}}};
        return {
            .lineWidth = width,
            .lineCap = lightmorph::path::LineCap::Round,
            .lineJoin = lightmorph::path::LineJoin::Round,
            .dash = dashes[index % dashes.size()]
        };
    }
    return mark.lineStyle.value_or(StrokeStyle{.lineWidth = width});
}

double ChartPlan::sizedArea(double value) const {
    const auto [low, high] = *sizeAmounts_;
    const auto [small, large] = options_.symbolSizes.value_or(std::pair(0.0, largestArea));
    return std::max(0.0, std::lerp(small, large, high > low ? (value - low) / (high - low) : 1));
}

double ChartPlan::symbolArea(const ChartMark &mark) const {
    if (mark.symbolSizeBy && sizeAmounts_) {
        return sizedArea(amount(mark.symbolSizeBy.value).value_or(0));
    }
    return mark.symbolSize.value_or(pointArea);
}

double ChartPlan::symbolRadius(const ChartMark &mark) const {
    return std::sqrt(symbolArea(mark) / std::numbers::pi);
}

// MARK: - Marks

std::pair<double, double>
ChartPlan::band(const ChartPiece &piece, bool isHorizontal, MarkDimension size) const {
    const auto &side = isHorizontal ? piece.x : piece.y;
    const auto &scale = isHorizontal ? x : y;
    const double length = isHorizontal ? plot.size.width : plot.size.height;
    double from = 0;
    double to = length;
    bool isPoint = false;
    const bool isBox = piece.mark->kind == ChartMarkKind::Bar || piece.mark->kind == ChartMarkKind::Rectangle;
    if (side.category) {
        std::tie(from, to) = scale.range(Plottable(*side.category)).value_or(std::pair(0.0, 0.0));
        if (!isHorizontal && isBox && to - from > rowLabel_) {
            // Under the name of its row.
            from += rowLabel_;
        }
    } else if (side.amounts) {
        from = scale.position(side.amounts->first);
        to = scale.position(side.amounts->second);
        if (from > to) {
            std::swap(from, to);
        }
        // A bar is as long as its value, also when that is nothing.
        const bool isLength = piece.mark->kind == ChartMarkKind::Bar && isHorizontal != piece.isVertical;
        isPoint = !isLength && !side.isUnit && side.amounts->first == side.amounts->second;
    }
    if (piece.positions > 1 && isHorizontal == piece.isVertical) {
        const double margin = (to - from) * (1 - barRatio) / 2;
        const double part = (to - from - 2 * margin) / static_cast<double>(piece.positions);
        from += margin + part * static_cast<double>(piece.position);
        to = from + part;
    }
    const double middle = (from + to) / 2;
    const auto around = [&](double width) { return std::pair(middle - width / 2, middle + width / 2); };
    switch (size.kind) {
        case MarkDimension::Kind::Fixed:
            return around(size.value);
        case MarkDimension::Kind::Inset:
            return around(std::max(0.0, to - from - 2 * size.value));
        case MarkDimension::Kind::Ratio:
            return around((to - from) * size.value);
        case MarkDimension::Kind::Automatic:
            break;
    }
    if (isBox && (side.category || side.isUnit)) {
        return around((to - from) * barRatio);
    }
    return isPoint ? around(8) : std::pair(from, to);
}

void ChartPlan::annotate(const ChartMark &mark, lightmorph::Rect rect) {
    for (const auto &annotation : mark.annotations) {
        if (!annotation.content) {
            continue;
        }
        const auto size = annotation.content->sizeThatFits(viewport.size);
        const double spacing = annotation.spacing.value_or(annotationSpacing);
        using enum AnnotationPosition;
        const auto position = annotation.position == Automatic ? Top : annotation.position;
        const bool isAbove = position == Top || position == TopLeading || position == TopTrailing;
        const bool isBelow = position == Bottom || position == BottomLeading || position == BottomTrailing;
        const bool isBefore = position == Leading || position == TopLeading || position == BottomLeading;
        const bool isAfter = position == Trailing || position == TopTrailing || position == BottomTrailing;
        const auto along = [&](double from, double length, double size) {
            return from + (length - size) * annotation.alignment;
        };
        lightmorph::Rect frame{
            along(rect.origin.x, rect.size.width, size.width),
            along(rect.origin.y, rect.size.height, size.height),
            size.width,
            size.height
        };
        if (isAbove) {
            frame.origin.y = rect.origin.y - spacing - size.height;
        } else if (isBelow) {
            frame.origin.y = rect.origin.y + rect.size.height + spacing;
        }
        if (isBefore) {
            frame.origin.x = rect.origin.x - spacing - size.width;
        } else if (isAfter) {
            frame.origin.x = rect.origin.x + rect.size.width + spacing;
        }
        const auto fit = [](double &origin, double length, double from, double to) {
            origin = std::max(std::min(origin, to - length), from);
        };
        if (annotation.overflowX == AnnotationOverflow::FitToChart) {
            fit(frame.origin.x, size.width, 0, size_.width + plot.size.width - viewport.size.width);
        } else if (annotation.overflowX != AnnotationOverflow::Disabled) {
            fit(frame.origin.x, size.width, plot.origin.x, plot.origin.x + plot.size.width);
        }
        if (annotation.overflowY == AnnotationOverflow::FitToChart) {
            fit(frame.origin.y, size.height, 0, size_.height);
        } else if (annotation.overflowY == AnnotationOverflow::FitToPlot) {
            fit(frame.origin.y, size.height, plot.origin.y, plot.origin.y + plot.size.height);
        }
        annotations.push_back({annotation.content, frame});
    }
}

void ChartPlan::drawMarks() {
    std::vector<std::pair<double, ChartItem>> items;
    std::map<std::string, size_t> seriesItems;
    double total = 0;
    for (const auto &piece : pieces_) {
        total += std::max(0.0, amount(piece.mark->angle.value).value_or(0));
    }
    double turned = 0;
    const auto origin = plot.origin;
    for (const auto &piece : pieces_) {
        const auto &mark = *piece.mark;
        const auto key = std::to_string(static_cast<int>(mark.kind)) + "#" +
                         (mark.identifier.empty() ? std::to_string(piece.index) : mark.identifier);
        ChartItem item;
        item.key = key;
        item.paint = paint(mark);
        item.opacity = mark.opacity;
        item.blur = mark.blur;
        item.shadow = mark.shadow;
        if (mark.alignsStyleWithPlot) {
            item.gradientBox = plot;
        }
        if (mark.function) {
            drawFunction(piece, item, items);
            continue;
        }
        const auto across = band(piece, true, mark.width);
        const auto along = band(piece, false, mark.height);
        const lightmorph::Point middle{
            origin.x + (across.first + across.second) / 2 + mark.offset.x,
            origin.y + (along.first + along.second) / 2 + mark.offset.y
        };
        const lightmorph::Rect box{
            origin.x + across.first + mark.offset.x,
            origin.y + along.first + mark.offset.y,
            across.second - across.first,
            along.second - along.first
        };
        const auto addSymbol = [&] {
            const auto shape = symbol(mark);
            const double area = symbolArea(mark);
            ChartItem point = item;
            point.kind = ChartItem::Kind::Symbol;
            point.key = key + " symbol";
            point.numbers = {middle.x, middle.y, area};
            point.symbol = shape;
            const bool isStar = shape.shape == ChartSymbol::Shape::Plus ||
                                shape.shape == ChartSymbol::Shape::Cross ||
                                shape.shape == ChartSymbol::Shape::Asterisk;
            if (shape.strokeWidth && !isStar) {
                if (mark.kind == ChartMarkKind::Line) {
                    // The line does not show through it.
                    auto inside = point;
                    inside.key += " inside";
                    inside.paint = options_.background;
                    items.emplace_back(mark.zIndex, std::move(inside));
                }
                point.stroke = StrokeStyle{.lineWidth = *shape.strokeWidth};
            }
            items.emplace_back(mark.zIndex, std::move(point));
        };
        switch (mark.kind) {
            case ChartMarkKind::Bar:
            case ChartMarkKind::Rectangle: {
                item.kind = ChartItem::Kind::Box;
                const bool isBar = mark.kind == ChartMarkKind::Bar;
                if (isBar) {
                    // Round where its values end, and flat where they start.
                    const auto &values = piece.isVertical ? piece.y : piece.x;
                    const auto &scale = piece.isVertical ? y : x;
                    const auto [start, end] = values.amounts.value_or(std::pair(0.0, 0.0));
                    const bool goesBack = scale.position(end) < scale.position(start);
                    const bool first = goesBack ? piece.roundsEnd : piece.roundsStart;
                    const bool last = goesBack ? piece.roundsStart : piece.roundsEnd;
                    item.rounds = piece.isVertical ? std::array{first, last, last, first}
                                                   : std::array{first, first, last, last};
                }
                item.numbers = {
                    box.origin.x,
                    box.origin.y,
                    box.size.width,
                    box.size.height,
                    mark.cornerRadius.value_or(isBar ? barRadius : 0)
                };
                annotate(mark, box);
                items.emplace_back(mark.zIndex, std::move(item));
                break;
            }
            case ChartMarkKind::Point:
                addSymbol();
                {
                    const double radius = symbolRadius(mark);
                    annotate(mark, {middle.x - radius, middle.y - radius, 2 * radius, 2 * radius});
                }
                break;
            case ChartMarkKind::Rule: {
                item.kind = ChartItem::Kind::Line;
                item.corners = {"0", "1"};
                item.stroke = line(mark, ruleWidth);
                const bool isAcross = !piece.y.empty() && (piece.x.empty() || mark.xStart || mark.xEnd);
                item.numbers =
                    isAcross ? std::vector{box.origin.x, middle.y, box.origin.x + box.size.width, middle.y}
                             : std::vector{middle.x, box.origin.y, middle.x, box.origin.y + box.size.height};
                annotate(
                    mark,
                    isAcross ? lightmorph::Rect{box.origin.x, middle.y, box.size.width, 0}
                             : lightmorph::Rect{middle.x, box.origin.y, 0, box.size.height}
                );
                items.emplace_back(mark.zIndex, std::move(item));
                break;
            }
            case ChartMarkKind::Line:
            case ChartMarkKind::Area: {
                const bool isLine = mark.kind == ChartMarkKind::Line;
                const auto series = std::to_string(static_cast<int>(mark.kind)) + "|" + piece.series;
                const auto [found, isNew] = seriesItems.try_emplace(series, items.size());
                if (isNew) {
                    item.key = "series " + series;
                    item.kind = isLine ? ChartItem::Kind::Line : ChartItem::Kind::Area;
                    item.interpolation = mark.interpolation;
                    if (isLine) {
                        item.stroke = line(mark, lineWidth);
                    }
                    items.emplace_back(mark.zIndex, item);
                }
                auto &whole = items[found->second].second;
                whole.corners.push_back(key);
                if (isLine) {
                    whole.numbers.insert(whole.numbers.end(), {middle.x, middle.y});
                    if (mark.symbolBy || mark.symbol) {
                        addSymbol();
                    }
                } else {
                    const auto &values = piece.isVertical ? piece.y : piece.x;
                    const auto &scale = piece.isVertical ? y : x;
                    const auto [low, high] = values.amounts.value_or(std::pair(0.0, 0.0));
                    const double base = scale.position(low);
                    const double top = scale.position(high);
                    if (piece.isVertical) {
                        whole.numbers.insert(
                            whole.numbers.end(), {middle.x, origin.y + top, middle.x, origin.y + base}
                        );
                    } else {
                        whole.numbers.insert(
                            whole.numbers.end(), {origin.x + top, middle.y, origin.x + base, middle.y}
                        );
                    }
                }
                annotate(mark, {middle.x, middle.y, 0, 0});
                break;
            }
            case ChartMarkKind::Sector: {
                const double value = std::max(0.0, amount(mark.angle.value).value_or(0));
                const double radius = std::min(plot.size.width, plot.size.height) / 2;
                const auto length = [&](MarkDimension size, double automatic) {
                    switch (size.kind) {
                        case MarkDimension::Kind::Fixed:
                            return size.value;
                        case MarkDimension::Kind::Ratio:
                            return radius * size.value;
                        case MarkDimension::Kind::Inset:
                            return radius - size.value;
                        case MarkDimension::Kind::Automatic:
                            break;
                    }
                    return automatic;
                };
                const double turn = 2 * std::numbers::pi / (total > 0 ? total : 1);
                const lightmorph::Point center{
                    origin.x + plot.size.width / 2 + mark.offset.x,
                    origin.y + plot.size.height / 2 + mark.offset.y
                };
                const double inner = length(mark.innerRadius, 0);
                const double outer = length(mark.outerRadius, radius);
                item.kind = ChartItem::Kind::Sector;
                item.numbers = {
                    center.x,
                    center.y,
                    inner,
                    outer,
                    turned * turn,
                    (turned + value) * turn,
                    mark.angularInset,
                    mark.cornerRadius.value_or(0)
                };
                slices.push_back({turned, turned + value});
                const double angle = (turned + value / 2) * turn;
                const double away = (inner + outer) / 2;
                annotate(mark, {center.x + std::sin(angle) * away, center.y - std::cos(angle) * away, 0, 0});
                turned += value;
                items.emplace_back(mark.zIndex, std::move(item));
                break;
            }
        }
        if (!mark.isAccessibilityHidden) {
            const double least = 10;
            const double width = std::max(box.size.width, least);
            const double height = std::max(box.size.height, least);
            spots_.push_back(
                {&mark, piece.isVertical, {middle.x - width / 2, middle.y - height / 2, width, height}}
            );
        }
    }
    std::ranges::stable_sort(items, {}, [](const auto &item) { return item.first; });
    for (auto &[order, item] : items) {
        moving.push_back(std::move(item));
    }
}

std::vector<AccessibilityElement> ChartPlan::elements() const {
    std::vector<AccessibilityElement> elements;
    elements.reserve(spots_.size());
    for (const auto &[shown, isVertical, frame] : spots_) {
        const auto &mark = *shown;
        const auto &place = isVertical ? mark.x : mark.y;
        const auto &value = mark.angle ? mark.angle : isVertical ? mark.y : mark.x;
        const auto &name = place ? place : mark.foregroundStyleBy;
        auto label = name ? text(name.value) : value.label;
        if (place && mark.foregroundStyleBy.value.category()) {
            label += ", " + text(mark.foregroundStyleBy.value);
        }
        elements.push_back(
            {.label = mark.accessibilityLabel.value_or(label),
             .value = mark.accessibilityValue.value_or(value ? text(value.value) : std::string()),
             .traits = AccessibilityTraits::None,
             .frame = frame,
             .activate = {}}
        );
    }
    return elements;
}

void ChartPlan::drawFunction(
    const ChartPiece &piece, const ChartItem &look, std::vector<std::pair<double, ChartItem>> &items
) {
    const auto &mark = *piece.mark;
    const bool isLine = mark.kind == ChartMarkKind::Line;
    const double base = plot.origin.y + y.position(std::clamp(0.0, y.lower(), y.upper()));
    const auto places = functionPlaces(mark, x, plot.size.width);
    std::vector<double> numbers;
    size_t parts = 0;
    const auto finish = [&] {
        if (numbers.size() > (isLine ? 2U : 4U)) {
            ChartItem item = look;
            item.kind = isLine ? ChartItem::Kind::Line : ChartItem::Kind::Area;
            item.key += " part " + std::to_string(parts++);
            item.clip = plot;
            if (isLine) {
                item.stroke = line(mark, lineWidth);
            }
            for (size_t corner = 0; corner < numbers.size() / (isLine ? 2 : 4); ++corner) {
                item.corners.push_back(std::to_string(corner));
            }
            item.numbers = numbers;
            items.emplace_back(mark.zIndex, std::move(item));
        }
        numbers.clear();
    };
    for (size_t index = 0; index < places.size(); ++index) {
        const auto [at, value] = places[index];
        if (!std::isfinite(value)) {
            finish();
            continue;
        }
        // From one side of the plot to the other between two points, it is a gap and not a line.
        if (index > 0 && ((places[index - 1].second < y.lower() && value > y.upper()) ||
                          (places[index - 1].second > y.upper() && value < y.lower()))) {
            finish();
        }
        // Far out of the plot, where nobody sees it.
        const double span = y.upper() - y.lower();
        const double top = plot.origin.y + y.position(std::clamp(value, y.lower() - span, y.upper() + span));
        numbers.insert(numbers.end(), {plot.origin.x + at, top});
        if (!isLine) {
            numbers.insert(numbers.end(), {plot.origin.x + at, base});
        }
    }
    finish();
}

// MARK: - Titles

void ChartPlan::makeTitles(
    const std::vector<ChartAxisLabel> &labels, bool isVertical, lightmorph::Rect &room
) {
    using enum AnnotationPosition;
    double below = std::ranges::count(titles_, Bottom, &Title::side) > 0 ? titles_.back().depth : 0;
    for (const auto &label : labels) {
        auto title = Title{};
        const auto words = this->words(label.text);
        const auto size = textSize(words, traits_);
        const auto position = label.position == Automatic ? (isVertical ? Top : Bottom) : label.position;
        title.side = position == Top || position == TopLeading || position == TopTrailing ? Top
                     : position == Leading                                                ? Leading
                     : position == Trailing                                               ? Trailing
                                                                                          : Bottom;
        const bool isAtSide = title.side == Leading || title.side == Trailing;
        // The name of the values goes over their labels.
        const auto &marks = options_.yAxis;
        const bool startsAxis =
            marks && !marks->empty() && marks->front().position == AxisMarkPosition::Leading;
        const bool isAtEnd = position == TopTrailing || position == BottomTrailing ||
                             (isVertical && label.position == Automatic && !startsAxis);
        title.alignment = label.alignment.value_or(isAtEnd ? 1 : isAtSide ? 0.5 : 0);
        title.isAlongPlot = isAtSide || !isVertical;
        title.length = size.width;
        const double spacing = label.spacing.value_or(titleSpacing);
        const double taken = size.height + spacing;
        const double half = size.height / 2;
        double x = 0;
        double y = 0;
        if (title.side == Top) {
            y = room.origin.y + half;
            room.origin.y += taken;
        } else if (title.side == Bottom) {
            // Under the labels, one after another.
            y = below + spacing + half;
            below += taken;
        } else if (title.side == Leading) {
            x = room.origin.x + half;
            room.origin.x += taken;
        } else {
            x = room.origin.x + room.size.width - half;
        }
        (isAtSide ? room.size.width : room.size.height) -= taken;
        title.item = {
            .kind = ChartItem::Kind::Text,
            .key = (isVertical ? "y title " : "x title ") + label.text,
            .numbers = {x, y},
            .text = words,
            .rotation = isAtSide ? std::numbers::pi / 2 : 0
        };
        title.depth = below;
        titles_.push_back(std::move(title));
    }
}

void ChartPlan::placeTitles(const lightmorph::Rect &room, double extentBelow) {
    using enum AnnotationPosition;
    for (auto &title : titles_) {
        const bool isAtSide = title.side == Leading || title.side == Trailing;
        const auto &along = title.isAlongPlot ? viewport : room;
        const double from = isAtSide ? along.origin.y : along.origin.x;
        const double free = (isAtSide ? along.size.height : along.size.width) - title.length;
        title.item.numbers[isAtSide ? 1 : 0] = from + free * title.alignment + title.length / 2;
        if (title.side == Bottom) {
            title.item.numbers[1] += viewport.origin.y + viewport.size.height + extentBelow;
        }
        still.push_back(std::move(title.item));
    }
}

// MARK: - Legend

std::vector<ChartPlan::LegendEntry> ChartPlan::legendEntries() const {
    std::vector<LegendEntry> entries;
    // What it draws, from the middle of its leading side, and the words after it.
    const auto add = [&](const std::string &name, double drawing, double height, ChartItem item) {
        const auto words = this->words(name);
        const auto size = textSize(words, traits_);
        auto &entry = entries.emplace_back();
        entry.size = {drawing + legendTextSpacing + size.width, std::max(height, size.height)};
        const double middle = entry.size.height / 2;
        for (size_t index = 1; index < (item.kind == ChartItem::Kind::Line ? 4 : 2); index += 2) {
            item.numbers[index] = middle;
        }
        entry.items.push_back(std::move(item));
        entry.items.push_back(
            {.kind = ChartItem::Kind::Text,
             .key = "legend " + name,
             .numbers = {drawing + legendTextSpacing, middle},
             .text = words,
             .anchor = {0, 0.5}}
        );
    };
    for (const auto &group : legendGroups()) {
        for (const auto &value : group.values) {
            ChartMark mark;
            if (group.hasStyles) {
                mark.foregroundStyleBy.value = value;
            }
            if (group.hasSymbols) {
                mark.symbolBy.value = value;
            }
            if (group.hasLines) {
                mark.lineStyleBy.value = value;
            }
            const auto name = text(value);
            if (group.hasLines && !group.hasSymbols) {
                add(name,
                    legendLine,
                    lineWidth,
                    {.kind = ChartItem::Kind::Line,
                     .key = "legend line " + name,
                     .numbers = {0, 0, legendLine, 0},
                     .corners = {"0", "1"},
                     .paint = paint(mark),
                     .stroke = line(mark, lineWidth)});
            } else {
                // Filled, also those that are outlines in the plot.
                add(name,
                    legendSymbol,
                    legendSymbol,
                    {.kind = ChartItem::Kind::Symbol,
                     .key = "legend symbol " + name,
                     .numbers = {legendSymbol / 2, 0, pointArea},
                     .paint = paint(mark),
                     .symbol = {symbol(mark).shape}});
            }
        }
    }
    const auto rounded = [&](const std::pair<double, double> &values) {
        const auto step = roundStride(values.first, values.second);
        return std::pair(
            step, multiples(multipleBelow(values.first, step), multipleAbove(values.second, step), step)
        );
    };
    if (sizeAmounts_ && sizeAmounts_->second > sizeAmounts_->first) {
        const auto [step, values] = rounded(*sizeAmounts_);
        for (const double value : values) {
            const double area = sizedArea(value);
            const double width = 2 * std::sqrt(area / std::numbers::pi);
            if (value != 0 && area > 0) {
                const auto name = numberText(value, step.number);
                add(name,
                    width,
                    width,
                    {.kind = ChartItem::Kind::Symbol,
                     .key = "legend size " + name,
                     .numbers = {width / 2, 0, area},
                     .paint = paint(ChartMark())});
            }
        }
    }
    const bool areMoments = !styles_.empty() && styles_.front().moment();
    if (styleAmounts_ && styleAmounts_->second > styleAmounts_->first && !areMoments) {
        // A bar with the colors from the least value to the greatest one, and round values under it.
        const auto scale = rounded(*styleAmounts_);
        const double step = scale.first.number;
        const auto &values = scale.second;
        const auto [low, high] = *styleAmounts_;
        const auto at = [&, first = values.front(), last = values.back()](double value) {
            return (value - first) / (last - first);
        };
        const auto colors = scaleColors();
        Gradient::Stops stops;
        for (size_t index = 0; index < colors.size(); ++index) {
            const auto &color = colors[index];
            const double part = static_cast<double>(index) / static_cast<double>(colors.size() - 1);
            stops.push_back(
                {Color(color.red, color.green, color.blue, color.alpha), at(std::lerp(low, high, part))}
            );
        }
        auto &entry = entries.emplace_back();
        const auto half = [&](double value) {
            return textSize(words(numberText(value, step)), traits_).width / 2;
        };
        const double start = std::ceil(half(values.front()));
        entry.items.push_back(
            {.kind = ChartItem::Kind::Box,
             .key = "legend scale",
             .numbers = {start, scaleTop, scaleBar.width, scaleBar.height, 0},
             .paint = Gradient::linear(std::move(stops), {0, 0.5}, {1, 0.5})}
        );
        const double bottom = scaleTop + scaleBar.height;
        const double end = bottom + scaleTick;
        for (const double value : values) {
            const double x = start + at(value) * scaleBar.width;
            const auto name = numberText(value, step);
            const auto words = this->words(name);
            entry.items.push_back(
                {.kind = ChartItem::Kind::Line,
                 .key = "legend tick " + name,
                 .numbers = {x, bottom, x, end},
                 .corners = {"0", "1"},
                 .paint = Color::tertiaryLabel(),
                 .stroke = StrokeStyle{}}
            );
            entry.items.push_back(
                {.kind = ChartItem::Kind::Text,
                 .key = "legend value " + name,
                 .numbers = {x, end + scaleTextSpacing},
                 .text = words,
                 .anchor = {0.5, 0}}
            );
            entry.size.height = std::max(
                entry.size.height, std::ceil(end + scaleTextSpacing + textSize(words, traits_).height)
            );
        }
        entry.size.width = std::ceil(start + scaleBar.width + half(values.back()));
    }
    return entries;
}

std::vector<ChartPlan::LegendGroup> ChartPlan::legendGroups() const {
    std::vector<LegendGroup> groups;
    const auto add = [&](const std::vector<Plottable> &values, bool LegendGroup::*kind) {
        if (values.empty()) {
            return;
        }
        auto group = std::ranges::find(groups, values, &LegendGroup::values);
        if (group == groups.end()) {
            group = groups.insert(groups.end(), LegendGroup{.values = values});
        }
        *group.*kind = true;
    };
    if (!styleAmounts_) {
        add(styles_, &LegendGroup::hasStyles);
    }
    add(symbols_, &LegendGroup::hasSymbols);
    add(lines_, &LegendGroup::hasLines);
    return groups;
}

void ChartPlan::makeLegend(lightmorph::Rect &room) {
    using enum AnnotationPosition;
    const auto &legend = options_.legend;
    if (legend.isHidden) {
        return;
    }
    const auto position = legend.position == Automatic ? Bottom : legend.position;
    const bool isAtSide = position == Leading || position == Trailing;
    const bool isAbove = position == Top || position == TopLeading || position == TopTrailing;
    lightmorph::Size size;
    if (legend.content) {
        size = legend.content->sizeThatFits(room.size);
    } else {
        // All of them in one grid, with as many columns as fit.
        auto entries = legendEntries();
        std::vector<double> widths;
        for (size_t columns = isAtSide ? 1 : entries.size(); columns > 0; --columns) {
            widths.assign(columns, 0);
            for (size_t index = 0; index < entries.size(); ++index) {
                auto &width = widths[index % columns];
                width = std::max(width, entries[index].size.width);
            }
            size.width = std::accumulate(widths.begin(), widths.end(), 0.0) +
                         legendItemSpacing * static_cast<double>(columns - 1);
            if (size.width <= room.size.width) {
                break;
            }
        }
        for (size_t first = 0; first < entries.size(); first += widths.size()) {
            const size_t last = std::min(first + widths.size(), entries.size());
            double height = 0;
            for (size_t index = first; index < last; ++index) {
                height = std::max(height, entries[index].size.height);
            }
            const double top = first == 0 ? 0 : size.height + legendItemSpacing;
            double left = 0;
            for (size_t index = first; index < last; ++index) {
                for (auto &item : entries[index].items) {
                    legendItems_.push_back(
                        moved(std::move(item), left, top + (height - entries[index].size.height) / 2)
                    );
                }
                left += widths[index - first] + legendItemSpacing;
            }
            size.height = top + height;
        }
    }
    if (size.width <= 0 || size.height <= 0) {
        return;
    }
    const auto alignment = legend.alignment.value_or(
        lightmorph::Point{position == TopTrailing || position == BottomTrailing ? 1.0 : 0.0, 0}
    );
    const double spacing = legend.spacing.value_or(legendSpacing);
    lightmorph::Rect frame{
        room.origin.x + (room.size.width - size.width) * alignment.x,
        room.origin.y + (room.size.height - size.height) * alignment.y,
        size.width,
        size.height
    };
    if (isAtSide) {
        frame.origin.x = position == Leading ? room.origin.x : room.origin.x + room.size.width - size.width;
        room.origin.x += position == Leading ? size.width + spacing : 0;
        room.size.width -= size.width + spacing;
    } else if (position != Overlay) {
        frame.origin.y = isAbove ? room.origin.y : room.origin.y + room.size.height - size.height;
        room.origin.y += isAbove ? size.height + spacing : 0;
        room.size.height -= size.height + spacing;
    }
    legendFrame = frame;
}

void ChartPlan::placeLegend() {
    if (!legendFrame) {
        return;
    }
    if (options_.legend.position == AnnotationPosition::Overlay) {
        // In the plot, not against its sides.
        const auto alignment = options_.legend.alignment.value_or(lightmorph::Point{});
        const auto within = [](double from, double length, double size, double alignment) {
            return from + legendMargin + (length - 2 * legendMargin - size) * alignment;
        };
        const auto size = legendFrame->size;
        legendFrame->origin = {
            within(viewport.origin.x, viewport.size.width, size.width, alignment.x),
            within(viewport.origin.y, viewport.size.height, size.height, alignment.y)
        };
    }
    for (auto &item : legendItems_) {
        still.push_back(moved(std::move(item), legendFrame->origin.x, legendFrame->origin.y));
    }
}
} // namespace morphglass::detail
