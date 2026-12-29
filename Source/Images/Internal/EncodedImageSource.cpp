//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Images/Internal/EncodedImageSource.h"
#include "Source/Images/Internal/ImageDecoder.h"
#include <algorithm>
#include <list>
#include <mutex>

namespace morphglass::detail {
namespace {
struct Decoded {
    const EncodedImageSource *source;
    std::shared_ptr<const lightmorph::ImageSource> pixels;
    size_t bytes;
};

// The pixels that are kept, those asked for last first.
struct DecodedImages {
    std::mutex mutex;
    std::list<Decoded> entries;
    size_t bytes = 0;

    auto find(const EncodedImageSource *source) {
        return std::find_if(entries.begin(), entries.end(), [source](const Decoded &entry) {
            return entry.source == source;
        });
    }
};

DecodedImages &decodedImages() {
    // Never destroyed: a static image may outlive it.
    static auto &images = *new DecodedImages;
    return images;
}

size_t pixelBytes(lightmorph::Size size) {
    return static_cast<size_t>(size.width) * static_cast<size_t>(size.height) * 4;
}
} // namespace

std::shared_ptr<const lightmorph::ImageSource>
EncodedImageSource::create(std::shared_ptr<const void> owner, std::span<const uint8_t> data, bool isTrusted) {
    // Icons stay decoded: they are many, and small.
    const auto isLarge = [data](lightmorph::Size size) {
        constexpr size_t smallBytes = 256 * 1024;
        return pixelBytes(size) > std::max(smallBytes, data.size() * 2);
    };
    if (const auto size = isTrusted ? opaqueImageSize(data) : std::nullopt; size && isLarge(*size)) {
        return std::shared_ptr<const EncodedImageSource>(
            new EncodedImageSource(std::move(owner), data, *size, true)
        );
    }
    auto decoded = decodeImage(data);
    if (!decoded || !isLarge(decoded->pixelSize())) {
        return decoded;
    }
    const std::shared_ptr<const EncodedImageSource> source(
        new EncodedImageSource(std::move(owner), data, decoded->pixelSize(), decoded->isOpaque())
    );
    source->keep(std::move(decoded));
    return source;
}

EncodedImageSource::EncodedImageSource(
    std::shared_ptr<const void> owner, std::span<const uint8_t> data, lightmorph::Size size, bool opaque
)
    : owner_(std::move(owner)), data_(data), size_(size), opaque_(opaque) {}

EncodedImageSource::~EncodedImageSource() {
    auto &images = decodedImages();
    std::lock_guard lock(images.mutex);
    if (const auto entry = images.find(this); entry != images.entries.end()) {
        images.bytes -= entry->bytes;
        images.entries.erase(entry);
    }
}

lightmorph::Size EncodedImageSource::pixelSize() const {
    return size_;
}

bool EncodedImageSource::isOpaque() const {
    return opaque_;
}

bool EncodedImageSource::drawsHalved() const {
    return true;
}

bool EncodedImageSource::rasterize(
    size_t width, size_t height, lightmorph::Size contentSize, std::vector<uint8_t> &pixels
) const {
    const auto source = decoded();
    return source && source->rasterize(width, height, contentSize, pixels);
}

bool EncodedImageSource::rasterizeRegion(lightmorph::Rect region, std::vector<uint8_t> &pixels) const {
    const auto source = decoded();
    return source && source->rasterizeRegion(region, pixels);
}

bool EncodedImageSource::rasterizeHalved(unsigned times, std::vector<uint8_t> &pixels) const {
    unsigned left = times;
    if (const auto smaller = decodeHalvedImage(data_, left)) {
        return smaller->rasterizeHalved(left, pixels);
    }
    const auto source = decoded();
    return source && source->rasterizeHalved(times, pixels);
}

std::shared_ptr<const lightmorph::ImageSource> EncodedImageSource::decoded() const {
    auto &images = decodedImages();
    {
        std::lock_guard lock(images.mutex);
        if (const auto entry = images.find(this); entry != images.entries.end()) {
            images.entries.splice(images.entries.begin(), images.entries, entry);
            return entry->pixels;
        }
    }
    // Two threads that ask at once both decode it, which only takes time.
    auto pixels = decodeImage(data_);
    if (pixels) {
        keep(pixels);
    }
    return pixels;
}

void EncodedImageSource::keep(std::shared_ptr<const lightmorph::ImageSource> decoded) const {
    const size_t bytes = pixelBytes(size_);
    auto &images = decodedImages();
    std::list<Decoded> dropped; // Freed after the lock.
    std::lock_guard lock(images.mutex);
    if (images.find(this) != images.entries.end()) {
        return;
    }
    images.entries.push_front({this, std::move(decoded), bytes});
    images.bytes += bytes;
    // The last two stay whatever they take: a transition between two photos asks for both in each frame.
    while (images.bytes > mostDecodedBytes && images.entries.size() > 2) {
        images.bytes -= images.entries.back().bytes;
        dropped.splice(dropped.begin(), images.entries, std::prev(images.entries.end()));
    }
}

size_t decodedImageBytes() {
    auto &images = decodedImages();
    std::lock_guard lock(images.mutex);
    return images.bytes;
}

void discardDecodedImages() {
    std::list<Decoded> dropped;
    auto &images = decodedImages();
    std::lock_guard lock(images.mutex);
    dropped.swap(images.entries);
    images.bytes = 0;
}
} // namespace morphglass::detail
