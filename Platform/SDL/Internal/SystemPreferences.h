//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

namespace morphglass::detail {
// What the person asked the desktop for. False where the desktop does not say.
struct SystemPreferences {
    bool reducesMotion = false;
    bool reducesTransparency = false;
    bool increasesContrast = false;

    bool operator==(const SystemPreferences &) const = default;
};

SystemPreferences systemPreferences();
} // namespace morphglass::detail
