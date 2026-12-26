//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/View/View.h"

namespace morphglass::detail {
// Fills a view, which on glass takes light from what is behind it, or gives it.
inline void fillWithMaterial(View &view, const Color &color) {
    const auto material = color.resolvedMaterial(view.traitCollection());
    view.setContentEffects(material ? std::vector{*material} : std::vector<VibrancyEffect>{});
    view.setBackgroundColor(material ? Color::black() : color);
}
} // namespace morphglass::detail
