//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Colors/Color.h"
#include "Morphglass/Traits/TraitCollection.h"

namespace morphglass::detail {
inline bool isTelevision(const TraitCollection &traits) {
    return traits.userInterfaceIdiom == UserInterfaceIdiom::TV;
}

// Measured in tvOS 26, in the points of its scene.
namespace television {
inline constexpr double rowHeight = 66;
inline constexpr double rowSpacing = 14;
inline constexpr double rowCornerRadius = rowHeight / 2;
inline constexpr double sidebarRowSpacing = 10;
// From the edge of a row to its text.
inline constexpr double rowMargin = 20;
inline constexpr double groupedRowMargin = 30;

// The mark of the choice in a bar without the focus is this far from its edges, which the focus brings
// closer.
inline constexpr double barHeight = 68;
inline constexpr double barItemInset = 9;
inline constexpr double barItemSpacing = 5;
inline constexpr double barItemMargin = 30;

// A navigation bar, whose title is a little above the middle of its buttons.
inline constexpr double navigationBarHeight = 85;
inline constexpr double navigationButtonHeight = 70;
inline constexpr double navigationButtonTop = 2;
inline constexpr double navigationTitleRise = 6;
inline constexpr double navigationColumnMargin = 24;

// What is behind a row or a control without the focus.
inline Color fillColor() {
    static const Color color = Color::dynamic([](const TraitCollection &traits) {
        const bool dark = traits.userInterfaceStyle == UserInterfaceStyle::Dark;
        return dark ? Color(1, 1, 1, 0.1f) : Color(0, 0, 0, 0.06f);
    });
    return color;
}
} // namespace television
} // namespace morphglass::detail
