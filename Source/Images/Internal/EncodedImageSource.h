//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once
#include "Scene/ImageContent.h"
#include <memory>
#include <span>

namespace morphglass::detail {
// A picture that is kept as it came, compressed. A photo of 1920 x 1280 takes nine megabytes once it is
// decoded, and Lightmorph asks for its pixels once, to put them in a texture: only the pictures drawn last
// keep theirs, up to `mostDecodedBytes` among all, and none does once nothing moves (`discardDecodedImages`).
// One that is asked for its pixels later is decoded again, on the thread that asks, unless another did it
// ahead (`willRasterizeHalved`).
class EncodedImageSource final : public lightmorph::ImageSource,
                                 public std::enable_shared_from_this<EncodedImageSource> {
    public:
    static constexpr size_t mostDecodedBytes = 32 * 1024 * 1024;
    // What the halved pictures that were decoded ahead and nobody has drawn yet take at most.
    static constexpr size_t mostAheadBytes = 16 * 1024 * 1024;

    // The picture of `data`, which `owner` keeps alive, or what the decoder makes of it when there is nothing
    // to save. Null for what cannot be decoded, which is found by doing it unless the data `isTrusted`, as an
    // application's own resources are.
    static std::shared_ptr<const lightmorph::ImageSource>
    create(std::shared_ptr<const void> owner, std::span<const uint8_t> data, bool isTrusted = false);
    ~EncodedImageSource() override;

    lightmorph::Size pixelSize() const override;
    bool isOpaque() const override;
    bool drawsHalved() const override;
    bool rasterize(
        size_t width, size_t height, lightmorph::Size contentSize, std::vector<uint8_t> &pixels
    ) const override;
    bool rasterizeRegion(lightmorph::Rect region, std::vector<uint8_t> &pixels) const override;
    bool readPixels(const PixelReader &read) const override;
    bool rasterizeHalved(unsigned times, std::vector<uint8_t> &pixels) const override;

    // Has another thread decode it, or the whole picture for zero times. Who asks for the pixels before it is
    // done waits for it, and who does before it has started decodes them. The web has no other thread: there
    // it does nothing.
    void willRasterizeHalved(unsigned times) const override;

    private:
    EncodedImageSource(
        std::shared_ptr<const void> owner, std::span<const uint8_t> data, lightmorph::Size size, bool opaque
    );
    static void decodeWaiting();
    bool takeAhead(unsigned times, std::vector<uint8_t> &pixels) const;
    bool halve(unsigned times, std::vector<uint8_t> &pixels) const;
    std::shared_ptr<const lightmorph::ImageSource> decoded() const;
    std::shared_ptr<const lightmorph::ImageSource> decode() const;
    void keep(std::shared_ptr<const lightmorph::ImageSource> decoded) const;

    std::shared_ptr<const void> owner_;
    std::span<const uint8_t> data_;
    lightmorph::Size size_;
    bool opaque_;
};

// What the decoded pixels that are kept take, in bytes.
size_t decodedImageBytes();
// Lets go of all of them. Any thread may ask. Those that were decoded ahead are again once a picture is asked
// for its pixels, as when a scroll goes on.
void discardDecodedImages();
} // namespace morphglass::detail
