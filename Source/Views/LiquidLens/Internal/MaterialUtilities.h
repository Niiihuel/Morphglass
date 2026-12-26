//
//  Created by ktiays on 2026/9/22.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once
#include "Scene/SDFLayer.h"
#include "Scene/Color.h"
#include "Scene/ImageContent.h"

namespace morphglass::detail::liquidLens {
void setGeometry(const std::shared_ptr<lightmorph::Layer> &layer, lightmorph::Rect rect);

/// An SDF layer under `parent` with no effect yet; `configureField` gives it its one element.
std::shared_ptr<lightmorph::SDFLayer> field(const std::shared_ptr<lightmorph::Layer> &parent);

/// Places the field's element, the lens's continuous capsule of `size`, 24 pt inside the field.
void configureField(const std::shared_ptr<lightmorph::SDFLayer> &field, lightmorph::Size size);

/// A 4 x 4 pt image of one premultiplied color. Stretched over a layer by content gravity it is a
/// solid fill whose raster never depends on the layer's size, so a resizing layer keeps its atlas
/// slot instead of re-rasterizing a path every frame.
class SolidImageSource final : public lightmorph::ImageSource {
    public:
    explicit SolidImageSource(lightmorph::Color color) : color_(color) {}

    lightmorph::Color color() const {
        return color_;
    }

    lightmorph::Size pixelSize() const override {
        return {4, 4};
    }

    bool rasterize(
        size_t width, size_t height, lightmorph::Size contentSize, std::vector<uint8_t> &pixels
    ) const override;

    private:
    lightmorph::Color color_;
};

std::shared_ptr<lightmorph::ImageContent> solidContent(lightmorph::Color color);
} // namespace morphglass::detail::liquidLens
