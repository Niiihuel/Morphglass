//
//  Created by ktiays on 2026/9/25.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Morphglass/Images/Image.h"
#include "Morphglass/Text/AttributedString/AttributedString.h"
#include "Morphglass/Traits/TraitCollection.h"
#include "Typeset/TextLayout.h"
#include <memory>
#include <vector>

namespace morphglass {
namespace detail {
struct TextDecoration;
}

// An attributed string laid out into lines for one trait collection: colors are resolved against
// the traits and Typeset performs the line layout. Measurement and drawing share the laid-out
// lines. Immutable.
class StringLayout {
    public:
    // Attributes a run leaves out come from the defaults, and then from the 17-point system font and
    // the label color. `previous`, that of the text before an edit, only makes it take less.
    static std::shared_ptr<const StringLayout> create(
        const AttributedString &string,
        const TraitCollection &traits,
        const typeset::LayoutConstraints &constraints = {},
        const TextAttributes &defaults = {},
        const StringLayout *previous = nullptr
    );

    ~StringLayout();

    lightmorph::Size size() const;

    const std::vector<typeset::LineMetrics> &lines() const;

    bool isTruncated() const;

    bool isOverflowing() const;

    const typeset::TextLayout &typesetLayout() const {
        return *layout_;
    }

    // The lines drawn into a transparent image of this size in points, at this scale, moved by the
    // offset. The image keeps this layout and draws only when Lightmorph asks for its pixels: the whole
    // canvas, or for a canvas too large for Lightmorph's shared atlas, the region its draws show. It draws
    // on the thread that asks.
    std::shared_ptr<const Image>
    image(lightmorph::Size canvasSize, double scale, lightmorph::Point offset = {}) const;

    private:
    explicit StringLayout(std::shared_ptr<const typeset::TextLayout> layout);

    std::shared_ptr<const typeset::TextLayout> layout_;
    std::vector<detail::TextDecoration> decorations_;
};
} // namespace morphglass
