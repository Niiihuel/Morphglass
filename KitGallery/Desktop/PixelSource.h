//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Scene/ImageContent.h"
#include <cstring>
#include <vector>

// Pixels drawn once: top-down rows of premultiplied BGRA8.
class PixelSource final : public lightmorph::ImageSource {
    public:
    PixelSource(size_t width, size_t height, std::vector<uint8_t> pixels)
        : width_(width), height_(height), pixels_(std::move(pixels)) {}

    lightmorph::Size pixelSize() const override {
        return {double(width_), double(height_)};
    }

    bool rasterize(
        size_t width, size_t height, lightmorph::Size contentSize, std::vector<uint8_t> &pixels
    ) const override {
        if (contentSize != pixelSize() || width < width_ || height < height_) {
            return false;
        }
        pixels.assign(width * height * 4, 0);
        for (size_t row = 0; row < height_; ++row) {
            std::memcpy(pixels.data() + row * width * 4, pixels_.data() + row * width_ * 4, width_ * 4);
        }
        return true;
    }

    private:
    size_t width_;
    size_t height_;
    std::vector<uint8_t> pixels_;
};
