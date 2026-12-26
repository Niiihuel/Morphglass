//
//  Created by ktiays on 2026/9/25.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once
#include "Scene/Color.h"
#include "Scene/ImageContent.h"

namespace morphglass::detail {
// Replaces premultiplied BGRA8 pixels with `color` at each pixel's alpha.
void tintCoverage(std::vector<uint8_t> &pixels, lightmorph::Color color);

// Draws another source's coverage in one color: every pixel becomes the color at the source
// pixel's alpha.
class TintedImageSource final : public lightmorph::ImageSource {
    public:
    TintedImageSource(std::shared_ptr<const lightmorph::ImageSource> source, lightmorph::Color color);

    lightmorph::Size pixelSize() const override;
    bool rasterize(
        size_t width, size_t height, lightmorph::Size contentSize, std::vector<uint8_t> &pixels
    ) const override;
    // The wrapped source's region, tinted: the tint depends on each pixel's coverage alone.
    bool rasterizeRegion(lightmorph::Rect region, std::vector<uint8_t> &pixels) const override;
    // The wrapped source's requirement.
    bool rasterizesOnOwningThread() const override;

    private:
    std::shared_ptr<const lightmorph::ImageSource> source_;
    lightmorph::Color color_;
};
} // namespace morphglass::detail
