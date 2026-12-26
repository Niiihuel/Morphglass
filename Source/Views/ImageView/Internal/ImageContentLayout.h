//
//  Created by ktiays on 2026/9/27.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once
#include "Morphglass/Images/Image.h"
#include "Scene/Layer.h"
#include <memory>

namespace morphglass::detail {
class ImageContentLayout {
    public:
    static ImageContentLayout layoutForSource(
        const std::shared_ptr<const Image> &source,
        lightmorph::ContentGravity gravity,
        double preferredScale,
        lightmorph::Size size
    );

    // The layer contents; null when the image is not drawn at this size.
    const std::shared_ptr<lightmorph::ImageContent> &contents() const;

    // Shows the contents in `layer`. A layer that already shows the same pixels keeps them: a view that
    // changes its size every frame does not upload its image every frame.
    void applyTo(lightmorph::Layer &layer) const;

    bool hasContents() const;

    const lightmorph::AffineTransform &contentsTransform() const;

    double contentsScaleFactor() const;

    // The size the contents are drawn at, in points.
    lightmorph::Size renderSize() const;

    private:
    std::shared_ptr<lightmorph::ImageContent> contents_;
    lightmorph::AffineTransform contentsTransform_;
    double contentsScaleFactor_ = 1;
    lightmorph::Size renderSize_;
};
} // namespace morphglass::detail
