//
//  Created by ktiays on 2026/9/22.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once
#include "Scene/ImageContent.h"
#include <algorithm>
#include <vector>

namespace morphglass::detail {
// Premultiplied BGRA8 pixels kept in memory.
class PixelImageSource final : public lightmorph::ImageSource {
    public:
    PixelImageSource(lightmorph::Size size, std::vector<uint8_t> pixels, bool opaque = false)
        : size_(size), pixels_(std::move(pixels)), opaque_(opaque) {}

    lightmorph::Size pixelSize() const override {
        return size_;
    }

    bool isOpaque() const override {
        return opaque_;
    }

    bool
    rasterize(size_t width, size_t height, lightmorph::Size, std::vector<uint8_t> &output) const override {
        const auto sourceWidth = static_cast<size_t>(size_.width);
        const auto sourceHeight = static_cast<size_t>(size_.height);
        if (width == 0 || height == 0 || width > 16384 || height > 16384 || width > 16777216 / height) {
            return false;
        }
        if (width == sourceWidth && height == sourceHeight) {
            output = pixels_;
            return true;
        }
        output.resize(width * height * 4);
        for (size_t y = 0; y < height; ++y) {
            for (size_t x = 0; x < width; ++x) {
                const size_t source =
                    ((y * sourceHeight / height) * sourceWidth + x * sourceWidth / width) * 4;
                std::copy_n(pixels_.data() + source, 4, output.data() + (y * width + x) * 4);
            }
        }
        return true;
    }

    private:
    lightmorph::Size size_;
    std::vector<uint8_t> pixels_;
    bool opaque_;
};
} // namespace morphglass::detail
