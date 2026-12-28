//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/View/EdgeInsets.h"
#include "Scene/Layer.h"

// What the scene of a television is on every screen, for hosts (UserInterfaceIdiom::TV).
namespace morphglass::television {
inline constexpr lightmorph::Size sceneSize{1920, 1080};
// What a screen may not show at its edges.
inline constexpr EdgeInsets safeAreaInsets{60, 80, 60, 80};
} // namespace morphglass::television
