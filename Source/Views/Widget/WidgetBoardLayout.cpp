//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Source/Views/Widget/WidgetBoardLayout.h"
#include "Morphglass/Text/Localization/Localization.h"
#include <algorithm>
#include <limits>
#include <cmath>

namespace morphglass::detail::widget {
namespace {
using lightmorph::Rect;

double end(double origin, double length) {
    return origin + length;
}

// Whether they are nearer than the gap, which neighbors on the grid are not.
bool overlaps(const Rect &a, const Rect &b) {
    constexpr double room = gap - 0.5;
    return a.origin.x < end(b.origin.x, b.size.width) + room &&
           b.origin.x < end(a.origin.x, a.size.width) + room &&
           a.origin.y < end(b.origin.y, b.size.height) + room &&
           b.origin.y < end(a.origin.y, a.size.height) + room;
}

bool isFree(const Rect &frame, const std::vector<Rect> &others, const Rect &area) {
    return frame.origin.x >= area.origin.x && frame.origin.y >= area.origin.y &&
           end(frame.origin.x, frame.size.width) <= end(area.origin.x, area.size.width) &&
           end(frame.origin.y, frame.size.height) <= end(area.origin.y, area.size.height) &&
           std::ranges::none_of(others, [&](const auto &other) { return overlaps(frame, other); });
}

double distance(const Rect &a, const Rect &b) {
    return std::hypot(a.origin.x - b.origin.x, a.origin.y - b.origin.y);
}

int places(double length) {
    return int(std::lround((length + gap) / place));
}
} // namespace

std::string nameOf(WidgetFamily family) {
    switch (family) {
        case WidgetFamily::Small:
            return Localization::text("Small");
        case WidgetFamily::Medium:
            return Localization::text("Medium");
        case WidgetFamily::Large:
            return Localization::text("Large");
        case WidgetFamily::ExtraLarge:
            return Localization::text("Extra Large");
        default:
            return Localization::text("Extra Large Portrait");
    }
}

std::vector<Rect> freePlaces(const Rect &frame, const std::vector<Rect> &others, const Rect &area) {
    std::vector<Rect> result;
    const auto add = [&](double x, double y) {
        const Rect candidate{x, y, frame.size.width, frame.size.height};
        if (isFree(candidate, others, area) && std::ranges::find(result, candidate) == result.end()) {
            result.push_back(candidate);
        }
    };
    if (others.empty()) {
        add(area.origin.x, area.origin.y);
    }
    const int columns = places(frame.size.width);
    const int rows = places(frame.size.height);
    for (const auto &other : others) {
        const auto at = [&](int column, int row) {
            add(other.origin.x + column * place, other.origin.y + row * place);
        };
        const int otherColumns = places(other.size.width);
        const int otherRows = places(other.size.height);
        // A part of one side at least is beside it.
        for (int row = 1 - rows; row < otherRows; ++row) {
            at(-columns, row);
            at(otherColumns, row);
        }
        for (int column = 1 - columns; column < otherColumns; ++column) {
            at(column, -rows);
            at(column, otherRows);
        }
    }
    std::ranges::stable_sort(result, {}, [&](const auto &candidate) { return distance(candidate, frame); });
    return result;
}

std::optional<Landing> landing(const Rect &frame, const std::vector<Rect> &others, const Rect &area) {
    const auto candidates = freePlaces(frame, others, area);
    const bool isOver =
        std::ranges::any_of(others, [&](const auto &other) { return overlaps(frame, other); });
    if (!candidates.empty() && (isOver || distance(candidates.front(), frame) <= attraction)) {
        return Landing{candidates.front(), true};
    }
    if (isOver) {
        return std::nullopt;
    }
    auto inside = frame;
    const auto keep = [](double origin, double length, double start, double room) {
        return std::clamp(origin, start, std::max(start, start + room - length));
    };
    inside.origin.x = keep(frame.origin.x, frame.size.width, area.origin.x, area.size.width);
    inside.origin.y = keep(frame.origin.y, frame.size.height, area.origin.y, area.size.height);
    // At the edge it may be over one that it was not over before.
    return isFree(inside, others, area) ? std::optional(Landing{inside, false}) : std::nullopt;
}

std::vector<Rect> columnPlaces(const std::vector<WidgetFamily> &families) {
    std::vector<Rect> result;
    double top = 0;
    bool isHalf = false;
    for (const auto family : families) {
        const auto size = sizeOfWidget(family);
        const bool isSmall = family == WidgetFamily::Small;
        if (isHalf && !isSmall) {
            top += place;
            isHalf = false;
        }
        result.push_back({isHalf ? place : 0, top, size.width, size.height});
        isHalf = isSmall && !isHalf;
        if (!isHalf) {
            top += size.height + gap;
        }
    }
    return result;
}

size_t columnIndex(const std::vector<WidgetFamily> &families, WidgetFamily family, const Rect &frame) {
    size_t best = 0;
    double nearest = std::numeric_limits<double>::max();
    for (size_t index = 0; index <= families.size(); ++index) {
        auto order = families;
        order.insert(order.begin() + std::ptrdiff_t(index), family);
        const auto there = columnPlaces(order)[index].origin;
        const double away = std::hypot(there.x - frame.origin.x, there.y - frame.origin.y);
        if (away < nearest) {
            nearest = away;
            best = index;
        }
    }
    return best;
}
} // namespace morphglass::detail::widget
