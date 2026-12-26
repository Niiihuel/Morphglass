//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Views/VisualEffectView/SidebarMaterial.h"
#include "Morphglass/Colors/Color.h"
#include "Morphglass/VisualEffects/BlurEffect.h"

namespace morphglass::detail {
namespace {
constexpr double blurRadius = 9;

// Measured on iPadOS 27 over white, a dimmed page and black. The one of a Mac's window is grayer, and is
// from the pictures of Apple's guidelines.
Color tint() {
    static const Color color = Color::dynamic([](const TraitCollection &traits) {
        const bool dark = traits.userInterfaceStyle == UserInterfaceStyle::Dark;
        if (traits.userInterfaceIdiom == UserInterfaceIdiom::Mac) {
            const double value = (dark ? 51 : 212) / 255.0;
            return Color(value, value, value, dark ? 0.72 : 0.68);
        }
        constexpr double opacity = 0.86;
        return dark ? Color(29 / 255.0, 35 / 255.0, 38 / 255.0, opacity)
                    : Color(226 / 255.0, 231 / 255.0, 235 / 255.0, opacity);
    });
    return color;
}
} // namespace

std::shared_ptr<VisualEffectView> makeSidebarMaterial() {
    const auto view = std::make_shared<VisualEffectView>(BlurEffect::effectWithBlurRadius(blurRadius));
    view->setUserInteractionEnabled(false);
    view->contentView()->setBackgroundColor(tint());
    return view;
}

void setSidebarMaterialTraits(TraitCollection &traits) {
    traits.vibrancy = UserInterfaceVibrancy::Vibrant;
    traits.userInterfaceRenderingMode = UserInterfaceRenderingMode::Materials;
}
} // namespace morphglass::detail
