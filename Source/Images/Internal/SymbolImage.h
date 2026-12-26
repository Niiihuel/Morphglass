//
//  Created by ktiays on 2026/9/25.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once
#include "Morphglass/Images/Image.h"
#include "Morphglass/Resources/ResourceBundle.h"
#include <optional>
#include <string>
#include <vector>

namespace morphglass::detail {
// What a symbol image was resolved from, so it can be resolved again with another
// configuration or tint.
struct SymbolImageDescription {
    static constexpr double defaultPointSize = 17;

    std::shared_ptr<const ResourceBundle> bundle;
    std::string name;
    ImageSymbolConfiguration configuration;
    std::optional<lightmorph::Color> tint;

    // Null when `name` is not a symbol in `bundle`, the configuration is invalid or the
    // platform cannot rasterize vector glyphs. Live images are shared through the bundle.
    static std::shared_ptr<const Image> image(
        std::shared_ptr<const ResourceBundle> bundle,
        std::string_view name,
        const ImageSymbolConfiguration &configuration,
        std::optional<lightmorph::Color> tint
    );

    // The filled variant of a symbol image, or the same image without one.
    static std::shared_ptr<const Image> filled(const std::shared_ptr<const Image> &image);

    // A symbol image divided in the shapes that do not touch, each in an image of the same size: from the
    // left, or from the bottom when they are around one center. `fixed` first ones belong together.
    struct Parts {
        std::vector<std::shared_ptr<const Image>> images;
        size_t fixed = 0;
    };

    static Parts parts(const Image &image);
};
} // namespace morphglass::detail
