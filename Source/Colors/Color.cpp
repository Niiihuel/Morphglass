//
//  Created by ktiays on 2026/9/25.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Morphglass/Colors/Color.h"
#include "Source/Colors/Internal/ControlColors.h"
#include "Source/Colors/Internal/SystemColors.h"
#include "Source/Glass/GlassMaterialProvider/GlassMaterialProvider.h"
#include <algorithm>
#include <iterator>
#include <stdexcept>

namespace morphglass {
namespace detail {
class DynamicColor {
    public:
    virtual ~DynamicColor() = default;

    virtual lightmorph::Color resolve(const TraitCollection &traits) const = 0;

    virtual bool isEqual(const DynamicColor &other) const {
        return this == &other;
    }

    static Color make(std::shared_ptr<const DynamicColor> dynamic) {
        return Color(std::move(dynamic));
    }
};

namespace {
size_t variantIndex(const TraitCollection &traits) {
    return (traits.userInterfaceStyle == UserInterfaceStyle::Dark ? 4 : 0) +
           (traits.accessibilityContrast == AccessibilityContrast::High ? 2 : 0) +
           (traits.userInterfaceLevel == UserInterfaceLevel::Elevated ? 1 : 0);
}

// tvOS has no grouped backgrounds: a television's page is as white, or as black, as any other.
SystemColor televisionColor(SystemColor color) {
    switch (color) {
        case SystemColor::SystemGroupedBackground:
            return SystemColor::SystemBackground;
        case SystemColor::SecondarySystemGroupedBackground:
            return SystemColor::SecondarySystemBackground;
        case SystemColor::TertiarySystemGroupedBackground:
            return SystemColor::TertiarySystemBackground;
        default:
            return color;
    }
}

class SystemDynamicColor final : public DynamicColor {
    public:
    explicit SystemDynamicColor(SystemColor color)
        : variants_(systemColorVariants(color)), television_(systemColorVariants(televisionColor(color))),
          mac_(macSystemColor(color)) {}

    lightmorph::Color resolve(const TraitCollection &traits) const override {
        if (mac_ && traits.userInterfaceIdiom == UserInterfaceIdiom::Mac) {
            const bool dark = traits.userInterfaceStyle == UserInterfaceStyle::Dark;
            if (traits.accessibilityContrast == AccessibilityContrast::High) {
                return dark ? mac_->highDark : mac_->highLight;
            }
            return dark ? mac_->dark : mac_->light;
        }
        const bool isTelevision = traits.userInterfaceIdiom == UserInterfaceIdiom::TV;
        return (isTelevision ? television_ : variants_)[variantIndex(traits)];
    }

    private:
    const SystemColorVariants &variants_;
    const SystemColorVariants &television_;
    std::optional<MacColor> mac_;
};

class ProviderDynamicColor final : public DynamicColor {
    public:
    explicit ProviderDynamicColor(Color::Provider provider) : provider_(std::move(provider)) {}

    lightmorph::Color resolve(const TraitCollection &traits) const override {
        return provider_(traits).components(traits);
    }

    private:
    Color::Provider provider_;
};

class AlphaDynamicColor final : public DynamicColor {
    public:
    AlphaDynamicColor(Color base, float alpha) : base_(std::move(base)), alpha_(alpha) {}

    lightmorph::Color resolve(const TraitCollection &traits) const override {
        auto components = base_.components(traits);
        components.alpha = alpha_;
        return components;
    }

    bool isEqual(const DynamicColor &other) const override {
        const auto alpha = dynamic_cast<const AlphaDynamicColor *>(&other);
        return alpha && alpha->alpha_ == alpha_ && alpha->base_ == base_;
    }

