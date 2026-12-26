//
//  Created by ktiays on 2026/9/21.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once
#include "Scene/Layer.h"

namespace morphglass {
struct FlexUpdate {
    lightmorph::Point scale{1, 1};
    lightmorph::Point translation;
    bool active = false;
};
} // namespace morphglass
