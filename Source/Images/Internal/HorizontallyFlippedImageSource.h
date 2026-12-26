//
//  Created by ktiays on 2026/9/27.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once
#include "Scene/ImageContent.h"

namespace morphglass::detail {
// Draws another image source mirrored left to right.
class HorizontallyFlippedImageSource final : public lightmorph::ImageSource {
    public:
    explicit HorizontallyFlippedImageSource(std::shared_ptr<const lightmorph::ImageSource> source);

    // The source mirrored once more: a flipped source's own source, otherwise a flipped wrapper.
    static std::shared_ptr<const lightmorph::ImageSource>
    flipping(std::shared_ptr<const lightmorph::ImageSource> source);

    lightmorph::Size pixelSize() const override;
    bool rasterize(
        size_t width, size_t height, lightmorph::Size contentSize, std::vector<uint8_t> &pixels
    ) const override;
    // The wrapped source's mirrored region, mirrored.
    bool rasterizeRegion(lightmorph::Rect region, std::vector<uint8_t> &pixels) const override;
    // The wrapped source's requirement.
    bool rasterizesOnOwningThread() const override;

    private:
    std::shared_ptr<const lightmorph::ImageSource> source_;
};
} // namespace morphglass::detail
