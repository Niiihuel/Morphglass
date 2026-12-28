//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Source/Views/ShapeView/PathDrawing.h"
#include "Morphglass/Images/Image.h"
#include "Morphglass/Text/StringLayout/StringLayout.h"
#include <memory>
#include <optional>
#include <variant>
#include <vector>

namespace morphglass::detail {
// The drawings of a canvas in the order they were made, each in a layer. A canvas that draws again takes the
// layers it had for the same kind of drawing in the same place.
class CanvasGroup {
    public:
    // An image or a text.
    struct Content {
        std::shared_ptr<lightmorph::Layer> layer;
        std::shared_ptr<const Image> image;
        std::optional<AttributedString> text;
        std::shared_ptr<const StringLayout> layout;
        lightmorph::Size constraint;
        double scale = 0;
    };

    // A plain layer.
    struct Box {
        std::shared_ptr<lightmorph::Layer> layer;
    };

    struct Nested {
        std::unique_ptr<CanvasGroup> group;
        std::shared_ptr<lightmorph::ShapeLayer> mask;
        // Zero is a layer that is no clip.
        size_t clip = 0;
    };

    explicit CanvasGroup(std::shared_ptr<lightmorph::Layer> layer) : layer_(std::move(layer)) {}

    const std::shared_ptr<lightmorph::Layer> &layer() const {
        return layer_;
    }

    void begin() {
        used_ = 0;
    }

    // Removes what was not drawn this time.
    void end();

    // Where the next drawing is among the sublayers.
    size_t index() const {
        return used_ - 1;
    }

    PathDrawing &path();

    Content &content();

    lightmorph::Layer &box();

    CanvasGroup &nested(lightmorph::Size size);

    // The group of a clip goes on while nothing else is drawn after it.
    CanvasGroup &clipped(
        size_t clip, const lightmorph::Path &path, lightmorph::path::FillRule rule, lightmorph::Size size
    );

    private:
    using Entry = std::variant<PathDrawing, Content, Box, Nested>;

    template <typename T> T &next();

    static void remove(Entry &entry);

    std::shared_ptr<lightmorph::Layer> layer_;
    std::vector<Entry> entries_;
    size_t used_ = 0;
};
} // namespace morphglass::detail
