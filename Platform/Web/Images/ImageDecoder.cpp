//
//  Created by ktiays on 2026/11/10.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Source/Images/Internal/ImageDecoder.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string_view>
#include <utility>

// The browser decodes images only asynchronously, so the browser build decodes PNG and JPEG data
// itself with ThirdParty/stb, as the builds for Linux and Windows do. Pixels are taken as sRGB; embedded
// color profiles and gamma are ignored. libwebp reads WebP: the system's on Linux, where it has one, and one
// that the application carries on Windows (cmake/WebP.cmake). shortcut: the browser build has no WebP, whose
// decoder it would have to carry.
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Weverything"
#endif
#include <stb_image.h>
#if defined(__clang__)
#pragma clang diagnostic pop
#endif
#if MORPHGLASS_HAS_WEBP
#include <webp/decode.h>
#endif

namespace morphglass::detail {
namespace {
using StbiBuffer = std::unique_ptr<stbi_uc, void (*)(void *)>;

// Decoded pixels: top-down rows of premultiplied BGRA8, matching the native image decoder format.
class DecodedImageSource final : public lightmorph::ImageSource {
    public:
    DecodedImageSource(size_t width, size_t height, bool opaque, StbiBuffer pixels)
        : width_(width), height_(height), opaque_(opaque), pixels_(std::move(pixels)) {}

    lightmorph::Size pixelSize() const override {
        return {double(width_), double(height_)};
    }

    bool isOpaque() const override {
        return opaque_;
    }

    bool rasterize(
        size_t width, size_t height, lightmorph::Size contentSize, std::vector<uint8_t> &pixels
    ) const override {
        if (contentSize != pixelSize() || width < width_ || height < height_ || width > SIZE_MAX / 4 ||
            height > SIZE_MAX / (width * 4)) {
            return false;
        }
        if (width == width_ && height == height_) {
            pixels.resize(width * height * 4);
            std::memcpy(pixels.data(), pixels_.get(), width * height * 4);
            return true;
        }
        pixels.assign(width * height * 4, 0);
        for (size_t y = 0; y < height_; ++y) {
            std::memcpy(pixels.data() + y * width * 4, pixels_.get() + y * width_ * 4, width_ * 4);
        }
        return true;
    }

    bool readPixels(const PixelReader &read) const override {
        if (!read) {
            return false;
        }
        read({pixels_.get(), width_ * height_ * 4});
        return true;
    }

    bool rasterizeRegion(lightmorph::Rect region, std::vector<uint8_t> &pixels) const override {
        if (!(region.origin.x >= 0) || !(region.origin.y >= 0) || !(region.size.width >= 1) ||
            !(region.size.height >= 1) || region.origin.x + region.size.width > double(width_) ||
            region.origin.y + region.size.height > double(height_) ||
            region.origin.x != std::floor(region.origin.x) ||
            region.origin.y != std::floor(region.origin.y) ||
            region.size.width != std::floor(region.size.width) ||
            region.size.height != std::floor(region.size.height)) {
            return false;
        }
        const auto x = size_t(region.origin.x);
        const auto y = size_t(region.origin.y);
        const auto width = size_t(region.size.width);
        const auto height = size_t(region.size.height);
        pixels.resize(width * height * 4);
        for (size_t row = 0; row < height; ++row) {
            std::memcpy(
                pixels.data() + row * width * 4, pixels_.get() + ((y + row) * width_ + x) * 4, width * 4
            );
        }
        return true;
    }

