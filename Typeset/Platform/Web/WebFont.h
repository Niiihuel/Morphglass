//
//  Created by ktiays on 2026/11/10.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Typeset/Font.h"
#include "Typeset/Platform/Web/CanvasText.h"
#include <optional>

namespace typeset {
// A font of the browser and Linux builds: a family at a size, weight and slant, drawn and measured by the
// canvas.
struct Font::Storage {
    // Empty for the system UI family.
    std::string family;
    double pointSize = 17;
    FontWeight weight = FontWeight::Regular;
    bool italic = false;
    std::optional<double> leading;
    int canvasFont = -1;

    int font() const {
        return canvasFont;
    }

    detail::canvas::FontMetrics fontMetrics() const {
        auto metrics = detail::canvas::fontMetrics(canvasFont);
        if (family.empty()) {
            // The lines of San Francisco, whatever font stands in for it: layouts come out as Apple's.
            metrics.ascent = pointSize * 1950 / 2048;
            metrics.descent = pointSize * 494 / 2048;
        }
        return metrics;
    }
};

namespace detail {
// The storage of a browser font, which `platformFont()` exposes.
inline const Font::Storage &webFont(const Font &font) {
    return *static_cast<const Font::Storage *>(font.platformFont());
}
} // namespace detail
} // namespace typeset
