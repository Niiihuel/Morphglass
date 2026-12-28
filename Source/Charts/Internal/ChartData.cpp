//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Charts/Internal/ChartData.h"
#include "Source/Charts/Internal/Moments.h"
#include "Source/Charts/Internal/PositionScale.h"
#include <algorithm>
#include <map>

namespace morphglass::detail {
namespace {
bool fills(const ChartMark &mark) {
    return mark.kind == ChartMarkKind::Bar || mark.kind == ChartMarkKind::Area;
}

// Whether the values of a bar or an area go up. Those of numbers on both sides do.
bool goesUp(const ChartMark &mark, const ChartSide &x, const ChartSide &y) {
    if (mark.xStart || mark.xEnd) {
        return false;
    }
    if (mark.yStart || mark.yEnd) {
        return true;
    }
    if (y.empty() || x.empty()) {
        return x.empty();
    }
    const auto isPlace = [](const ChartSide &side) { return side.category || side.areMoments; };
    return !isPlace(y);
}

std::string text(const Plottable &value) {
    if (const auto *name = value.category()) {
        return *name;
    }
    return value ? std::to_string(amount(value).value_or(0)) : std::string();
}

std::string text(const ChartSide &side) {
    if (side.category) {
        return *side.category;
    }
    return side.amounts ? std::to_string(side.amounts->first) : std::string();
}

// Puts the pieces of one place one on the other.
void stack(const std::vector<ChartPiece *> &group, MarkStackingMethod method) {
    const auto valueOf = [](ChartPiece &piece) -> std::pair<double, double> & {
        return *(piece.isVertical ? piece.y : piece.x).amounts;
    };
    double positive = 0;
    double negative = 0;
    for (auto *piece : group) {
        auto &ends = valueOf(*piece);
        const double value = ends.second;
        auto &sum = value < 0 ? negative : positive;
        ends = {sum, sum + value};
        sum += value;
    }
    const auto last = [&](bool isNegative) {
        const auto found = std::ranges::find_if(group.rbegin(), group.rend(), [&](auto *piece) {
            const auto [from, to] = valueOf(*piece);
            return isNegative ? to < from : to > from;
        });
        return found == group.rend() ? nullptr : *found;
    };
    for (auto *piece : group) {
        piece->roundsEnd = piece == last(false) || piece == last(true);
    }
    const double total = positive - negative;
    if (method == MarkStackingMethod::Standard || total == 0) {
        return;
    }
    for (auto *piece : group) {
        auto &[from, to] = valueOf(*piece);
        if (method == MarkStackingMethod::Normalized) {
            // Of a hundred.
            from *= 100 / total;
            to *= 100 / total;
        } else {
            from -= (positive + negative) / 2;
            to -= (positive + negative) / 2;
        }
    }
}
} // namespace

ChartSide side(const PlottableValue &value, const PlottableValue &start, const PlottableValue &end) {
    ChartSide result;
    if (start || end) {
        const auto from = amount(start.value);
        const auto to = amount(end.value);
        if (from || to) {
            result.amounts = {from.value_or(*to), to.value_or(*from)};
        }
        result.areMoments = start.value.moment() || end.value.moment();
        result.areWhole = (!start || start.value.isWhole()) && (!end || end.value.isWhole());
        return result;
    }
    if (const auto *name = value.value.category()) {
        result.category = *name;
    } else if (const auto *when = value.value.moment(); when && value.unit) {
        const auto first = startOf(*when, *value.unit, CalendarLocale::current().firstWeekday);
        result.amounts = {secondsOf(first), secondsOf(adding(first, *value.unit, 1))};
        result.areMoments = true;
        result.isUnit = true;
    } else if (const auto number = amount(value.value)) {
        result.amounts = {*number, *number};
        result.areMoments = when;
        result.areWhole = value.value.isWhole();
    }
    return result;
}

std::vector<Plottable>
differentValues(const std::vector<ChartMark> &marks, PlottableValue ChartMark::*property) {
    std::vector<Plottable> result;
    for (const auto &mark : marks) {
        const auto &value = (mark.*property).value;
        if (value && std::ranges::find(result, value) == result.end()) {
            result.push_back(value);
        }
    }
    return result;
}

std::vector<ChartPiece> chartPieces(const std::vector<ChartMark> &marks) {
    std::vector<ChartPiece> pieces;
    pieces.reserve(marks.size());
    const auto positions = differentValues(marks, &ChartMark::positionBy);
    // Of each kind, place and turn among those side by side.
    std::map<std::string, std::vector<ChartPiece *>> groups;
    for (size_t index = 0; index < marks.size(); ++index) {
        const auto &mark = marks[index];
        auto &piece = pieces.emplace_back();
        piece.mark = &mark;
        piece.index = index;
        piece.x = side(mark.x, mark.xStart, mark.xEnd);
        piece.y = side(mark.y, mark.yStart, mark.yEnd);
        piece.isVertical = goesUp(mark, piece.x, piece.y);
        if (mark.positionBy) {
            piece.positions = positions.size();
            piece.position =
                static_cast<size_t>(std::ranges::find(positions, mark.positionBy.value) - positions.begin());
        }
        if (mark.kind == ChartMarkKind::Line || mark.kind == ChartMarkKind::Area) {
            if (mark.series) {
                piece.series = text(mark.series.value);
            } else {
                // Unlike a category, a number that gives a color does not part a line.
                for (const auto *value : {&mark.foregroundStyleBy, &mark.symbolBy, &mark.lineStyleBy}) {
                    piece.series += (value->value.category() ? *value->value.category() : "") + "\n";
                }
            }
        }
        if (!fills(mark) || mark.function) {
            continue;
        }
        auto &values = piece.isVertical ? piece.y : piece.x;
        const bool hasEnds = piece.isVertical ? mark.yStart || mark.yEnd : mark.xStart || mark.xEnd;
        if (!values.amounts || hasEnds) {
            piece.roundsStart = true;
            continue;
        }
        values.amounts->first = 0;
        if (mark.stacking != MarkStackingMethod::Unstacked) {
            groups
                [std::to_string(static_cast<int>(mark.kind)) + (piece.isVertical ? "|" : "-") +
                 std::to_string(piece.position) + "|" + text(piece.isVertical ? piece.x : piece.y)]
                    .push_back(&piece);
        }
    }
    for (const auto &[place, group] : groups) {
        stack(group, group.front()->mark->stacking);
    }
    return pieces;
}
} // namespace morphglass::detail
