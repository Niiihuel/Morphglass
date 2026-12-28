//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Images/Image.h"
#include <string>

namespace morphglass::detail {
// The 94 x 54 point template a TabBarItem draws: the image above the title, or either one centered alone.
std::shared_ptr<lightmorph::ImageContent> tabItemContent(
    const std::shared_ptr<const Image> &image, const std::string &title, bool selected, double displayScale
);

// The width of the image there.
double tabItemImageWidth(const std::shared_ptr<const Image> &image, double displayScale);

// Of an item in the lower bar at the top of a wide window, which has the title, or the image in its place. In
// that of a television the image is before the title.
double topTabItemWidth(
    const std::shared_ptr<const Image> &image,
    const std::string &title,
    double displayScale,
    bool television = false
);

// Its template, as wide as that.
std::shared_ptr<lightmorph::ImageContent> topTabItemContent(
    const std::shared_ptr<const Image> &image,
    const std::string &title,
    bool selected,
    double displayScale,
    bool television = false
);
} // namespace morphglass::detail
