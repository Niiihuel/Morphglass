//
//  Created by ktiays on 2026/9/22.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Morphglass/Images/Image.h"
#include "Morphglass/Resources/ResourceBundle.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Source/Images/Internal/EncodedImageSource.h"
#include "Source/Images/Internal/ImageDecoder.h"
#include "Tests/Resources/ResourceArchiveWriter.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

using namespace morphglass;

namespace {
void require(bool condition, const char *message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

// A PNG of those rows, each after the byte of its filter, whose data is not compressed.
std::vector<uint8_t> makePNG(
    uint32_t width, uint32_t height, uint8_t bitDepth, uint8_t colorType, const std::vector<uint8_t> &rows
) {
    const auto number = [](std::vector<uint8_t> &out, uint32_t value) {
        for (const int shift : {24, 16, 8, 0}) {
            out.push_back(uint8_t(value >> shift));
        }
    };
    std::vector<uint8_t> data{0x78, 0x01};
    constexpr size_t blockSize = 65535;
    for (size_t start = 0; start < rows.size(); start += blockSize) {
        const size_t length = std::min(blockSize, rows.size() - start);
        data.push_back(start + length == rows.size());
        data.insert(
            data.end(), {uint8_t(length), uint8_t(length >> 8), uint8_t(~length), uint8_t(~length >> 8)}
        );
        data.insert(data.end(), rows.begin() + ptrdiff_t(start), rows.begin() + ptrdiff_t(start + length));
    }
    uint32_t low = 1;
    uint32_t high = 0;
    for (const uint8_t byte : rows) {
        low = (low + byte) % 65521;
        high = (high + low) % 65521;
    }
    number(data, high << 16 | low);
    std::vector<uint8_t> png{0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n'};
    const auto chunk = [&](std::string_view type, const std::vector<uint8_t> &content) {
        number(png, uint32_t(content.size()));
        const size_t start = png.size();
        png.insert(png.end(), type.begin(), type.end());
        png.insert(png.end(), content.begin(), content.end());
        uint32_t checksum = ~0u;
        for (size_t index = start; index < png.size(); ++index) {
            checksum ^= png[index];
            for (int bit = 0; bit < 8; ++bit) {
                checksum = checksum >> 1 ^ (checksum & 1 ? 0xedb88320 : 0);
            }
        }
        number(png, ~checksum);
    };
    std::vector<uint8_t> header;
    number(header, width);
    number(header, height);
    header.insert(header.end(), {bitDepth, colorType, 0, 0, 0});
    chunk("IHDR", header);
    chunk("IDAT", data);
    chunk("IEND", {});
    return png;
}

// A PNG of `width` x `height` opaque pixels whose red and green encode the row and blue the column.
std::vector<uint8_t> coordinatePNG(uint32_t width, uint32_t height) {
    std::vector<uint8_t> rows;
    for (uint32_t y = 0; y < height; ++y) {
        rows.push_back(0); // The row is not filtered.
        for (uint32_t x = 0; x < width; ++x) {
            rows.insert(rows.end(), {uint8_t(y), uint8_t(y >> 8), uint8_t(x), 255});
        }
    }
    return makePNG(width, height, 8, 6, rows);
}

// A photo is upright however the phone was held, and one of too many pixels is smaller and not refused.
void photos() {
    // Four grays, a third of white apart: the first two above the others.
    const std::vector<uint8_t> jpeg{
        0xff, 0xd8, 0xff, 0xe0, 0x00, 0x10, 0x4a, 0x46, 0x49, 0x46, 0x00, 0x01, 0x01, 0x00, 0x00, 0x01, 0x00,
        0x01, 0x00, 0x00, 0xff, 0xdb, 0x00, 0x43, 0x00, 0x03, 0x02, 0x02, 0x03, 0x02, 0x02, 0x03, 0x03, 0x03,
        0x03, 0x04, 0x03, 0x03, 0x04, 0x05, 0x08, 0x05, 0x05, 0x04, 0x04, 0x05, 0x0a, 0x07, 0x07, 0x06, 0x08,
        0x0c, 0x0a, 0x0c, 0x0c, 0x0b, 0x0a, 0x0b, 0x0b, 0x0d, 0x0e, 0x12, 0x10, 0x0d, 0x0e, 0x11, 0x0e, 0x0b,
        0x0b, 0x10, 0x16, 0x10, 0x11, 0x13, 0x14, 0x15, 0x15, 0x15, 0x0c, 0x0f, 0x17, 0x18, 0x16, 0x14, 0x18,
        0x12, 0x14, 0x15, 0x14, 0xff, 0xc0, 0x00, 0x0b, 0x08, 0x00, 0x10, 0x00, 0x20, 0x01, 0x01, 0x11, 0x00,
        0xff, 0xc4, 0x00, 0x16, 0x00, 0x01, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x08, 0x09, 0xff, 0xc4, 0x00, 0x14, 0x10, 0x01, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xff, 0xda, 0x00, 0x08, 0x01,
        0x01, 0x00, 0x00, 0x3f, 0x00, 0xca, 0xa1, 0x71, 0x0b, 0x8c, 0x5c, 0x63, 0xff, 0xd9
    };
    const std::array<std::array<int, 4>, 8> corners{
        {{0, 1, 2, 3},
         {1, 0, 3, 2},
         {3, 2, 1, 0},
         {2, 3, 0, 1},
         {0, 2, 1, 3},
         {2, 0, 3, 1},
         {3, 1, 2, 0},
         {1, 3, 0, 2}}
    };
    for (uint8_t orientation = 1; orientation <= 8; ++orientation) {
        // An Exif segment with that entry alone, in one order of bytes and in the other.
        const auto exif =
            orientation % 2
                ? std::vector<uint8_t>{0xff, 0xe1, 0, 34, 'E', 'x',         'i', 'f', 0, 0,  'M', 'M',
                                       0,    42,   0, 0,  0,   8,           0,   1,   1, 18, 0,   3,
                                       0,    0,    0, 1,  0,   orientation, 0,   0,   0, 0,  0,   0}
                : std::vector<uint8_t>{0xff, 0xe1, 0, 34, 'E',         'x', 'i', 'f', 0,  0, 'I', 'I',
                                       42,   0,    8, 0,  0,           0,   1,   0,   18, 1, 3,   0,
                                       1,    0,    0, 0,  orientation, 0,   0,   0,   0,  0, 0,   0};
        auto data = jpeg;
        data.insert(data.begin() + 2, exif.begin(), exif.end());
        const auto image = Image::fromData(data);
        const size_t width = orientation < 5 ? 32 : 16;
        const size_t height = 48 - width;
        const auto name = "A photo with orientation " + std::to_string(orientation);
        require(
            image && image->pixelSize() == lightmorph::Size{double(width), double(height)},
            (name + " has another size").c_str()
        );
        std::vector<uint8_t> pixels;
        require(
            image->source()->rasterize(width, height, image->pixelSize(), pixels),
            (name + " did not rasterize").c_str()
        );
        const auto gray = [&](size_t x, size_t y) { return (pixels[(y * width + x) * 4] + 42) / 85; };
        const std::array drawn{
            gray(3, 3), gray(width - 4, 3), gray(3, height - 4), gray(width - 4, height - 4)
        };
        require(drawn == corners[orientation - 1], (name + " is not upright").c_str());
        data.resize(20);
        require(!Image::fromData(data), "Half a photo was accepted");
    }

    std::vector<uint8_t> rows((5000 / 8 + 1) * 4000, 0xff);
    for (size_t row = 0; row < 4000; ++row) {
        rows[row * (5000 / 8 + 1)] = 0;
    }
    const auto large = Image::fromData(makePNG(5000, 4000, 1, 0, rows));
    require(large != nullptr, "A picture of 20 million pixels was refused");
    const auto [width, height] = large->pixelSize();
    require(
        width * height <= 16 * 1024 * 1024 && width >= 2500 && std::abs(width / height - 1.25) < 0.001,
        "A large picture has another size"
    );
    std::vector<uint8_t> pixels;
    require(
        large->source()->rasterizeRegion({width - 1, height - 1, 1, 1}, pixels) &&
            pixels == std::vector<uint8_t>(4, 255),
        "A large picture has other pixels"
    );
}

// The rows of `region` cut from a whole top-down BGRA8 raster `width` pixels wide.
std::vector<uint8_t> cut(const std::vector<uint8_t> &whole, size_t width, lightmorph::Rect region) {
    std::vector<uint8_t> pixels;
    for (size_t row = 0; row < size_t(region.size.height); ++row) {
        const auto begin = whole.begin() +
                           ptrdiff_t(((size_t(region.origin.y) + row) * width + size_t(region.origin.x)) * 4);
        pixels.insert(pixels.end(), begin, begin + ptrdiff_t(size_t(region.size.width) * 4));
    }
    return pixels;
}

// Counts which rasterization Lightmorph's calls reach, forwarding to a solid source.
class CountingSource final : public lightmorph::ImageSource {
    public:
    lightmorph::Size pixelSize() const override {
        return {40, 3000};
    }

    bool
    rasterize(size_t width, size_t height, lightmorph::Size, std::vector<uint8_t> &pixels) const override {
        ++wholeRequests;
        pixels.assign(width * height * 4, 200);
        return true;
    }

    bool rasterizeRegion(lightmorph::Rect region, std::vector<uint8_t> &pixels) const override {
        ++regionRequests;
        pixels.assign(size_t(region.size.width) * size_t(region.size.height) * 4, 200);
        return true;
    }

    mutable int wholeRequests = 0;
    mutable int regionRequests = 0;
};

// A decoded image draws a region from its decoded pixels, and a tint draws its source's region:
// neither rasterizes the whole image for a region Lightmorph asks for.
void imageRegions() {
    const auto png = coordinatePNG(300, 6000);
    const auto image = Image::fromData(png);
    require(image && image->pixelSize() == lightmorph::Size{300, 6000}, "The tall PNG did not decode");
    std::vector<uint8_t> whole;
    require(image->source()->rasterize(300, 6000, {300, 6000}, whole), "The tall PNG did not rasterize");
    std::vector<uint8_t> pixels;
    for (const lightmorph::Rect region :
         {lightmorph::Rect{0, 0, 300, 6000},
          lightmorph::Rect{0, 0, 300, 1800},
          lightmorph::Rect{0, 2999, 300, 1800},
          lightmorph::Rect{0, 4200, 300, 1800},
          lightmorph::Rect{17, 5999, 283, 1},
          lightmorph::Rect{299, 0, 1, 6000}}) {
        require(image->source()->rasterizeRegion(region, pixels), "A decoded region was not drawn");
        require(pixels == cut(whole, 300, region), "A decoded region differs from the whole image");
    }
    require(
        !image->source()->rasterizeRegion({0, 5000, 300, 1001}, pixels) &&
            !image->source()->rasterizeRegion({0.5, 0, 10, 10}, pixels) &&
            !image->source()->rasterizeRegion({0, 0, 0, 10}, pixels),
        "A decoded region outside the image or of partial pixels was drawn"
    );
    auto counting = std::make_shared<CountingSource>();
    const auto tinted = Image::fromSource(counting)->withTintColor({0, 1, 0, 1});
    require(tinted->source()->rasterizeRegion({0, 1000, 40, 600}, pixels), "A tinted region was not drawn");
    require(
        counting->regionRequests == 1 && counting->wholeRequests == 0,
        "A tinted region rasterized the whole source"
    );
    require(
        pixels.size() == 40 * 600 * 4 && pixels[1] == 200 && pixels[0] == 0 && pixels[3] == 200,
        "A tinted region was not tinted"
    );
}
#if MORPHGLASS_TESTS_EXPECT_WEBP
// A WebP of 2 x 2: red, blue, half a green and nothing.
void webP() {
    std::vector<uint8_t> data{0x52, 0x49, 0x46, 0x46, 0x32, 0x00, 0x00, 0x00, 0x57, 0x45, 0x42, 0x50,
                              0x56, 0x50, 0x38, 0x4c, 0x26, 0x00, 0x00, 0x00, 0x2f, 0x01, 0x40, 0x00,
                              0x10, 0x1f, 0x30, 0xff, 0x02, 0x82, 0x22, 0xff, 0x47, 0x13, 0x10, 0x14,
                              0xf9, 0x3f, 0x9a, 0x80, 0xa0, 0xe8, 0xba, 0xe5, 0x02, 0x78, 0x67, 0x82,
                              0x82, 0xb4, 0x0d, 0x58, 0xd4, 0xdd, 0x88, 0xfe, 0xc7, 0x03};
    const auto image = Image::fromData(data);
    require(image && image->pixelSize() == lightmorph::Size{2, 2}, "The WebP did not decode");
    std::vector<uint8_t> pixels;
    require(!image->source()->isOpaque(), "The WebP lost its transparency");
    require(image->source()->rasterize(2, 2, {2, 2}, pixels), "The WebP did not rasterize");
    require(
        pixels == std::vector<uint8_t>{0, 0, 255, 255, 255, 0, 0, 255, 0, 128, 0, 128, 0, 0, 0, 0},
        "The WebP has other pixels"
    );
    data.resize(data.size() - 12);
    require(!Image::fromData(data), "Half a WebP was accepted");
}
#endif
// A picture keeps what it came as: its pixels leave memory and are the same when they come back.
void decodedPixels() {
    using morphglass::detail::EncodedImageSource;
    morphglass::detail::discardDecodedImages();
    // One bit for each pixel, which are 32 once it is decoded.
    const auto bits = [](uint32_t width, uint32_t height) {
        const size_t row = width / 8 + 1;
        std::vector<uint8_t> rows(row * height);
        for (size_t index = 0; index < rows.size(); ++index) {
            rows[index] = index % row ? uint8_t(index * 37 >> 3) : 0;
        }
        return makePNG(width, height, 1, 0, rows);
    };
    const auto png = bits(1200, 1000);
    std::vector<std::shared_ptr<const Image>> images;
    for (size_t index = 0; index < 12; ++index) {
        images.push_back(Image::fromData(png));
        require(images.back() != nullptr, "The picture did not decode");
        require(
            morphglass::detail::decodedImageBytes() <= EncodedImageSource::mostDecodedBytes,
            "The decoded pictures take more than they may"
        );
    }
    std::vector<uint8_t> first;
    std::vector<uint8_t> again;
    require(images.front()->source()->rasterize(1200, 1000, {1200, 1000}, first), "It did not come back");
    bool read = false;
    require(
        images.front()->source()->readPixels([&](std::span<const uint8_t> pixels) {
            morphglass::detail::discardDecodedImages();
            read = std::ranges::equal(pixels, first);
        }) &&
            read,
        "The pixels did not last through the read"
    );
    require(morphglass::detail::decodedImageBytes() == 0, "Decoded pictures were left");
    require(
        images.front()->source()->rasterize(1200, 1000, {1200, 1000}, again) && first == again,
        "It came back with other pixels"
    );
    require(
        morphglass::detail::decodedImageBytes() == 1200 * 1000 * 4 &&
            images.front()->source()->rasterizeRegion({7, 11, 40, 30}, again) &&
            again == cut(first, 1200, {7, 11, 40, 30}),
        "A region has other pixels"
    );
    // Halved, it is the mean of what it stands for.
    std::vector<uint8_t> halved;
    require(
        images.front()->source()->drawsHalved() && images.front()->source()->rasterizeHalved(2, halved) &&
            halved.size() == size_t(300) * 250 * 4,
        "It was not halved"
    );
    unsigned sum = 0;
    for (size_t index = 0; index < 16; ++index) {
        sum += first[((8 + index / 4) * 1200 + 20 + index % 4) * 4];
    }
    require(halved[(2 * 300 + 5) * 4] == (sum + 8) / 16, "A halved pixel is not the mean of its own");
    images.clear();
    require(morphglass::detail::decodedImageBytes() == 0, "A picture that is gone left its pixels");

    // An application's own is not decoded until its pixels are asked for, and is the same one.
    const auto trusted = EncodedImageSource::create(nullptr, png, true);
    require(
        trusted && trusted->isOpaque() && trusted->pixelSize() == lightmorph::Size{1200, 1000},
        "Its header is wrong"
    );
#if !defined(__APPLE__)
    require(morphglass::detail::decodedImageBytes() == 0, "It was decoded before anyone asked");
#endif
    require(trusted->rasterize(1200, 1000, {1200, 1000}, again) && first == again, "Its pixels are others");

    // Decoded ahead by another thread, whether it has not begun, is at it or is done, it is the same.
    std::vector<uint8_t> trustedHalved;
    require(trusted->rasterizeHalved(2, trustedHalved) && trustedHalved == halved, "It was halved otherwise");
    for (int round = 0; round < 60; ++round) {
        morphglass::detail::discardDecodedImages();
        const auto ahead = std::static_pointer_cast<const EncodedImageSource>(trusted);
        for (const unsigned times : {2u, 0u, 2u, 1u}) {
            ahead->willRasterizeHalved(times);
        }
        // One that goes away while it is decoded, or waits for it.
        std::static_pointer_cast<const EncodedImageSource>(EncodedImageSource::create(nullptr, png, true))
            ->willRasterizeHalved(round % 3);
        std::this_thread::sleep_for(std::chrono::microseconds(round * 200));
        require(ahead->rasterizeHalved(2, again) && again == halved, "Decoded ahead, it has other pixels");
        require(
            ahead->rasterize(1200, 1000, {1200, 1000}, again) && again == first,
            "Decoded ahead, the whole one has other pixels"
        );
    }
    morphglass::detail::discardDecodedImages();
#if !defined(__EMSCRIPTEN__)
    // What was decoded ahead goes at rest, and is decoded again with the next that is asked for.
    const auto waitForPixels = [] {
        for (int attempt = 0; attempt < 5000 && morphglass::detail::decodedImageBytes() == 0; ++attempt) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        return morphglass::detail::decodedImageBytes() > 0;
    };
    trusted->willRasterizeHalved(2);
    require(waitForPixels(), "Nothing was decoded ahead");
    morphglass::detail::discardDecodedImages();
    require(morphglass::detail::decodedImageBytes() == 0, "What was decoded ahead stays at rest");
    trusted->willRasterizeHalved(2);
    require(waitForPixels(), "Nothing was decoded ahead after a rest");
    require(trusted->rasterizeHalved(2, again) && again == halved, "After a rest it has other pixels");
    morphglass::detail::discardDecodedImages();
#endif

    // Two photos of more than the limit take turns, as in a transition, without being decoded each time.
    const std::array photos{Image::fromData(bits(3000, 2000)), Image::fromData(bits(3000, 2000))};
    require(
        photos[0] && photos[1] && morphglass::detail::decodedImageBytes() == size_t(2) * 3000 * 2000 * 4,
        "The last two pictures did not stay"
    );
}
} // namespace

int main() {
    try {
#if MORPHGLASS_TESTS_EXPECT_WEBP
        webP();
#endif
        photos();
        // A 1 x 2 PNG: an opaque red row above an opaque blue row.
        const std::vector<uint8_t> twoRows{0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00,
                                           0x0d, 0x49, 0x48, 0x44, 0x52, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00,
                                           0x00, 0x02, 0x08, 0x06, 0x00, 0x00, 0x00, 0x99, 0x81, 0xb6, 0x27,
                                           0x00, 0x00, 0x00, 0x11, 0x49, 0x44, 0x41, 0x54, 0x78, 0x9c, 0x63,
                                           0xf8, 0xcf, 0xc0, 0x00, 0x44, 0x0c, 0xff, 0xff, 0x03, 0x00, 0x11,
                                           0xf8, 0x03, 0xfd, 0x75, 0x02, 0x2e, 0x48, 0x00, 0x00, 0x00, 0x00,
                                           0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82};
        const auto oriented = Image::fromData(twoRows);
        require(oriented && oriented->pixelSize() == lightmorph::Size{1, 2}, "Two-row image decode failed");
        std::vector<uint8_t> decoded;
        require(oriented->source()->rasterize(1, 2, {1, 2}, decoded), "Two-row image rasterization failed");
        // BGRA8, first row first: the decoder keeps the file's top row at the top.
        require(decoded[2] == 255 && decoded[0] == 0, "Decoded images must keep their top row first");
        require(decoded[4] == 255 && decoded[6] == 0, "Decoded images must keep their bottom row last");
        const auto &bundle = ResourceBundle::builtIn();
        // The built-in archive has only the scale 3 variant; lower requests select it.
        auto image = Image::named("Switch/Track", bundle, ImageSymbolConfiguration::withDisplayScale(2));
        require(
            image && image->scale() == 3 && image->pixelSize() == lightmorph::Size{1890, 3} &&
                image->size() == lightmorph::Size{630, 1},
            "Image pixel/point size mismatch"
        );
        require(
            Image::named("Switch/Track", bundle, ImageSymbolConfiguration::withDisplayScale(4)) == image,
            "Live named images do not share decoded storage"
        );
        require(Image::named("Switch/Track", bundle) == image, "The default display scale did not select 3");
        require(!Image::named("missing", bundle), "Missing resource produced an image");
        require(!image->isSymbolImage() && !image->hasBaseline(), "A bitmap reported symbol properties");
        require(!Image::fromData({}) && !Image::fromData(twoRows, 0), "Invalid data or scale accepted");
        const std::vector<uint8_t> bad = {0, 1, 2};
        require(
            !Image::fromData(bad) && !Image::fromFile("/definitely-missing-morphglass-image.png"),
            "Invalid encoded image accepted"
        );
        const auto variants = ResourceBundle::fromData(
            testing::writeArchive(
                {testing::archiveImage("sample", 1, twoRows), testing::archiveImage("sample", 3, twoRows)}
            )
        );
        require(variants != nullptr, "A valid image archive was rejected");
        const auto sample = [&](double scale) {
            return Image::named("sample", *variants, ImageSymbolConfiguration::withDisplayScale(scale));
        };
        require(
            sample(1)->scale() == 1 && sample(2)->scale() == 3 && sample(4)->scale() == 3,
            "Scale variant selection failed"
        );
        require(!sample(std::numeric_limits<double>::quiet_NaN()), "Non-finite scale accepted");
        require(
            !ResourceBundle::fromData(
                testing::writeArchive(
                    {testing::archiveImage("same", 1, twoRows), testing::archiveImage("same", 1, twoRows)}
                )
            ),
            "Duplicate resource identity accepted"
        );
        auto content = image->makeContent();
        std::vector<uint8_t> pixels;
        require(content->copyPixels(1890, 3, pixels), "Decoded image did not rasterize");
        // Green fades to transparent above the separate gray base. BGRA is premultiplied.
        require(pixels[1] > 190 && pixels[3] == 255, "On plateau was not decoded in BGRA order");
        const size_t off = (1890 - 1) * 4;
        require(pixels[off + 3] == 0 && pixels[off + 1] == 0, "Off plateau was not transparent");
        const size_t middle = 945 * 4;
        require(
            pixels[middle + 3] > 120 && pixels[middle + 3] < 136 && pixels[middle + 1] > 90 &&
                pixels[middle + 1] < 110,
            "Gradient alpha was not premultiplied"
        );
        auto view = std::make_shared<ImageView>(image);
        require(view->sizeThatFits({1, 1}) == image->size(), "ImageView lost intrinsic image size");
        view->setFrame({10, 20, 630, 31});
        auto original = view->layer()->content();
        require(original != nullptr, "ImageView did not draw its image");
        view->setFrame({50, 20, 630, 31});
        require(view->layer()->content() == original, "Moving an image replaced its raster content");
        view->setImage(image);
        require(view->layer()->content() == original, "Setting the same image invalidated content");
        view->setFrame({50, 20, 315, 62});
        view->layoutIfNeeded();
        require(view->layer()->content() == original, "Resizing an image view replaced its raster content");
        view->setImage(nullptr);
        require(
            !view->layer()->content() && view->sizeThatFits({}) == lightmorph::Size{},
            "Clearing an image left content"
        );
        const auto other = std::make_shared<ImageView>(image);
        view->setImage(image);
        for (const auto &each : {view, other}) {
            each->setFrame({0, 0, 630, 31});
            each->layoutIfNeeded();
        }
        require(
            view->layer()->content() && view->layer()->content() == other->layer()->content(),
            "The views that show an image do not share it"
        );
        auto second = image->makeContent();
        second->setScale(2);
        require(content->scale() == 3 && image->scale() == 3, "Mutable display state escaped into Image");
        std::shared_ptr<const Image> survivor;
        {
            auto temporary = ResourceBundle::fromData(
                testing::writeArchive({testing::archiveImage("temporary", 3, twoRows)})
            );
            survivor = Image::named("temporary", *temporary);
        }
        require(
            survivor && survivor->makeContent()->copyPixels(1, 2, pixels),
            "Image depended on destroyed resource bytes"
        );
        // Tinting replaces color and keeps coverage; the rendering mode follows the request.
        const auto tinted = oriented->withTintColor({0, 1, 0, 0.5f});
        require(
            tinted->renderingMode() == ImageRenderingMode::AlwaysOriginal && !tinted->rendersAsTemplate(),
            "A tinted image kept a template rendering mode"
        );
        require(tinted->source()->rasterize(1, 2, {1, 2}, decoded), "A tinted image did not rasterize");
        require(
            decoded[0] == 0 && decoded[1] == 128 && decoded[2] == 0 && decoded[3] == 128 && decoded[5] == 128,
            "Tinting did not write the premultiplied color at the source alpha"
        );
        const auto templated = oriented->withRenderingMode(ImageRenderingMode::AlwaysTemplate);
        require(
            templated->rendersAsTemplate() && templated->source() == oriented->source() &&
                oriented->withRenderingMode(ImageRenderingMode::Automatic) == oriented,
            "Rendering mode copies must share pixels and return the image for its own mode"
        );
        auto tintedView = std::make_shared<ImageView>(templated);
        tintedView->setFrame({0, 0, templated->size().width, templated->size().height});
        const auto untintedContent = tintedView->layer()->content();
        tintedView->setTintColor(Color{1, 0, 0, 1});
        require(
            tintedView->image() == templated && tintedView->layer()->content() != untintedContent,
            "ImageView did not tint a template image"
        );
        imageRegions();
        decodedPixels();
        std::cout << "Image and resource tests passed\n";
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