    private:
    Color base_;
    float alpha_;
};

Color systemColor(SystemColor color) {
    return DynamicColor::make(std::make_shared<SystemDynamicColor>(color));
}
} // namespace
} // namespace detail

Color Color::dynamic(Provider provider) {
    if (!provider) {
        throw std::invalid_argument("A dynamic color requires a provider");
    }
    return Color(std::make_shared<detail::ProviderDynamicColor>(std::move(provider)));
}

Color Color::resolvedColor(const TraitCollection &traits) const {
    return dynamic_ ? Color(dynamic_->resolve(traits)) : *this;
}

lightmorph::Color Color::components(const TraitCollection &traits) const {
    return dynamic_ ? dynamic_->resolve(traits) : components_;
}

Color Color::withAlphaComponent(float alpha) const {
    if (!dynamic_) {
        auto components = components_;
        components.alpha = alpha;
        return Color(components);
    }
    return Color(std::make_shared<detail::AlphaDynamicColor>(*this, alpha));
}

namespace {
// The configuration of a vibrant matrix that keeps each channel (gain 1) and adds `offset`.
VibrantColorMatrixConfiguration offsetConfiguration(float offset) {
    VibrantColorMatrixConfiguration configuration;
    configuration.colorMatrix.m15 = configuration.colorMatrix.m25 = configuration.colorMatrix.m35 = offset;
    return configuration;
}

TraitCollection withStyle(TraitCollection traits, UserInterfaceStyle style) {
    traits.userInterfaceStyle = style;
    return traits;
}
} // namespace

std::optional<VibrancyEffect> Color::resolvedMaterial(const TraitCollection &traits) const {
    if (traits.userInterfaceRenderingMode != UserInterfaceRenderingMode::Materials ||
        traits.vibrancy != UserInterfaceVibrancy::Vibrant || !dynamic_) {
        return std::nullopt;
    }
    // The Mac's colors are over glass as they are anywhere else.
    if (traits.userInterfaceIdiom == UserInterfaceIdiom::Mac && *this != tertiarySystemFill() &&
        *this != quaternarySystemFill()) {
        return std::nullopt;
    }
    if (*this == label()) {
        return VibrancyEffect::vibrantEffect(offsetConfiguration(-1), offsetConfiguration(0.95f), 1);
    }
    if (*this == secondaryLabel()) {
        return VibrancyEffect::vibrantEffect(offsetConfiguration(-0.4f), offsetConfiguration(0.3f), 1);
    }
    if (*this == tertiaryLabel()) {
        return VibrancyEffect::vibrantEffect(offsetConfiguration(-0.3f), offsetConfiguration(0.2f), 1);
    }
    if (*this == tertiarySystemFill()) {
        // Measured on the buttons of an alert in iOS 27.
        return VibrancyEffect::vibrantEffect(offsetConfiguration(-0.12f), offsetConfiguration(0.11f), 1);
    }
    if (*this == quaternarySystemFill()) {
        // Measured on the band of a time's wheels in iOS 27.
        return VibrancyEffect::vibrantEffect(offsetConfiguration(-0.078f), offsetConfiguration(0.078f), 1);
    }
    static const Color adaptiveColors[] = {
        systemRed(),
        systemOrange(),
        systemYellow(),
        systemGreen(),
        systemTeal(),
        systemMint(),
        systemCyan(),
        systemBlue(),
        systemIndigo(),
        systemPurple(),
        systemPink(),
        systemGray(),
        systemBrown(),
        separator(),
    };
    if (std::find(std::begin(adaptiveColors), std::end(adaptiveColors), *this) == std::end(adaptiveColors)) {
        return std::nullopt;
    }
    using Provider = detail::glass::GlassMaterialProvider::ResolvedStyleProvider;
    VibrantColorMatrixConfiguration light;
    light.colorMatrix = Provider::resolveAdaptiveColor(
        components(withStyle(traits, UserInterfaceStyle::Light)), UserInterfaceStyle::Light
    );
    VibrantColorMatrixConfiguration dark;
    dark.colorMatrix = Provider::resolveAdaptiveColor(
        components(withStyle(traits, UserInterfaceStyle::Dark)), UserInterfaceStyle::Dark
    );
    return VibrancyEffect::vibrantEffect(light, dark, 1);
}

bool Color::operator==(const Color &other) const {
    if (dynamic_ || other.dynamic_) {
        return dynamic_ && other.dynamic_ &&
               (dynamic_ == other.dynamic_ || dynamic_->isEqual(*other.dynamic_));
    }
    return components_ == other.components_;
}

Color Color::black() {
    return withWhite(0);
}

Color Color::darkGray() {
    return withWhite(1.f / 3);
}

Color Color::lightGray() {
    return withWhite(2.f / 3);
}

Color Color::white() {
    return withWhite(1);
}

Color Color::gray() {
    return withWhite(0.5f);
}

Color Color::red() {
    return {1, 0, 0};
}

Color Color::green() {
    return {0, 1, 0};
}

Color Color::blue() {
    return {0, 0, 1};
}

Color Color::cyan() {
    return {0, 1, 1};
}

Color Color::yellow() {
    return {1, 1, 0};
}

Color Color::magenta() {
    return {1, 0, 1};
}

Color Color::orange() {
    return {1, 0.5f, 0};
}

Color Color::purple() {
    return {0.5f, 0, 0.5f};
}

Color Color::brown() {
    return {0.6f, 0.4f, 0.2f};
}

Color Color::clear() {
    return withWhite(0, 0);
}

Color Color::lightText() {
    return withWhite(1, 0.6f);
}

Color Color::darkText() {
    return withWhite(0);
}

#define MORPHGLASS_SYSTEM_COLOR(name, value)                                                                 \
    Color Color::name() {                                                                                    \
        static const Color color = detail::systemColor(detail::SystemColor::value);                          \
        return color;                                                                                        \
    }

MORPHGLASS_SYSTEM_COLOR(systemRed, SystemRed)
MORPHGLASS_SYSTEM_COLOR(systemOrange, SystemOrange)
MORPHGLASS_SYSTEM_COLOR(systemYellow, SystemYellow)
MORPHGLASS_SYSTEM_COLOR(systemGreen, SystemGreen)
MORPHGLASS_SYSTEM_COLOR(systemMint, SystemMint)
MORPHGLASS_SYSTEM_COLOR(systemTeal, SystemTeal)
MORPHGLASS_SYSTEM_COLOR(systemCyan, SystemCyan)
MORPHGLASS_SYSTEM_COLOR(systemBlue, SystemBlue)
MORPHGLASS_SYSTEM_COLOR(systemIndigo, SystemIndigo)
MORPHGLASS_SYSTEM_COLOR(systemPurple, SystemPurple)
MORPHGLASS_SYSTEM_COLOR(systemPink, SystemPink)
MORPHGLASS_SYSTEM_COLOR(systemBrown, SystemBrown)
MORPHGLASS_SYSTEM_COLOR(systemGray, SystemGray)
MORPHGLASS_SYSTEM_COLOR(systemGray2, SystemGray2)
MORPHGLASS_SYSTEM_COLOR(systemGray3, SystemGray3)
MORPHGLASS_SYSTEM_COLOR(systemGray4, SystemGray4)
MORPHGLASS_SYSTEM_COLOR(systemGray5, SystemGray5)
MORPHGLASS_SYSTEM_COLOR(systemGray6, SystemGray6)
MORPHGLASS_SYSTEM_COLOR(label, Label)
MORPHGLASS_SYSTEM_COLOR(secondaryLabel, SecondaryLabel)
MORPHGLASS_SYSTEM_COLOR(tertiaryLabel, TertiaryLabel)
MORPHGLASS_SYSTEM_COLOR(quaternaryLabel, QuaternaryLabel)
MORPHGLASS_SYSTEM_COLOR(link, Link)
MORPHGLASS_SYSTEM_COLOR(placeholderText, PlaceholderText)
MORPHGLASS_SYSTEM_COLOR(separator, Separator)
MORPHGLASS_SYSTEM_COLOR(opaqueSeparator, OpaqueSeparator)
MORPHGLASS_SYSTEM_COLOR(systemBackground, SystemBackground)
MORPHGLASS_SYSTEM_COLOR(secondarySystemBackground, SecondarySystemBackground)
MORPHGLASS_SYSTEM_COLOR(tertiarySystemBackground, TertiarySystemBackground)
MORPHGLASS_SYSTEM_COLOR(systemGroupedBackground, SystemGroupedBackground)
MORPHGLASS_SYSTEM_COLOR(secondarySystemGroupedBackground, SecondarySystemGroupedBackground)
MORPHGLASS_SYSTEM_COLOR(tertiarySystemGroupedBackground, TertiarySystemGroupedBackground)
MORPHGLASS_SYSTEM_COLOR(systemFill, SystemFill)
MORPHGLASS_SYSTEM_COLOR(secondarySystemFill, SecondarySystemFill)
MORPHGLASS_SYSTEM_COLOR(tertiarySystemFill, TertiarySystemFill)
MORPHGLASS_SYSTEM_COLOR(quaternarySystemFill, QuaternarySystemFill)

MORPHGLASS_SYSTEM_COLOR(groupTableViewBackground, SystemGroupedBackground)

#undef MORPHGLASS_SYSTEM_COLOR

Color Color::tintColor() {
    // The Mac's accent, which is not its systemBlue. Measured in macOS 27: with more contrast it is that of
    // the selected content.
    static const Color color = Color::dynamic([](const TraitCollection &traits) {
        if (traits.userInterfaceIdiom == UserInterfaceIdiom::TV) {
            return label();
        }
        if (traits.userInterfaceIdiom != UserInterfaceIdiom::Mac) {
            return systemBlue();
        }
        return traits.accessibilityContrast == AccessibilityContrast::High ? detail::selectedContentColor()
                                                                           : Color(0, 122 / 255.f, 1);
    });
    return color;
}

// Fixed legacy background colors.
Color Color::scrollViewTexturedBackground() {
    return {111 / 255.f, 113 / 255.f, 121 / 255.f, 1};
}

Color Color::underPageBackground() {
    return {181 / 255.f, 183 / 255.f, 189 / 255.f, 1};
}

Color Color::viewFlipsideBackground() {
    return {31 / 255.f, 33 / 255.f, 36 / 255.f, 1};
}
} // namespace morphglass
