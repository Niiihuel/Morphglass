//
//  Created by ktiays on 2026/9/24.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Source/Glass/GlassMaterialProvider/GlassMaterialProvider.h"
#include "Morphglass/Interactions/FlexInteraction/FlexInteraction.h"

namespace morphglass::detail::glass {
struct ViewGlass {
    GlassVariant variant = GlassVariant::Regular;
    bool flexible = false;
    FlexVariant flexVariant = FlexVariant::Automatic;
    bool allowsGrouping = true;

    ResolvedGlass resolve(lightmorph::Size size, const TraitCollection &traits) const {
        return GlassMaterialProvider::resolve(
            {variant,
             size,
             traits.userInterfaceStyle,
             std::nullopt,
             traits.displayScale,
             std::nullopt,
             traits.accessibilityReduceTransparency,
             traits.accessibilityContrast == AccessibilityContrast::High}
        );
    }

    static ViewGlass contextMenu() {
        return {GlassVariant::Regular, true, FlexVariant::Menu, false};
    }
};
} // namespace morphglass::detail::glass