    private:
    size_t width_;
    size_t height_;
    bool opaque_;
    StbiBuffer pixels_;
};

// The most that are decoded, with four bytes for each, before the picture is made smaller.
constexpr double mostDecodedPixels = 64.0 * 1024 * 1024;

// How a camera was held, from 1 to 8, which JPEG says beside the pixels (TIFF 6.0, tag 274): 1 is upright.
// shortcut: PNG and WebP can say it too, which cameras do not write.
int orientationOf(std::span<const uint8_t> data) {
    if (data.size() < 4 || data[0] != 0xff || data[1] != 0xd8) {
        return 1;
    }
    constexpr std::string_view signature("Exif\0\0", 6);
    for (size_t offset = 2; offset + 4 <= data.size() && data[offset] == 0xff && data[offset + 1] != 0xda;) {
        const size_t length = size_t(data[offset + 2]) << 8 | data[offset + 3];
        if (length < 2 || offset + 2 + length > data.size()) {
            return 1;
        }
        const auto segment = data.subspan(offset + 4, length - 2);
        const bool isExif = data[offset + 1] == 0xe1 && segment.size() >= signature.size() + 8 &&
                            std::equal(signature.begin(), signature.end(), segment.begin());
        offset += 2 + length;
        if (!isExif) {
            continue;
        }
        const auto tiff = segment.subspan(signature.size());
        const bool little = tiff[0] == 'I';
        const auto number = [&](size_t at, size_t bytes) {
            size_t value = 0;
            for (size_t index = 0; index < bytes; ++index) {
                value = value << 8 | tiff[little ? at + bytes - 1 - index : at + index];
            }
            return value;
        };
        const size_t directory = number(4, 4);
        if (directory > tiff.size() || tiff.size() - directory < 2) {
            return 1;
        }
        const size_t entries = std::min(number(directory, 2), (tiff.size() - directory - 2) / 12);
        for (size_t entry = 0; entry < entries; ++entry) {
            const size_t at = directory + 2 + entry * 12;
            if (number(at, 2) == 274) {
                const size_t orientation = number(at + 8, 2);
                return orientation >= 1 && orientation <= 8 ? static_cast<int>(orientation) : 1;
            }
        }
        return 1;
    }
    return 1;
}

// The mean of each square of `factor` pixels, in the same memory. What is left at the end of a row or a
// column is lost.
void shrink(uint8_t *pixels, size_t &width, size_t &height, size_t factor) {
    const size_t newWidth = width / factor;
    const size_t newHeight = height / factor;
    const size_t area = factor * factor;
    for (size_t y = 0; y < newHeight; ++y) {
        for (size_t x = 0; x < newWidth; ++x) {
            std::array<size_t, 4> sums{};
            for (size_t row = 0; row < factor; ++row) {
                const uint8_t *from = pixels + ((y * factor + row) * width + x * factor) * 4;
                for (size_t index = 0; index < factor * 4; ++index) {
                    sums[index % 4] += from[index];
                }
            }
            for (size_t channel = 0; channel < 4; ++channel) {
                pixels[(y * newWidth + x) * 4 + channel] = uint8_t((sums[channel] + area / 2) / area);
            }
        }
    }
    width = newWidth;
    height = newHeight;
}

// How many pixels a side are made one of a picture with more than are kept.
size_t shrinkFactor(size_t width, size_t height) {
    const auto factor = std::ceil(std::sqrt(double(width) * double(height) / mostImagePixels));
    return factor > 1 && double(std::min(width, height)) >= factor ? size_t(factor) : 1;
}

// Whether what a camera took with that orientation lies on its side.
bool swapsSides(int orientation) {
    return orientation >= 5;
}

// The pixels of what a camera took with that orientation, upright.
StbiBuffer turned(const uint8_t *pixels, size_t &width, size_t &height, int orientation) {
    const bool swaps = swapsSides(orientation);
    const size_t newWidth = swaps ? height : width;
    const size_t newHeight = swaps ? width : height;
    const bool fromRight = orientation == 2 || orientation == 3 || orientation == 7 || orientation == 8;
    const bool fromBottom = orientation == 3 || orientation == 4 || orientation == 6 || orientation == 7;
    StbiBuffer result(static_cast<stbi_uc *>(std::malloc(width * height * 4)), std::free);
    for (size_t y = 0; result && y < newHeight; ++y) {
        for (size_t x = 0; x < newWidth; ++x) {
            const size_t column = swaps ? y : x;
            const size_t row = swaps ? x : y;
            const size_t from =
                (fromBottom ? height - 1 - row : row) * width + (fromRight ? width - 1 - column : column);
            std::memcpy(result.get() + (y * newWidth + x) * 4, pixels + from * 4, 4);
        }
    }
    width = newWidth;
    height = newHeight;
    return result;
}

// What is kept of some premultiplied pixels.
std::shared_ptr<const lightmorph::ImageSource>
finished(StbiBuffer pixels, size_t width, size_t height, bool opaque, int orientation = 1) {
    if (const size_t factor = shrinkFactor(width, height); factor > 1) {
        shrink(pixels.get(), width, height, factor);
        if (void *smaller = std::realloc(pixels.get(), width * height * 4)) {
            static_cast<void>(pixels.release());
            pixels = StbiBuffer(static_cast<stbi_uc *>(smaller), std::free);
        }
    }
    if (orientation != 1) {
        pixels = turned(pixels.get(), width, height, orientation);
        if (!pixels) {
            return nullptr;
        }
    }
    return std::make_shared<DecodedImageSource>(width, height, opaque, std::move(pixels));
}

#if MORPHGLASS_HAS_WEBP
// Null for what is not a WebP, and for one that moves.
std::shared_ptr<const lightmorph::ImageSource> decodeWebP(std::span<const uint8_t> data) {
    WebPDecoderConfig config;
    if (!WebPInitDecoderConfig(&config) ||
        WebPGetFeatures(data.data(), data.size(), &config.input) != VP8_STATUS_OK ||
        config.input.has_animation || double(config.input.width) * config.input.height > mostDecodedPixels) {
        return nullptr;
    }
    const auto width = static_cast<size_t>(config.input.width);
    const auto height = static_cast<size_t>(config.input.height);
    StbiBuffer pixels(static_cast<stbi_uc *>(std::malloc(width * height * 4)), std::free);
    config.output.colorspace = MODE_bgrA;
    config.output.is_external_memory = 1;
    config.output.u.RGBA = {pixels.get(), static_cast<int>(width * 4), width * height * 4};
    if (!pixels || WebPDecode(data.data(), data.size(), &config) != VP8_STATUS_OK) {
        return nullptr;
    }
    return finished(std::move(pixels), width, height, !config.input.has_alpha);
}
#endif
} // namespace

std::shared_ptr<const lightmorph::ImageSource> decodeImage(std::span<const uint8_t> data) {
    if (data.empty() || data.size() > 64 * 1024 * 1024) {
        return nullptr;
    }
    int width = 0;
    int height = 0;
    int channels = 0;
    const auto length = static_cast<int>(data.size());
    if (!stbi_info_from_memory(data.data(), length, &width, &height, &channels) || width <= 0 ||
        height <= 0 || double(width) * double(height) > mostDecodedPixels) {
#if MORPHGLASS_HAS_WEBP
        return decodeWebP(data);
#else
        return nullptr;
#endif
    }
    stbi_uc *decoded = stbi_load_from_memory(data.data(), length, &width, &height, &channels, 4);
    if (!decoded) {
        return nullptr;
    }
    StbiBuffer pixels(decoded, std::free);
    const size_t count = size_t(width) * size_t(height);
    bool opaque = true;
    uint8_t *bytes = pixels.get();
    if (channels == 1 || channels == 3) {
        for (size_t index = 0; index < count; ++index) {
            uint32_t word = 0;
            std::memcpy(&word, bytes + index * 4, sizeof(word));
            word = (word & 0xFF00FF00u) | ((word & 0x00FF0000u) >> 16) | ((word & 0x000000FFu) << 16);
            std::memcpy(bytes + index * 4, &word, sizeof(word));
        }
    } else {
        for (size_t index = 0; index < count; ++index) {
            uint8_t *pixel = bytes + index * 4;
            const unsigned alpha = pixel[3];
            if (alpha == 255) {
                std::swap(pixel[0], pixel[2]);
            } else if (alpha == 0) {
                opaque = false;
                uint32_t zero = 0;
                std::memcpy(pixel, &zero, sizeof(zero));
            } else {
                opaque = false;
                const unsigned red = pixel[0] * alpha + 128;
                const unsigned green = pixel[1] * alpha + 128;
                const unsigned blue = pixel[2] * alpha + 128;
                pixel[0] = uint8_t((blue + (blue >> 8)) >> 8);
                pixel[1] = uint8_t((green + (green >> 8)) >> 8);
                pixel[2] = uint8_t((red + (red >> 8)) >> 8);
            }
        }
    }
    return finished(std::move(pixels), size_t(width), size_t(height), opaque, orientationOf(data));
}

std::optional<lightmorph::Size> opaqueImageSize(std::span<const uint8_t> data) {
    if (data.empty() || data.size() > 64 * 1024 * 1024) {
        return std::nullopt;
    }
    int width = 0;
    int height = 0;
    int channels = 0;
    int orientation = 1;
    if (stbi_info_from_memory(data.data(), static_cast<int>(data.size()), &width, &height, &channels)) {
        if (channels != 1 && channels != 3) {
            return std::nullopt;
        }
        orientation = orientationOf(data);
    } else {
#if MORPHGLASS_HAS_WEBP
        WebPBitstreamFeatures features;
        if (WebPGetFeatures(data.data(), data.size(), &features) != VP8_STATUS_OK || features.has_animation ||
            features.has_alpha) {
            return std::nullopt;
        }
        width = features.width;
        height = features.height;
#endif
    }
    if (width <= 0 || height <= 0 || double(width) * double(height) > mostDecodedPixels) {
        return std::nullopt;
    }
    const size_t factor = shrinkFactor(size_t(width), size_t(height));
    const lightmorph::Size size(double(size_t(width) / factor), double(size_t(height) / factor));
    return swapsSides(orientation) ? lightmorph::Size(size.height, size.width) : size;
}

// shortcut: stb decodes a JPEG whole. A decoder that halves it on the way, when these platforms need the
// time.
std::shared_ptr<const lightmorph::ImageSource> decodeHalvedImage(std::span<const uint8_t>, unsigned &) {
    return nullptr;
}
} // namespace morphglass::detail
