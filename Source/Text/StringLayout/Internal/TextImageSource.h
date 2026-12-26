//
//  Created by ktiays on 2026/9/25.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Scene/ImageContent.h"
#include "Typeset/TextLayout.h"
#include <memory>
#include <vector>

namespace morphglass::detail {
// A band behind the text of a run or a line over it, in the layout's coordinates.
struct TextDecoration {
    typeset::Point origin;
    typeset::Size size;
    typeset::Color color;
    bool isBehind = false;
};

// Hands laid-out text to Lightmorph without drawing it in advance: it keeps the finished layout, and
// draws the pixels Lightmorph asks for when it asks, the whole canvas or one region of it. The lines are
// set once, so no region changes wrapping, truncation or baselines. Drawing runs on the thread that
// created the layout; on another thread it fails.
class TextImageSource final : public lightmorph::ImageSource {
    public:
    TextImageSource(
        std::shared_ptr<const typeset::TextLayout> layout,
        typeset::Size canvasSize,
        double scale,
        typeset::Point offset,
        typeset::PixelSize pixelSize,
        std::vector<TextDecoration> decorations
    )
        : layout_(std::move(layout)), canvasSize_(canvasSize), scale_(scale), offset_(offset),
          pixelSize_(pixelSize), decorations_(std::move(decorations)) {}

    lightmorph::Size pixelSize() const override;

    bool rasterize(
        size_t width, size_t height, lightmorph::Size contentSize, std::vector<uint8_t> &pixels
    ) const override;

    bool rasterizeRegion(lightmorph::Rect region, std::vector<uint8_t> &pixels) const override;

    // True: a commit for a render thread draws the whole canvas while it is built, on the
    // creating thread, and the render thread uploads those pixels.
    bool rasterizesOnOwningThread() const override;

    private:
    // Draws the decorations into the pixels of a region of the canvas, which hold its text.
    void decorate(std::vector<uint8_t> &pixels, const typeset::PixelRect &region) const;

    std::shared_ptr<const typeset::TextLayout> layout_;
    typeset::Size canvasSize_;
    double scale_;
    typeset::Point offset_;
    typeset::PixelSize pixelSize_;
    std::vector<TextDecoration> decorations_;
};
} // namespace morphglass::detail
