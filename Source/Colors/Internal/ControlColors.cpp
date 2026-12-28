//
//  Created by ktiays on 2026/9/25.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Source/Colors/Internal/ControlColors.h"
#include "Source/Application/Internal/TelevisionMeasures.h"
#include "Source/Glass/GlassMaterialProvider/GlassMaterialProvider.h"
#include <cmath>

namespace morphglass::detail {
Color controlForegroundColor() {
    static const Color color = Color::dynamic([](const TraitCollection &traits) {
        if (traits.userInterfaceStyle != UserInterfaceStyle::Dark) {
            return Color::white();
        }
        const bool high = traits.accessibilityContrast == AccessibilityContrast::High;
        return Color(235 / 255.f, 235 / 255.f, 245 / 255.f, high ? 0.38f : 0.3f);
    });
    return color;
}

namespace {
// Converts an sRGB color to an extended-gray white level: linear luminance in the D50
// connection space (Bradford-adapted sRGB matrix) re-encoded with the sRGB transfer function.
double extendedGrayWhite(const lightmorph::Color &color) {
    const auto linear = [](double value) {
        const double magnitude = std::abs(value);
        const double result =
            magnitude <= 0.04045 ? magnitude / 12.92 : std::pow((magnitude + 0.055) / 1.055, 2.4);
        return std::copysign(result, value);
    };
    const double luminance =
        0.2225045 * linear(color.red) + 0.7168786 * linear(color.green) + 0.0606169 * linear(color.blue);
    const double magnitude = std::abs(luminance);
    const double white =
        magnitude <= 0.0031308 ? magnitude * 12.92 : 1.055 * std::pow(magnitude, 1 / 2.4) - 0.055;
    return std::copysign(white, luminance);
}
} // namespace

Color disabledColorForColor(const Color &color) {
    return Color::dynamic([color](const TraitCollection &traits) {
        const auto components = color.components(traits);
        const bool dark = traits.userInterfaceStyle == UserInterfaceStyle::Dark;
        double white = extendedGrayWhite(components);
        if (!dark && white > 0.6) {
            white = 0.6;
        }
        return Color::withWhite(
            static_cast<float>(white), static_cast<float>((dark ? 0.35 : 0.45) * components.alpha)
        );
    });
}

Color surfaceColor(bool grouped) {
    const auto make = [](const Color &color) {
        return Color::dynamic([color](const TraitCollection &traits) {
            // A television has one background for all.
            return glass::isOnGlass(traits) ? Color::clear()
                   : isTelevision(traits)   ? Color::systemBackground()
                                            : color;
        });
    };
    static const Color plainColor = make(Color::systemBackground());
    static const Color groupedColor = make(Color::systemGroupedBackground());
    return grouped ? groupedColor : plainColor;
}

Color selectedContentColor() {
    static const Color color = Color::dynamic([](const TraitCollection &traits) {
        const bool dark = traits.userInterfaceStyle == UserInterfaceStyle::Dark;
        if (traits.accessibilityContrast == AccessibilityContrast::High) {
            return dark ? Color(23 / 255.f, 116 / 255.f, 218 / 255.f) : Color(0, 64 / 255.f, 221 / 255.f);
        }
        return dark ? Color(0, 89 / 255.f, 209 / 255.f) : Color(0, 100 / 255.f, 225 / 255.f);
    });
    return color;
}

Color prominentForegroundColor() {
    static const Color color = Color::dynamic([](const TraitCollection &traits) {
        // The Mac's accent does not get lighter, and a television's is that of the text.
        const bool isLighter = traits.userInterfaceIdiom == UserInterfaceIdiom::TV ||
                               (traits.accessibilityContrast == AccessibilityContrast::High &&
                                traits.userInterfaceIdiom != UserInterfaceIdiom::Mac);
        return traits.userInterfaceStyle == UserInterfaceStyle::Dark && isLighter ? Color::black()
                                                                                  : Color::white();
    });
    return color;
}

Color badgeColor() {
    static const Color color = Color::dynamic([](TraitCollection traits) {
        if (traits.accessibilityContrast == AccessibilityContrast::High) {
            traits.userInterfaceStyle = UserInterfaceStyle::Light;
        }
        const auto red = Color::systemRed().components(traits);
        return Color(red.red, red.green, red.blue, red.alpha);
    });
    return color;
}

Color disabledColor() {
    static const Color color = disabledColorForColor(Color::tintColor());
    return color;
}
} // namespace morphglass::detail
