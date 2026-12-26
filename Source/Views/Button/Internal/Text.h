//
//  Created by ktiays on 2026/9/22.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once
#include "Morphglass/Images/Image.h"
#include "Morphglass/Text/Font/Font.h"
#include "Scene/Color.h"
#include <string_view>

namespace morphglass::detail::button {
// The typographic size of a button label before rounding to display pixels.
lightmorph::Size measureText(
    std::string_view text, double fontSize, FontWeight weight, size_t lines, const std::optional<Font> &font
);
} // namespace morphglass::detail::button
