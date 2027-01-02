//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Images/Internal/EncodedImageSource.h"
#include "Source/Images/Internal/ImageDecoder.h"
#include <algorithm>
#include <condition_variable>
#include <list>
#include <mutex>
#include <thread>
#include <utility>

namespace morphglass::detail {
namespace {
struct Decoded {
    const EncodedImageSource *source;
    std::shared_ptr<const lightmorph::ImageSource> pixels;
    size_t bytes;
};

// What `willRasterizeHalved` was told of.
struct Ahead {
    enum class State { Waiting, Decoding, Ready };

    const EncodedImageSource *source;
    unsigned times;
    State state = State::Waiting;
    std::vector<uint8_t> pixels;
};

// The pixels that are kept, those asked for last first.
struct DecodedImages {
    std::mutex mutex;
    std::list<Decoded> entries;
    size_t bytes = 0;
    // Those asked for last are last.
    std::list<Ahead> ahead;
    size_t aheadBytes = 0;
    std::condition_variable aheadChanged;
    bool hasThread = false;
    // Nothing moves: what was let go is decoded again once something is asked for.
    bool rests = false;

    auto findAhead(const EncodedImageSource *source, unsigned times) {
        return std::find_if(ahead.begin(), ahead.end(), [=](const Ahead &entry) {
            return entry.source == source && entry.times == times;
        });
    }

    void drop(std::list<Ahead>::iterator entry, std::list<Ahead> &dropped) {
        aheadBytes -= entry->pixels.size();
        dropped.splice(dropped.end(), ahead, entry);
    }

    void wake() {
        rests = false;
        aheadChanged.notify_all();
    }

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
    images.ahead.remove_if([&](const Ahead &entry) {
        images.aheadBytes -= entry.source == this ? entry.pixels.size() : 0;
        return entry.source == this;
    });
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

bool EncodedImageSource::readPixels(const PixelReader &read) const {
    // Keep the source alive even if the cache is emptied while the caller reads it.
    const auto source = decoded();
    return source && source->readPixels(read);
}

bool EncodedImageSource::rasterizeHalved(unsigned times, std::vector<uint8_t> &pixels) const {
    return takeAhead(times, pixels) || halve(times, pixels);
}

bool EncodedImageSource::halve(unsigned times, std::vector<uint8_t> &pixels) const {
    unsigned left = times;
    if (const auto smaller = decodeHalvedImage(data_, left)) {
        return smaller->rasterizeHalved(left, pixels);
    }
    const auto source = decode();
    return source && source->rasterizeHalved(times, pixels);
}

void EncodedImageSource::willRasterizeHalved([[maybe_unused]] unsigned times) const {
#if !defined(__EMSCRIPTEN__)
    auto &images = decodedImages();
    std::list<Ahead> dropped; // Let go after the lock.
    std::lock_guard lock(images.mutex);
    if (images.findAhead(this, times) == images.ahead.end()) {
        images.ahead.push_back({this, times});
    }
    // A fast scroll has left the first ones behind.
    constexpr size_t mostAhead = 16;
    if (images.ahead.size() > mostAhead) {
        images.drop(
            std::find_if(
                images.ahead.begin(),
                images.ahead.end(),
                [](const Ahead &entry) { return entry.state != Ahead::State::Decoding; }
            ),
            dropped
        );
    }
    if (!images.hasThread) {
        // It never ends: Android wants a thread that has called Java to say so before it does.
        std::thread(decodeWaiting).detach();
        images.hasThread = true;
    }
    images.wake();
#endif
}

void EncodedImageSource::decodeWaiting() {
    auto &images = decodedImages();
    std::unique_lock lock(images.mutex);
    while (true) {
        // The last one first: the thread that draws starts with the first of those that show at once.
        const auto last = std::find_if(images.ahead.rbegin(), images.ahead.rend(), [](const Ahead &entry) {
            return entry.state == Ahead::State::Waiting;
        });
        if (images.rests || last == images.ahead.rend()) {
            images.aheadChanged.wait(lock);
            continue;
        }
        const auto next = std::prev(last.base());
        auto source = next->source->weak_from_this().lock();
        if (!source) {
            images.ahead.erase(next); // Its destructor waits for the lock.
            continue;
        }
        next->state = Ahead::State::Decoding;
        lock.unlock();
        std::vector<uint8_t> pixels;
        // The whole picture stays among those that are kept.
        const bool made = next->times == 0 ? source->decode() != nullptr : source->halve(next->times, pixels);
        std::list<Ahead> dropped;
        lock.lock();
        next->state = Ahead::State::Ready;
        next->pixels = std::move(pixels);
        images.aheadBytes += next->pixels.size();
        if (!made) {
            images.drop(next, dropped);
        }
        while (images.aheadBytes > mostAheadBytes) {
            const auto oldest =
                std::find_if(images.ahead.begin(), images.ahead.end(), [](const Ahead &entry) {
                    return !entry.pixels.empty();
                });
            images.drop(oldest, dropped);
        }
        images.aheadChanged.notify_all();
        const bool rests = images.rests;
        lock.unlock();
        source.reset();
        dropped.clear();
        if (rests) {
            discardDecodedImages();
        }
        lock.lock();
    }
}

bool EncodedImageSource::takeAhead(unsigned times, std::vector<uint8_t> &pixels) const {
    auto &images = decodedImages();
    std::list<Ahead> taken; // Let go after the lock.
    std::unique_lock lock(images.mutex);
    images.wake();
    auto entry = images.findAhead(this, times);
    while (entry != images.ahead.end() && entry->state == Ahead::State::Decoding) {
        images.aheadChanged.wait(lock);
        entry = images.findAhead(this, times);
    }
    if (entry == images.ahead.end()) {
        return false;
    }
    images.drop(entry, taken);
    pixels = std::move(entry->pixels);
    return entry->state == Ahead::State::Ready;
}

std::shared_ptr<const lightmorph::ImageSource> EncodedImageSource::decoded() const {
    std::vector<uint8_t> none;
    takeAhead(0, none);
    return decode();
}

std::shared_ptr<const lightmorph::ImageSource> EncodedImageSource::decode() const {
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
    while (images.bytes + images.aheadBytes > mostDecodedBytes && images.entries.size() > 2) {
        images.bytes -= images.entries.back().bytes;
        dropped.splice(dropped.begin(), images.entries, std::prev(images.entries.end()));
    }
}

size_t decodedImageBytes() {
    auto &images = decodedImages();
    std::lock_guard lock(images.mutex);
    return images.bytes + images.aheadBytes;
}

void discardDecodedImages() {
    std::list<Decoded> dropped;
    std::vector<std::vector<uint8_t>> droppedAhead;
    auto &images = decodedImages();
    std::lock_guard lock(images.mutex);
    dropped.swap(images.entries);
    images.bytes = 0;
    images.rests = true;
    for (Ahead &entry : images.ahead) {
        if (entry.state == Ahead::State::Ready) {
            droppedAhead.push_back(std::exchange(entry.pixels, {}));
            entry.state = Ahead::State::Waiting;
        }
    }
    images.aheadBytes = 0;
}
} // namespace morphglass::detail
