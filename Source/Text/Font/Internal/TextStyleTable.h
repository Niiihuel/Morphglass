//
//  Created by ktiays on 2026/9/25.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Morphglass/Text/Font/Font.h"

namespace morphglass::detail::font {
struct TextStyleFont {
    double pointSize;
    // The distance between baselines (lineHeight + leading).
    double lineSpacing;
    FontWeight weight;
};

// The font of a text style at a content size category; Unspecified is Large. The weight is the
// regular legibility weight's. A television has sizes of its own, the same at every category.
TextStyleFont textStyleFont(
    FontTextStyle style,
    ContentSizeCategory category,
    UserInterfaceIdiom idiom = UserInterfaceIdiom::Unspecified
);
} // namespace morphglass::detail::font
