//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include <memory>

namespace morphglass::detail {
// What is behind a sidebar that goes along a whole side: nearly one color, with something of the content
// under it. It takes no touches.
std::shared_ptr<VisualEffectView> makeSidebarMaterial();

// Those of what is over it, which takes the light of what is under it.
void setSidebarMaterialTraits(TraitCollection &traits);
} // namespace morphglass::detail
