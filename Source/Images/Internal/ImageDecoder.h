//
//  Created by ktiays on 2026/9/22.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once
#include "Scene/ImageContent.h"
#include <optional>
#include <span>

namespace morphglass::detail {
// The most pixels that are kept of a picture. One that has more, such as a phone's photo of 48 million, is
// made smaller.
inline constexpr double mostImagePixels = 16.0 * 1024 * 1024;

// The first picture of encoded data, upright: a phone writes the way it was held beside the pixels.
std::shared_ptr<const lightmorph::ImageSource> decodeImage(std::span<const uint8_t> data);

// The size of the picture that `decodeImage` makes of the data, as what comes before its pixels tells it.
// Null for one that may be transparent, which only its pixels tell, and for what is not a picture.
std::optional<lightmorph::Size> opaqueImageSize(std::span<const uint8_t> data);

// The picture with each side halved, as many of the `times` times as the decoder does for less than what it
// takes to decode it whole: `times` is left with the others. Null when that is none.
std::shared_ptr<const lightmorph::ImageSource>
decodeHalvedImage(std::span<const uint8_t> data, unsigned &times);
} // namespace morphglass::detail
