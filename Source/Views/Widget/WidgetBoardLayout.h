//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/Widget/Widget.h"
#include <optional>
#include <string>
#include <vector>

namespace morphglass::detail::widget {
// Measured on macOS 27. A small widget and the gap to the next one, and that gap.
inline constexpr double place = 180;
inline constexpr double gap = 16;
// How near a place beside others a widget has to be to go to it.
inline constexpr double attraction = place / 2;

// As the menus and the gallery call it.
std::string nameOf(WidgetFamily family);

// The places beside others, in line with their grid, that are free and inside the area, from the nearest to
// `frame`. In an empty area it is the first one.
std::vector<lightmorph::Rect> freePlaces(
    const lightmorph::Rect &frame, const std::vector<lightmorph::Rect> &others, const lightmorph::Rect &area
);

// Where a widget that is dropped at `frame` goes: to a place beside others when it is near one or over
// another widget, or it stays there. None when it would be over another and there is no place left.
struct Landing {
    lightmorph::Rect frame;
    bool isPlace = false;
};

std::optional<Landing> landing(
    const lightmorph::Rect &frame, const std::vector<lightmorph::Rect> &others, const lightmorph::Rect &area
);

// The places of a column of widgets, from its corner: two small ones to a row, and the others alone in
// theirs.
std::vector<lightmorph::Rect> columnPlaces(const std::vector<WidgetFamily> &families);

// Where in the order of a column a widget whose middle is at `point` goes: before the one that is there when
// it is away, or after all of them.
size_t columnIndex(const std::vector<WidgetFamily> &families, lightmorph::Point point);
} // namespace morphglass::detail::widget
