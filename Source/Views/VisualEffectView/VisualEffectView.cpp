//
//  Created by ktiays on 2026/11/13.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include "Rendering/RectGeometry.h"
#include "Scene/BackdropLayer.h"
#include "Scene/BlurFilter.h"
#include "Scene/ColorBrightnessFilter.h"
#include "Scene/ColorMatrix.h"
#include "Scene/ColorMatrixFilter.h"
#include "Scene/LuminanceCurveMapFilter.h"
#include "Source/Animation/Internal/PlacedGeometry.h"
#include "Source/Animation/ViewAnimation/Internal/ViewAnimationState.h"
#include "Source/Application/Internal/GlobalState.h"
#include "Source/Glass/AppearanceScale.h"
#include "Source/Glass/GlassContainerResolver.h"
#include "Source/Glass/GlassGroupView/GlassGroupView.h"
#include "Source/Glass/GlassMaterialProvider/GlassMaterialProvider.h"
#include "Source/Glass/ScalePulse.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Application/WindowScene.h"
#include "Morphglass/Interactions/FlexInteraction/FlexInteraction.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <functional>
#include <limits>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

namespace morphglass {
namespace {
// That of the items of the navigation bar.
constexpr double contentTransitionBlurRadius = 10;

// Scales glass while it comes or goes, and pulses it when other glass comes out of it or goes into it,
// whatever its own transform and that of its flex.
class AppearanceInteraction final : public Interaction {
    public:
    explicit AppearanceInteraction(std::function<void()> blurDidChange)
        : blurDidChange_(std::move(blurDidChange)) {}

    void setScale(lightmorph::Point scale) {
        scale_ = scale;
        updateTransform();
    }

    void pulse(lightmorph::Point anchor, bool blurs) {
        anchor_ = anchor;
        pulse_.start(blurs);
        timestamp_.reset();
        setNeedsAnimationUpdate();
    }

    double blurRadius() const {
        return pulse_.blurRadius();
    }

    protected:
    bool advanceAnimations(double timestamp) override {
        const bool pending = pulse_.advance(timestamp_ ? timestamp - *timestamp_ : 0);
        timestamp_ = timestamp;
        updateTransform();
        blurDidChange_();
        return pending;
    }

    private:
    void updateTransform() {
        const auto host = view();
        const auto transform = detail::glass::pulseTransform(
            pulse_, anchor_, host ? host->bounds().size : lightmorph::Size{}, scale_
        );
        setTransformContribution(
            transform == lightmorph::Transform3D{} ? std::nullopt : std::optional(transform)
        );
    }

    std::function<void()> blurDidChange_;
    detail::glass::ScalePulse pulse_;
    lightmorph::Point anchor_{0.5, 0.5};
    lightmorph::Point scale_{1, 1};
    std::optional<double> timestamp_;
};

lightmorph::Rect frameOf(const detail::placed::Geometry &geometry) {
    const auto &[center, size] = geometry;
    return {center.x - size.width / 2, center.y - size.height / 2, size.width, size.height};
}

// Hosts the backdrop layer without intercepting hit testing or adapting to materials.
class BackdropHostView final : public View {
    public:
    explicit BackdropHostView(const std::optional<std::string> &groupName)
        : backdropLayer_(std::make_shared<lightmorph::BackdropLayer>()) {
        setUserInteractionEnabled(false);
        setShouldAdaptToMaterials(false);
        layer()->setName("VisualEffectBackdropView");
        backdropLayer_->setName("VisualEffectBackdropLayer");
        backdropLayer_->setGroupName(groupName);
        layer()->addSublayer(backdropLayer_);
    }

    const std::shared_ptr<lightmorph::BackdropLayer> &backdropLayer() const {
        return backdropLayer_;
    }

    // What the material adds to what is behind it. Its filters make nothing of what is transparent, so this
    // is all there is of it where a window lets the desktop through.
    void setOwnColor(lightmorph::Color color) {
        ownColor_ = color;
        updateOwnColor();
    }

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        const auto size = bounds().size;
        for (const auto &sublayer : layer()->sublayers()) {
            sublayer->setBounds({0.0, 0.0, size.width, size.height});
            sublayer->setPosition({size.width * 0.5, size.height * 0.5});
        }
    }

    void didMoveToWindow() override {
        View::didMoveToWindow();
        updateOwnColor();
    }

    private:
    // shortcut: it looks at the scene's background when it enters a window or changes its effect; follow the
    // background when an application makes its window transparent while it is shown.
    void updateOwnColor() {
        const auto window = this->window();
        const auto scene = window ? window->windowScene() : nullptr;
        const bool isShown = ownColor_.alpha > 0 && scene && scene->layer()->backgroundColor().alpha <= 0;
        if (!isShown) {
            if (colorLayer_) {
                capture_->removeFromSuperlayer();
                colorLayer_->removeFromSuperlayer();
                capture_.reset();
                colorLayer_.reset();
            }
            return;
        }
        if (!colorLayer_) {
            // The material samples what is behind both, so that where there is something it covers the color.
            if (!backdropLayer_->groupName()) {
                static std::atomic<uint64_t> count = 0;
                backdropLayer_->setGroupName("VisualEffectOwnColor " + std::to_string(++count));
            }
            capture_ = std::make_shared<lightmorph::BackdropLayer>();
            capture_->setGroupName(backdropLayer_->groupName());
            capture_->setCaptureOnly(true);
            colorLayer_ = std::make_shared<lightmorph::Layer>();
            layer()->insertSublayer(capture_, 0);
            layer()->insertSublayer(colorLayer_, 1);
            setNeedsLayout();
        }
        capture_->setScale(backdropLayer_->scale());
        colorLayer_->setBackgroundColor(ownColor_);
    }

    std::shared_ptr<lightmorph::BackdropLayer> backdropLayer_;
    lightmorph::Color ownColor_{0, 0, 0, 0};
    // While the color shows.
    std::shared_ptr<lightmorph::BackdropLayer> capture_;
    std::shared_ptr<lightmorph::Layer> colorLayer_;
};

enum class BlurFilterOrder {
    None,
    Classic,
    SystemMaterial,
    CustomRadius,
};

struct BlurRecipe {
    BlurFilterOrder order = BlurFilterOrder::None;
    double backdropScale = 1.0;
    double blurRadius = 0.0;
    float saturation = 1.0f;
    double brightness = 0.0;
    std::array<double, 4> luminanceValues = {0.0, 1.0 / 3.0, 2.0 / 3.0, 1.0};
    double luminanceAmount = 0.0;
    bool hasOverlay = false;
    float overlayWhite = 0.0f;
    float overlayAlpha = 0.0f;
};

struct ExplicitCornerConfiguration {
    double radius = 0.0;
    bool continuous = true;
    CornerMask maskedCorners = CornerMask::All;
};

// EvenScale = (screenScale > 1.0) ? ceil(screenScale * 0.5) * 2.0: screenScale backdropScale = 1.0 /
// (evenScale * 2.0) -> 0.5 (@1x), 0.25 (@2x), 0.125 (@3x).
double classicBackdropScale(double displayScale) {
    const double screenScale = (std::isfinite(displayScale) && displayScale > 0.0) ? displayScale : 2.0;
    const double evenScale = (screenScale > 1.0) ? std::ceil(screenScale * 0.5) * 2.0 : screenScale;
    return 1.0 / (evenScale * 2.0);
}

BlurRecipe resolveBlurRecipe(const BlurEffect &blur, const TraitCollection &traits) {
    BlurRecipe recipe;
    if (blur.customBlurRadius().has_value()) {
        const double radius = std::max(0.0, *blur.customBlurRadius());
        const double customScale = blur.customScale();
        recipe.order = BlurFilterOrder::CustomRadius;
        recipe.blurRadius = radius;
        recipe.backdropScale = (customScale > 0.0) ? customScale : (1.0 / (radius * 0.1 + 1.0));
        return recipe;
    }

    if (!blur.style().has_value()) {
        return recipe;
    }

    const bool isDark = (traits.userInterfaceStyle == UserInterfaceStyle::Dark);
    const BlurEffectStyle style = *blur.style();

    if (!blur.isSystemMaterial()) {
        recipe.order = BlurFilterOrder::Classic;
        recipe.backdropScale = classicBackdropScale(traits.displayScale);
        recipe.saturation = 1.8f;
        recipe.hasOverlay = true;

        switch (style) {
            case BlurEffectStyle::ExtraLight:
                recipe.blurRadius = 20.0;
                recipe.overlayWhite = 0.97f;
                recipe.overlayAlpha = 0.80f;
                break;
            case BlurEffectStyle::Light:
                recipe.blurRadius = 30.0;
                recipe.overlayWhite = 1.00f;
                recipe.overlayAlpha = 0.30f;
                break;
            case BlurEffectStyle::Dark:
            case BlurEffectStyle::ExtraDark:
                recipe.blurRadius = 20.0;
                recipe.overlayWhite = 0.11f;
                recipe.overlayAlpha = 0.73f;
                break;
            case BlurEffectStyle::Regular:
                if (isDark) {
                    recipe.blurRadius = 20.0;
                    recipe.overlayWhite = 0.11f;
                    recipe.overlayAlpha = 0.73f;
                } else {
                    recipe.blurRadius = 30.0;
                    recipe.overlayWhite = 1.00f;
                    recipe.overlayAlpha = 0.30f;
                }
                break;
            case BlurEffectStyle::Prominent:
                if (isDark) {
                    recipe.blurRadius = 20.0;
                    recipe.overlayWhite = 0.11f;
                    recipe.overlayAlpha = 0.73f;
                } else {
                    recipe.blurRadius = 20.0;
                    recipe.overlayWhite = 0.97f;
                    recipe.overlayAlpha = 0.80f;
                }
                break;
            default:
                break;
        }
        if (traits.accessibilityReduceTransparency) {
            // Only a color is left, measured on iOS 27's.
            recipe.overlayWhite = recipe.overlayWhite < 0.5f   ? 10.0f / 255
                                  : recipe.overlayWhite < 1.0f ? recipe.overlayWhite
                                                               : 212.0f / 255;
            recipe.overlayAlpha = 1.0f;
        }
        return recipe;
    }

    recipe.order = BlurFilterOrder::SystemMaterial;
    recipe.backdropScale = 0.25;
    recipe.hasOverlay = false;

    // Normalize dynamic system styles (6..10) into their explicit Light (11..15) or Dark (16..20)
    // counterparts according to traitCollection.userInterfaceStyle.
    BlurEffectStyle resolvedStyle = style;
    switch (style) {
        case BlurEffectStyle::SystemUltraThinMaterial:
            resolvedStyle = isDark ? BlurEffectStyle::SystemUltraThinMaterialDark
                                   : BlurEffectStyle::SystemUltraThinMaterialLight;
            break;
        case BlurEffectStyle::SystemThinMaterial:
            resolvedStyle =
                isDark ? BlurEffectStyle::SystemThinMaterialDark : BlurEffectStyle::SystemThinMaterialLight;
            break;
        case BlurEffectStyle::SystemMaterial:
            resolvedStyle =
                isDark ? BlurEffectStyle::SystemMaterialDark : BlurEffectStyle::SystemMaterialLight;
            break;
        case BlurEffectStyle::SystemThickMaterial:
            resolvedStyle =
                isDark ? BlurEffectStyle::SystemThickMaterialDark : BlurEffectStyle::SystemThickMaterialLight;
            break;
        case BlurEffectStyle::SystemChromeMaterial:
            resolvedStyle = isDark ? BlurEffectStyle::SystemChromeMaterialDark
                                   : BlurEffectStyle::SystemChromeMaterialLight;
            break;
        default:
            break;
    }

    switch (resolvedStyle) {
        case BlurEffectStyle::SystemUltraThinMaterialLight:
            recipe.saturation = 1.1f;
            recipe.brightness = 0.12;
            recipe.luminanceAmount = 0.5;
            recipe.luminanceValues = {0.45, 0.55, 0.65, 0.68};
            recipe.blurRadius = 22.5;
            break;
        case BlurEffectStyle::SystemUltraThinMaterialDark:
            recipe.saturation = 1.1f;
            recipe.brightness = 0.0;
            recipe.luminanceAmount = 0.5;
            recipe.luminanceValues = {0.24, 0.24, 0.30, 0.39};
            recipe.blurRadius = 22.5;
            break;
        case BlurEffectStyle::SystemThinMaterialLight:
            recipe.saturation = 1.35f;
            recipe.brightness = 0.12;
            recipe.luminanceAmount = 0.6;
            recipe.luminanceValues = {0.725, 0.825, 0.76, 0.73};
            recipe.blurRadius = 30.0;
            break;
        case BlurEffectStyle::SystemThinMaterialDark:
            recipe.saturation = 1.35f;
            recipe.brightness = 0.0;
            recipe.luminanceAmount = 0.6;
            recipe.luminanceValues = {0.20, 0.21, 0.10, 0.15};
            recipe.blurRadius = 30.0;
            break;
        case BlurEffectStyle::SystemMaterialLight:
            recipe.saturation = 1.5f;
            recipe.brightness = 0.10;
            recipe.luminanceAmount = 0.75;
            recipe.luminanceValues = {0.90, 0.83, 0.925, 0.815};
            recipe.blurRadius = 30.0;
            break;
        case BlurEffectStyle::SystemMaterialDark:
            recipe.saturation = 1.5f;
            recipe.brightness = 0.0;
            recipe.luminanceAmount = 0.75;
            recipe.luminanceValues = {0.16, 0.26, 0.10, 0.10};
            recipe.blurRadius = 30.0;
            break;
        case BlurEffectStyle::SystemThickMaterialLight:
            recipe.saturation = 1.5f;
            recipe.brightness = 0.045;
            recipe.luminanceAmount = 0.88;
            recipe.luminanceValues = {0.99, 0.95, 0.98, 0.905};
            recipe.blurRadius = 45.0;
            break;
        case BlurEffectStyle::SystemThickMaterialDark:
            recipe.saturation = 1.5f;
            recipe.brightness = 0.0;
            recipe.luminanceAmount = 0.88;
            recipe.luminanceValues = {0.14, 0.16, 0.10, 0.03};
            recipe.blurRadius = 45.0;
            break;
        case BlurEffectStyle::SystemChromeMaterialLight:
            recipe.saturation = 1.1f;
            recipe.brightness = 0.10;
            recipe.luminanceAmount = 0.75;
            recipe.luminanceValues = {0.80, 0.90, 1.10, 0.825};
            recipe.blurRadius = 22.5;
            // Those of bars are the only materials that hide more for whoever asks, within 1 of 255 of iOS
            // 27's.
            if (traits.accessibilityReduceTransparency) {
                recipe.luminanceAmount = 0.818;
                recipe.luminanceValues = {0.871, 0.848, 1.073, 0.843};
            }
            break;
        case BlurEffectStyle::SystemChromeMaterialDark:
            recipe.saturation = 2.0f;
            recipe.brightness = -0.10;
            recipe.luminanceAmount = 0.75;
            recipe.luminanceValues = {0.23, 0.52, 0.27, 0.255};
            recipe.blurRadius = 22.5;
            if (traits.accessibilityReduceTransparency) {
                recipe.luminanceAmount = 0.9255;
                recipe.luminanceValues = {0.209, 0.316, 0.28, 0.269};
            }
            break;
        default:
            break;
    }
    return recipe;
}

// Of a system material over a gray in the middle, which is as good a guess as any for what is not known.
lightmorph::Color ownColorOf(const BlurRecipe &recipe) {
    if (recipe.luminanceAmount <= 0) {
        return {0, 0, 0, 0};
    }
    const auto &curve = recipe.luminanceValues;
    const double mapped = (curve[0] + 3 * curve[1] + 3 * curve[2] + curve[3]) / 8;
    const auto white =
        static_cast<float>(std::clamp(mapped + recipe.brightness / recipe.luminanceAmount, 0.0, 1.0));
    return {white, white, white, static_cast<float>(recipe.luminanceAmount)};
}

// Identity endpoint matching `reference` for animated null <-> BlurEffect transitions.
BlurRecipe identityBlurRecipeFor(const BlurRecipe &reference) {
    BlurRecipe identity;
    identity.order = reference.order;
    identity.backdropScale = reference.backdropScale;
    identity.blurRadius = 0.0;
    identity.saturation = 1.0f;
    identity.brightness = 0.0;
    identity.luminanceValues = reference.luminanceValues;
    identity.luminanceAmount = 0.0;
    identity.hasOverlay = reference.hasOverlay;
    identity.overlayWhite = reference.overlayWhite;
    identity.overlayAlpha = 0.0f;
    return identity;
}

BlurRecipe interpolateBlurRecipe(const BlurRecipe &from, const BlurRecipe &to, double progress) {
    BlurRecipe result;
    result.order = (to.order != BlurFilterOrder::None) ? to.order : from.order;
    result.backdropScale = (to.order != BlurFilterOrder::None) ? to.backdropScale : from.backdropScale;
    result.blurRadius = std::lerp(from.blurRadius, to.blurRadius, progress);
    result.saturation =
        static_cast<float>(std::lerp(double(from.saturation), double(to.saturation), progress));
    result.brightness = std::lerp(from.brightness, to.brightness, progress);
    result.luminanceAmount = std::lerp(from.luminanceAmount, to.luminanceAmount, progress);
    if (from.luminanceAmount == 0.0 && to.luminanceAmount > 0.0) {
        result.luminanceValues = to.luminanceValues;
    } else if (to.luminanceAmount == 0.0 && from.luminanceAmount > 0.0) {
        result.luminanceValues = from.luminanceValues;
    } else {
        for (size_t i = 0; i < 4; ++i) {
            result.luminanceValues[i] = std::lerp(from.luminanceValues[i], to.luminanceValues[i], progress);
        }
    }
    result.hasOverlay = from.hasOverlay || to.hasOverlay;
    if (result.hasOverlay) {
        if (!from.hasOverlay) {
            result.overlayWhite = to.overlayWhite;
        } else if (!to.hasOverlay) {
            result.overlayWhite = from.overlayWhite;
        } else {
            result.overlayWhite =
                static_cast<float>(std::lerp(double(from.overlayWhite), double(to.overlayWhite), progress));
        }
        const float startAlpha = from.hasOverlay ? from.overlayAlpha : 0.0f;
        const float endAlpha = to.hasOverlay ? to.overlayAlpha : 0.0f;
        result.overlayAlpha = static_cast<float>(std::lerp(double(startAlpha), double(endAlpha), progress));
    }
    return result;
}

std::vector<std::shared_ptr<lightmorph::Filter>>
buildBackdropFilters(const BlurRecipe &recipe, bool forceBrightnessFilter) {
    std::vector<std::shared_ptr<lightmorph::Filter>> filters;
    switch (recipe.order) {
        case BlurFilterOrder::None:
            break;
        case BlurFilterOrder::Classic: {
            // Classic styles (0..5): BlurFilter(radius, normalizesEdges=true) ->
            // ColorMatrixFilter(saturation).
            auto blur = std::make_shared<lightmorph::BlurFilter>();
            blur->setRadius(recipe.blurRadius);
            blur->setNormalizesEdges(true);
            filters.push_back(std::move(blur));

            auto saturation = std::make_shared<lightmorph::ColorMatrixFilter>();
            saturation->setColorMatrix(lightmorph::ColorMatrix::saturation(recipe.saturation));
            filters.push_back(std::move(saturation));
            break;
        }
        case BlurFilterOrder::SystemMaterial: {
            // System material blur styles: 1. LuminanceCurveMapFilter(values, amount) 2.
            // ColorMatrixFilter(saturation) 3. ColorBrightnessFilter(brightness) (when non-zero or
            // interpolating brightness) 4. BlurFilter(blurRadius, normalizesEdges=true).
            auto luminance = std::make_shared<lightmorph::LuminanceCurveMapFilter>(
                recipe.luminanceValues, recipe.luminanceAmount
            );
            filters.push_back(std::move(luminance));

            auto saturation = std::make_shared<lightmorph::ColorMatrixFilter>();
            saturation->setColorMatrix(lightmorph::ColorMatrix::saturation(recipe.saturation));
            filters.push_back(std::move(saturation));

            if (forceBrightnessFilter || recipe.brightness != 0.0) {
                auto brightness = std::make_shared<lightmorph::ColorBrightnessFilter>();
                brightness->setAmount(recipe.brightness);
                filters.push_back(std::move(brightness));
            }

            auto blur = std::make_shared<lightmorph::BlurFilter>();
            blur->setRadius(recipe.blurRadius);
            blur->setNormalizesEdges(true);
            filters.push_back(std::move(blur));
            break;
        }
        case BlurFilterOrder::CustomRadius: {
            auto blur = std::make_shared<lightmorph::BlurFilter>();
            blur->setRadius(recipe.blurRadius);
            blur->setNormalizesEdges(true);
            filters.push_back(std::move(blur));
            break;
        }
    }
    return filters;
}

// Resolves non-matrix vibrancy tint colors: - VibrancyEffectStyle::Label (0): platformStrokeLightPrimary
// (0, 0, 0, 0.96) and platformStrokeDarkPrimary (1, 1, 1, 0.96), honoring pinned *Light (11..15) and *Dark
// (16..20) blur styles. - Classic vibrancy fallback: ExtraLight (0.03529, 0.07843, 0.12157, 0.60), Light
// (0.03529, 0.07843, 0.12157, 0.45), Dark (1, 1, 1, 0.65).
Color resolveTintOnlyVibrancyColor(const VibrancyEffect &vibrancy, const TraitCollection &traits) {
    bool isDark = (traits.userInterfaceStyle == UserInterfaceStyle::Dark);
    if (vibrancy.blurStyle().has_value()) {
        const int raw = static_cast<int>(*vibrancy.blurStyle());
        if (raw >= static_cast<int>(BlurEffectStyle::SystemUltraThinMaterialLight) &&
            raw <= static_cast<int>(BlurEffectStyle::SystemChromeMaterialLight)) {
            isDark = false;
        } else if (
            raw >= static_cast<int>(BlurEffectStyle::SystemUltraThinMaterialDark) &&
            raw <= static_cast<int>(BlurEffectStyle::SystemChromeMaterialDark)
        ) {
            isDark = true;
        }
    }

    if (vibrancy.style() == VibrancyEffectStyle::Label) {
        const float white = isDark ? 1.0f : 0.0f;
        return Color::withWhite(white, static_cast<float>(vibrancy.tintAlpha()));
    }

    if (vibrancy.blurStyle().has_value()) {
        switch (*vibrancy.blurStyle()) {
            case BlurEffectStyle::ExtraLight:
                return Color(0.03529f, 0.07843f, 0.12157f, 0.60f);
            case BlurEffectStyle::Light:
                return Color(0.03529f, 0.07843f, 0.12157f, 0.45f);
            case BlurEffectStyle::Dark:
            case BlurEffectStyle::ExtraDark:
                return Color::withWhite(1.0f, 0.65f);
            case BlurEffectStyle::Regular:
                return isDark ? Color::withWhite(1.0f, 0.65f) : Color(0.03529f, 0.07843f, 0.12157f, 0.45f);
            case BlurEffectStyle::Prominent:
                return isDark ? Color::withWhite(1.0f, 0.65f) : Color(0.03529f, 0.07843f, 0.12157f, 0.60f);
            default:
                break;
        }
    }

    return Color::withWhite(isDark ? 1.0f : 0.0f, 0.65f);
}

bool effectsEqual(
    const std::shared_ptr<const VisualEffect> &lhs, const std::shared_ptr<const VisualEffect> &rhs
) {
    if (lhs == rhs) {
        return true;
    }
    if (!lhs || !rhs) {
        return false;
    }
    if (const auto *blurA = dynamic_cast<const BlurEffect *>(lhs.get())) {
        if (const auto *blurB = dynamic_cast<const BlurEffect *>(rhs.get())) {
            return blurA->style() == blurB->style() &&
                   blurA->customBlurRadius() == blurB->customBlurRadius() &&
                   blurA->customScale() == blurB->customScale();
        }
        return false;
    }
    if (const auto *vibA = dynamic_cast<const VibrancyEffect *>(lhs.get())) {
        if (const auto *vibB = dynamic_cast<const VibrancyEffect *>(rhs.get())) {
            return *vibA == *vibB;
        }
        return false;
    }
    if (const auto *glassA = dynamic_cast<const GlassEffect *>(lhs.get())) {
        if (const auto *glassB = dynamic_cast<const GlassEffect *>(rhs.get())) {
            return glassA->style() == glassB->style() && glassA->isInteractive() == glassB->isInteractive() &&
                   glassA->tintColor() == glassB->tintColor();
        }
        return false;
    }
    if (const auto *containerA = dynamic_cast<const GlassContainerEffect *>(lhs.get())) {
        if (const auto *containerB = dynamic_cast<const GlassContainerEffect *>(rhs.get())) {
            return containerA->spacing() == containerB->spacing();
        }
        return false;
    }
    return false;
}

// Detaches View's automatic private-subview clipping match so outer glass refraction, bleed, and shadows
// remain unclipped even when clipsToBounds is true on the VisualEffectView.
void detachPrivateGlassClipping(const std::shared_ptr<detail::glass::GlassGroupView> &group) {
    group->layer()->removePropertyMatches(
        lightmorph::LayerProperty::CornerRadii | lightmorph::LayerProperty::CornerCurve |
        lightmorph::LayerProperty::ClipToBounds
    );
    group->layer()->setCornerRadius(0.0);
    group->setClipsToBounds(false);
    group->setUserInteractionEnabled(false);
}

detail::glass::GlassConfiguration makeGlassConfiguration(
    detail::glass::GlassVariant variant,
    lightmorph::Size size,
    const TraitCollection &traits,
    const std::optional<Color> &tintColor,
    std::optional<double> tintAmount
) {
    detail::glass::GlassConfiguration configuration;
    configuration.variant = variant;
    configuration.size = size;
    configuration.userInterfaceStyle = (traits.userInterfaceStyle == UserInterfaceStyle::Dark)
                                           ? UserInterfaceStyle::Dark
                                           : UserInterfaceStyle::Light;
    if (tintColor.has_value()) {
        configuration.controlTint = tintColor->components(traits);
    }
    const double scale = traits.displayScale;
    configuration.displayScale = (std::isfinite(scale) && scale > 0.0) ? scale : 3.0;
    configuration.tintAmount = tintAmount;
    configuration.reducesTransparency = traits.accessibilityReduceTransparency;
    configuration.increasesContrast = traits.accessibilityContrast == AccessibilityContrast::High;
    return configuration;
}

lightmorph::Size
contourBoundsSize(const detail::glass::GlassGroupView &group, lightmorph::Size fallbackSize) {
    const auto &shapes = group.contourShapes();
    if (shapes.empty()) {
        return fallbackSize;
    }
    double minX = shapes.front().rect.origin.x;
    double minY = shapes.front().rect.origin.y;
    double maxX = minX + shapes.front().rect.size.width;
    double maxY = minY + shapes.front().rect.size.height;
    for (const auto &shape : shapes) {
        minX = std::min(minX, shape.rect.origin.x);
        minY = std::min(minY, shape.rect.origin.y);
        maxX = std::max(maxX, shape.rect.origin.x + shape.rect.size.width);
        maxY = std::max(maxY, shape.rect.origin.y + shape.rect.size.height);
    }
    return {std::max(0.0, maxX - minX), std::max(0.0, maxY - minY)};
}

} // namespace

struct VisualEffectView::Storage {
    bool configured = false;
    bool syncingLayerCorners = false;
    bool ownsContentViewTint = false;

    std::shared_ptr<VisualEffect> effect;
    std::optional<std::string> backdropGroupName;
    std::optional<double> glassTintAmountOverride;

    // Non-glass internal subviews.
    std::shared_ptr<BackdropHostView> backdropView;
    std::shared_ptr<View> tintOverlayView;
    std::shared_ptr<View> contentView;

    // Glass & GlassContainer state.
    struct ContainerGlassBucket {
        GlassEffectStyle style = GlassEffectStyle::Regular;
        std::optional<Color> tintColor;
        std::shared_ptr<detail::glass::GlassGroupView> groupView;
        lightmorph::Size lastResolvedSize{-1.0, -1.0};
    };

    std::shared_ptr<detail::glass::GlassGroupView> standaloneGlassGroupView;
    std::vector<ContainerGlassBucket> containerGlassBuckets;
    std::weak_ptr<detail::glass::GlassGroupView> registeredGlassGroup;
    std::vector<std::weak_ptr<VisualEffectView>> trackedDescendants;
    std::shared_ptr<FlexInteraction> flexInteraction;
    lightmorph::Size lastResolvedGlassSize{-1.0, -1.0};
    detail::Subscription glassTintSubscription;

    // Coming and going: which of the times this is, where the view belongs while it leaves, and the effect it
    // is without meanwhile.
    std::optional<std::string> glassUnionIdentifier;
    uint64_t glassTurn = 0;
    std::optional<detail::placed::Geometry> glassRest;
    // The glass into which this one goes while it leaves, or out of which it comes.
    std::weak_ptr<VisualEffectView> glassGoal;
    std::shared_ptr<VisualEffect> withheldGlass;
    std::shared_ptr<lightmorph::BlurFilter> contentBlur;
    std::shared_ptr<AppearanceInteraction> appearance;
    // Whether it comes out of other glass, or goes into it, and does not materialize.
    bool matches = false;

    // Corner state.
    std::optional<ExplicitCornerConfiguration> explicitCornerConfig;
    lightmorph::CornerRadii lastSyncedLayerRadii;
    bool lastSyncedExplicitRadii = false;
    lightmorph::CornerCurve lastSyncedLayerCurve = lightmorph::CornerCurve::Continuous;

    // Presented blur state & in-process setEffect transition state.
    BlurRecipe presentedBlur;
    detail::glass::ResolvedGlass presentedGlass = detail::glass::ResolvedGlass::identity();
    bool hasPresentedGlass = false;

    enum class TransitionKind {
        None,
        Blur,
        Glass,
    };

    TransitionKind transitionKind = TransitionKind::None;
    std::optional<double> transitionStartTime;
    // That of the animation it is part of, and how far it is.
    std::function<double(double)> transitionCurve;
    double transitionProgress = 0;
    BlurRecipe blurFrom;
    BlurRecipe blurTo;
    bool blurForceBrightness = false;
    detail::glass::ResolvedGlass glassFrom;
    detail::glass::ResolvedGlass glassTo;

    void beginTransition(TransitionKind kind, const View &view) {
        transitionKind = kind;
        transitionCurve = detail::ViewAnimationState::currentAnimationCurve();
        transitionProgress = 0;
        const auto window = view.window();
        const auto scene = window ? window->windowScene() : nullptr;
        transitionStartTime = scene ? scene->currentMediaTime() : std::nullopt;
    }

    void endTransition() {
        transitionKind = TransitionKind::None;
        transitionCurve = {};
        transitionStartTime.reset();
    }
};

VisualEffectView::VisualEffectView(
    std::shared_ptr<const VisualEffect> effect, std::optional<std::string> backdropGroupName
)
    : storage_(std::make_unique<Storage>()) {
    storage_->backdropGroupName = std::move(backdropGroupName);
    setShouldAdaptToMaterials(false);
    // Disable group blending on the root layer during initialization.
    layer()->setAllowsGroupBlending(false);
    layer()->setName("VisualEffectView");
    if (effect) {
        storage_->effect = effect->clone();
    }
}

VisualEffectView::~VisualEffectView() {
    layer()->removeChangeObserver(storage_.get());
    if (const auto group = storage_->registeredGlassGroup.lock()) {
        // GlassGroupView::removeTrackedElement purges all expired weak_ptr entries when given any
        // non-null View handle.
        group->removeTrackedElement(std::make_shared<View>());
    }
}

std::shared_ptr<VisualEffect> VisualEffectView::effect() const {
    return storage_->effect ? storage_->effect->clone() : nullptr;
}

void VisualEffectView::setGlassTintAmountOverride(std::optional<double> amount) {
    if (amount && !(*amount >= 0 && *amount <= 1)) {
        throw std::invalid_argument("A glass tint amount must be between 0 and 1");
    }
    ensureConfigured();
    if (amount == storage_->glassTintAmountOverride) {
        return;
    }
    storage_->glassTintAmountOverride = amount;
    if (weak_from_this().expired()) {
        return;
    }
    updateGlassTintSubscription();
    glassTintAmountDidChange();
}

std::optional<double> VisualEffectView::glassTintAmountOverride() const {
    return storage_->glassTintAmountOverride;
}

// Lazily allocates contentView (userInteractionEnabled = true, clipsToBounds = false) and places it above
// backdrop and tint overlay subviews.
const std::optional<std::string> &VisualEffectView::glassUnionIdentifier() const {
    return storage_->glassUnionIdentifier;
}

void VisualEffectView::setGlassUnionIdentifier(std::optional<std::string> identifier) {
    storage_->glassUnionIdentifier = std::move(identifier);
    if (const auto group = storage_->registeredGlassGroup.lock()) {
        group->setTrackedElementUnion(shared_from_this(), storage_->glassUnionIdentifier);
    }
}

std::shared_ptr<VisualEffectView> VisualEffectView::glassNear(lightmorph::Rect frame, bool appears) const {
    using namespace detail::placed;
    const auto *container = ancestorGlassContainerView();
    const auto *glass = dynamic_cast<const GlassEffect *>(storage_->effect.get());
    if (!container || !glass) {
        return nullptr;
    }
    // Where it is when nothing comes or goes.
    const auto place = [this](const VisualEffectView &view) {
        const auto geometry = converted(view.storage_->glassRest.value_or(finalGeometry(view)), view, *this);
        return geometry ? std::optional(frameOf(*geometry)) : std::nullopt;
    };
    const auto distance = [](const lightmorph::Rect &a, const lightmorph::Rect &b) {
        return detail::glass::geometryResult(a, b, 0).distance;
    };
    const double reach = dynamic_cast<const GlassContainerEffect &>(*container->storage_->effect).spacing();
    double nearest = std::numeric_limits<double>::infinity();
    double nearestOfAll = nearest;
    std::shared_ptr<VisualEffectView> result;
    std::shared_ptr<VisualEffectView> any;
    for (const auto &entry : container->storage_->trackedDescendants) {
        const auto view = entry.lock();
        const auto *other = view ? dynamic_cast<const GlassEffect *>(view->storage_->effect.get()) : nullptr;
        // The glass of others is drawn apart from this one's.
        if (!other || view.get() == this || view->isHidden() || other->style() != glass->style() ||
            other->tintColor() != glass->tintColor()) {
            continue;
        }
        const auto here = place(*view);
        if (!here) {
            continue;
        }
        const double away = distance(*here, frame);
        const auto goal = view->storage_->glassGoal.lock();
        if (!goal || goal->isHidden() || goal->isLeaving()) {
            if (view->isLeaving()) {
                continue;
            }
            if (away < nearestOfAll) {
                nearestOfAll = away;
                any = view;
            }
            if (away <= reach && away < nearest) {
                nearest = away;
                result = view;
            }
            continue;
        }
        // What is on its way into another one leads there, and so does what comes out of it.
        const auto there = place(*goal);
        if (away <= reach && away < nearest && there && distance(*here, *there) <= reach) {
            nearest = away;
            result = goal;
        }
    }
    // What goes away does it alone when nothing is within reach, but what appears always comes out of
    // something. shortcut: iOS holds what is out of reach back for a quarter of a second when more glass
    // appears nearer; do it when rows of four or more look hurried.
    return result || !appears ? result : any;
}

std::vector<std::shared_ptr<VisualEffectView>>
VisualEffectView::glassLeavingInto(const VisualEffectView *goal) const {
    std::vector<std::shared_ptr<VisualEffectView>> result;
    if (const auto *container = ancestorGlassContainerView()) {
        for (const auto &entry : container->storage_->trackedDescendants) {
            const auto view = entry.lock();
            const auto end = view && view->isLeaving() ? view->storage_->glassGoal.lock() : nullptr;
            if (end && (!goal || end.get() == goal)) {
                result.push_back(view);
            }
        }
    }
    return result;
}

void VisualEffectView::placeLeavingGlass() const {
    using namespace detail::placed;
    for (const auto &view : glassLeavingInto(nullptr)) {
        const auto goal = view->storage_->glassGoal.lock();
        if (const auto end = converted(finalGeometry(*goal), *goal, *view)) {
            place(*view, *end);
        }
    }
}

void VisualEffectView::animatableDataDidChange() {
    View::animatableDataDidChange();
    const double hidden =
        animatableData().empty() ? 0 : animatableData().front() / contentTransitionBlurRadius;
    if (const auto &appearance = storage_->appearance) {
        appearance->setScale(
            detail::glass::appearanceScale(1 - hidden, bounds().size.width, storage_->matches)
        );
    }
    updateContentBlur();
}

void VisualEffectView::updateContentBlur() {
    const bool sharp = animatableData().empty() || traitCollection().accessibilityReduceMotion;
    const double hidden = sharp ? 0 : std::max(0.0, animatableData().front());
    const double radius = std::hypot(hidden, storage_->appearance ? storage_->appearance->blurRadius() : 0);
    auto &blur = storage_->contentBlur;
    if (radius < 0.01) {
        if (std::exchange(blur, nullptr)) {
            contentView()->layer()->setFilters({});
        }
        return;
    }
    if (!blur) {
        blur = std::make_shared<lightmorph::BlurFilter>();
        contentView()->layer()->setFilters({blur});
    }
    blur->setRadius(radius);
}

void VisualEffectView::appear(bool matched) {
    auto &s = *storage_;
    s.matches = matched;
    if (traitCollection().accessibilityReduceMotion) {
        // It only fades, with the size it has.
        if (const auto appearance = std::exchange(s.appearance, nullptr)) {
            removeInteraction(appearance);
        }
        return;
    }
    if (!s.appearance) {
        s.appearance = std::make_shared<AppearanceInteraction>([this] { updateContentBlur(); });
        addInteraction(s.appearance);
    }
}

void VisualEffectView::pulseGlass(const VisualEffectView &source, lightmorph::Rect other, bool blurs) {
    using namespace detail::placed;
    if (traitCollection().accessibilityReduceMotion) {
        return;
    }
    // Of all the glass that there will be, whose nearest side stays where it is.
    std::optional<lightmorph::Rect> all;
    for (const auto &entry : ancestorGlassContainerView()->storage_->trackedDescendants) {
        const auto view = entry.lock();
        if (!view || view->isHidden() || view->isLeaving()) {
            continue;
        }
        if (const auto geometry = converted(finalGeometry(*view), *view, source)) {
            all = lightmorph::rendering::united(all, frameOf(*geometry));
        }
    }
    auto place = frameOf(finalGeometry(source));
    const bool blurred = blurs && detail::glass::blursContent(place, other);
    if (all) {
        place.origin.x -= all->origin.x;
        place.origin.y -= all->origin.y;
    }
    appear(storage_->matches);
    storage_->appearance->pulse(
        detail::glass::transitionAnchor(place, all ? all->size : place.size), blurred
    );
}

void VisualEffectView::setGlassHidden(
    bool hidden,
    GlassEffectTransition transition,
    const Animation &animation,
    const std::function<void()> &changes,
    std::function<void(bool)> completion
) {
    using namespace detail::placed;
    ensureConfigured();
    auto &s = *storage_;
    if (hidden == (isHidden() || isLeaving())) {
        animation.perform(changes ? changes : [] {}, std::move(completion));
        return;
    }
    const auto self = std::static_pointer_cast<VisualEffectView>(shared_from_this());
    const auto turn = ++s.glassTurn;
    const auto content = contentView();
    const bool fades = transition != GlassEffectTransition::Identity;
    const auto focus = [&](bool sharp) {
        content->setAlpha(sharp ? 1 : 0);
        setAnimatableData({sharp ? 0 : contentTransitionBlurRadius});
    };
    const auto rearrange = [&] {
        if (changes) {
            changes();
        }
        if (const auto parent = superview()) {
            parent->setNeedsLayout();
        }
        if (const auto window = this->window()) {
            window->layoutIfNeeded();
        }
    };

    if (!hidden) {
        const bool returns = isLeaving();
        View::performWithoutAnimation([&] {
            if (!returns && fades) {
                focus(false);
            }
            setLeaving(false);
            setHidden(false);
        });
        s.glassGoal.reset();
        const auto before = shownGeometry(*this);
        animation.perform([&] {
            if (const auto rest = std::exchange(s.glassRest, std::nullopt)) {
                place(*this, *rest);
            }
            rearrange();
        });
        const auto end = finalGeometry(*this);
        const auto source = !returns && transition == GlassEffectTransition::MatchedGeometry
                                ? glassNear(frameOf(end), true)
                                : nullptr;
        if (!returns) {
            const auto start = source ? converted(shownGeometry(*source), *source, *this) : std::nullopt;
            beginAt(*this, start.value_or(end), before, end);
            if (fades) {
                View::performWithoutAnimation([&] {
                    appear(source != nullptr);
                    animatableDataDidChange();
                    if (!source) {
                        s.withheldGlass = effect();
                        setEffect(nullptr);
                    }
                });
            }
        }
        animation.perform(
            [&] {
                place(*this, end);
                placeLeavingGlass();
                focus(true);
                if (const auto glass = std::exchange(s.withheldGlass, nullptr)) {
                    setEffect(glass);
                }
            },
            [weak = std::weak_ptr(self), turn, completion = std::move(completion)](bool finished) {
                if (const auto view = weak.lock(); view && view->storage_->glassTurn == turn) {
                    view->storage_->glassGoal.reset();
                }
                if (completion) {
                    completion(finished);
                }
            }
        );
        if (source) {
            s.glassGoal = source;
            source->pulseGlass(*source, frameOf(end), true);
            pulseGlass(*source, frameOf(end), false);
        }
        return;
    }

    const auto rest = finalGeometry(*this);
    // What was going into this one looks for another, or goes where this one does.
    const auto followers = glassLeavingInto(this);
    setLeaving(true);
    for (const auto &follower : followers) {
        const auto &place = follower->storage_->glassRest;
        follower->storage_->glassGoal = place ? follower->glassNear(frameOf(*place), false) : nullptr;
    }
    const auto target =
        transition == GlassEffectTransition::MatchedGeometry ? glassNear(frameOf(rest), false) : nullptr;
    for (const auto &follower : followers) {
        if (follower->storage_->glassGoal.expired()) {
            follower->storage_->glassGoal = target;
        }
    }
    s.glassRest = rest;
    s.glassGoal = target;
    if (fades) {
        appear(target != nullptr);
    }
    if (target) {
        target->pulseGlass(*target, frameOf(rest), true);
    }
    if (animatableData().empty()) {
        View::performWithoutAnimation([&] { focus(true); });
    }
    animation.perform(rearrange);
    animation.perform(
        [&] {
            if (!target && fades) {
                s.withheldGlass = effect();
                setEffect(nullptr);
            }
            for (const auto &follower : followers) {
                if (follower->storage_->glassGoal.expired()) {
                    follower->storage_->withheldGlass = follower->effect();
                    follower->setEffect(nullptr);
                }
            }
            placeLeavingGlass();
            if (fades) {
                focus(false);
            } else {
                View::performWithoutAnimation([&] { setHidden(true); });
            }
        },
        [weak = std::weak_ptr(self), turn, completion = std::move(completion)](bool finished) {
            const auto view = weak.lock();
            if (view && view->storage_->glassTurn == turn) {
                View::performWithoutAnimation([&] {
                    auto &s = *view->storage_;
                    view->setHidden(true);
                    view->setLeaving(false);
                    s.glassGoal.reset();
                    if (const auto rest = std::exchange(s.glassRest, std::nullopt)) {
                        place(*view, *rest);
                    }
                    if (const auto glass = std::exchange(s.withheldGlass, nullptr)) {
                        view->setEffect(glass);
                    }
                    view->contentView()->setAlpha(1);
                    view->setAnimatableData({0});
                });
            }
            if (completion) {
                completion(finished);
            }
        }
    );
}

const std::shared_ptr<View> &VisualEffectView::contentView() {
    ensureConfigured();
    if (!storage_->contentView) {
        View::performWithoutAnimation([this] {
            auto view = std::make_shared<View>();
            view->setUserInteractionEnabled(true);
            view->setClipsToBounds(false);
            view->setShouldAdaptToMaterials(false);
            view->layer()->setName("VisualEffectContentView");
            view->setFrame(bounds());
            storage_->contentView = std::move(view);
            addSubview(storage_->contentView);
            updateContentViewTraits();
            syncCornerGeometry();
        });
    }
    return storage_->contentView;
}

// Copies `effect`, evaluates in-process blur or glass transitions when inside an active View animation
// scope, or applies immediately.
void VisualEffectView::setEffect(std::shared_ptr<const VisualEffect> effect) {
    ensureConfigured();
    const std::shared_ptr<VisualEffect> nextEffect = effect ? effect->clone() : nullptr;
    if (storage_->transitionKind == Storage::TransitionKind::None &&
        effectsEqual(storage_->effect, nextEffect)) {
        return;
    }

    const std::shared_ptr<VisualEffect> previousEffect = storage_->effect;
    storage_->effect = nextEffect;

    if (weak_from_this().expired()) {
        return;
    }

    const double duration = detail::ViewAnimationState::currentAnimationDuration();
    if (duration > 0.0) {
        const auto *prevBlur = dynamic_cast<const BlurEffect *>(previousEffect.get());
        const auto *nextBlur = dynamic_cast<const BlurEffect *>(nextEffect.get());
        const bool isBlurTransition = (prevBlur != nullptr || previousEffect == nullptr) &&
                                      (nextBlur != nullptr || nextEffect == nullptr) &&
                                      (prevBlur != nullptr || nextBlur != nullptr);

        if (isBlurTransition) {
            const BlurRecipe targetRecipe =
                nextBlur ? resolveBlurRecipe(*nextBlur, traitCollection()) : BlurRecipe{};
            BlurRecipe startRecipe;
            if (storage_->transitionKind == Storage::TransitionKind::Blur ||
                storage_->presentedBlur.order != BlurFilterOrder::None) {
                startRecipe = storage_->presentedBlur;
                if (startRecipe.order == BlurFilterOrder::None && nextBlur) {
                    startRecipe = identityBlurRecipeFor(targetRecipe);
                }
            } else {
                startRecipe = identityBlurRecipeFor(targetRecipe);
            }
            const BlurRecipe endRecipe = nextBlur ? targetRecipe : identityBlurRecipeFor(startRecipe);

            storage_->beginTransition(Storage::TransitionKind::Blur, *this);
            storage_->blurFrom = startRecipe;
            storage_->blurTo = endRecipe;
            storage_->blurForceBrightness = (startRecipe.brightness != 0.0) || (endRecipe.brightness != 0.0);

            View::performWithoutAnimation([this] {
                if (storage_->flexInteraction) {
                    removeInteraction(storage_->flexInteraction);
                    storage_->flexInteraction.reset();
                }
                if (const auto group = storage_->registeredGlassGroup.lock()) {
                    group->removeTrackedElement(shared_from_this());
                    storage_->registeredGlassGroup.reset();
                }
                if (storage_->standaloneGlassGroupView) {
                    storage_->standaloneGlassGroupView->removeFromSuperview();
                    storage_->standaloneGlassGroupView.reset();
                }
                storage_->hasPresentedGlass = false;

                if (!storage_->backdropView) {
                    storage_->backdropView = std::make_shared<BackdropHostView>(storage_->backdropGroupName);
                }
                storage_->backdropView->setFrame(bounds());
                if (storage_->backdropView->superview().get() != this) {
                    insertSubview(storage_->backdropView, 0);
                }
                storage_->backdropView->layoutIfNeeded();

                const BlurRecipe initial = interpolateBlurRecipe(storage_->blurFrom, storage_->blurTo, 0.0);
                storage_->presentedBlur = initial;
                storage_->backdropView->backdropLayer()->setScale(initial.backdropScale);
                storage_->backdropView->backdropLayer()->setFilters(
                    buildBackdropFilters(initial, storage_->blurForceBrightness)
                );
                storage_->backdropView->setOwnColor(ownColorOf(initial));

                if (initial.hasOverlay) {
                    if (!storage_->tintOverlayView) {
                        storage_->tintOverlayView = std::make_shared<View>();
                        storage_->tintOverlayView->setUserInteractionEnabled(false);
                        storage_->tintOverlayView->setShouldAdaptToMaterials(false);
                        storage_->tintOverlayView->layer()->setName("VisualEffectTintOverlay");
                    }
                    storage_->tintOverlayView->setFrame(bounds());
                    const size_t overlayIndex = 1;
                    if (storage_->tintOverlayView->superview().get() != this) {
                        insertSubview(storage_->tintOverlayView, overlayIndex);
                    }
                    storage_->tintOverlayView->layer()->setBackgroundColor(
                        lightmorph::Color{
                            initial.overlayWhite,
                            initial.overlayWhite,
                            initial.overlayWhite,
                            initial.overlayAlpha
                        }
                    );
                } else if (storage_->tintOverlayView) {
                    storage_->tintOverlayView->removeFromSuperview();
                }

                if (storage_->contentView && storage_->contentView->superview().get() == this) {
                    addSubview(storage_->contentView);
                    storage_->contentView->setFrame(bounds());
                }

                updateGlassTintSubscription();
                updateContentViewTraits();
                syncCornerGeometry();
            });
            setNeedsAnimationUpdate();
            return;
        }

        const auto *prevGlass = dynamic_cast<const GlassEffect *>(previousEffect.get());
        const auto *nextGlass = dynamic_cast<const GlassEffect *>(nextEffect.get());
        const bool isStandaloneGlassTransition =
            (prevGlass != nullptr || previousEffect == nullptr) &&
            (nextGlass != nullptr || nextEffect == nullptr) &&
            (prevGlass != nullptr || nextGlass != nullptr) &&
            // A container draws the glass of its views as one: each has
            // its own only while it appears or disappears.
            (ancestorGlassContainerView() == nullptr || prevGlass == nullptr || nextGlass == nullptr);

        if (isStandaloneGlassTransition) {
            detail::glass::ResolvedGlass startGlass = detail::glass::ResolvedGlass::identity();
            if (storage_->hasPresentedGlass) {
                startGlass = storage_->presentedGlass;
            } else if (const auto group = storage_->registeredGlassGroup.lock()) {
                startGlass = group->resolvedGlass();
            }
            const detail::glass::ResolvedGlass endGlass =
                nextGlass ? detail::glass::GlassMaterialProvider::resolve(makeGlassConfiguration(
                                nextGlass->style() == GlassEffectStyle::Clear
                                    ? detail::glass::GlassVariant::Clear
                                    : detail::glass::GlassVariant::Regular,
                                bounds().size,
                                traitCollection(),
                                nextGlass->tintColor(),
                                storage_->glassTintAmountOverride
                            ))
                          : detail::glass::ResolvedGlass::identity();

            storage_->beginTransition(Storage::TransitionKind::Glass, *this);
            storage_->glassFrom = startGlass;
            storage_->glassTo = endGlass;

            View::performWithoutAnimation([this, nextGlass, &startGlass] {
                if (storage_->backdropView) {
                    storage_->backdropView->removeFromSuperview();
                }
                if (storage_->tintOverlayView) {
                    storage_->tintOverlayView->removeFromSuperview();
                }
                storage_->presentedBlur = BlurRecipe{};
                if (const auto group = storage_->registeredGlassGroup.lock();
                    group && group != storage_->standaloneGlassGroupView) {
                    group->removeTrackedElement(shared_from_this());
                }

                if (!storage_->standaloneGlassGroupView) {
                    storage_->standaloneGlassGroupView =
                        std::make_shared<detail::glass::GlassGroupView>(storage_->backdropGroupName);
                    storage_->standaloneGlassGroupView->setSmoothness(0.0);
                    insertPrivateSubview(storage_->standaloneGlassGroupView, 0);
                    detachPrivateGlassClipping(storage_->standaloneGlassGroupView);
                } else if (storage_->standaloneGlassGroupView->superview().get() != this) {
                    insertPrivateSubview(storage_->standaloneGlassGroupView, 0);
                    detachPrivateGlassClipping(storage_->standaloneGlassGroupView);
                }
                storage_->standaloneGlassGroupView->addTrackedElement(shared_from_this());
                storage_->registeredGlassGroup = storage_->standaloneGlassGroupView;
                storage_->presentedGlass = startGlass;
                storage_->hasPresentedGlass = true;
                storage_->lastResolvedGlassSize = bounds().size;
                storage_->standaloneGlassGroupView->setResolvedGlass(startGlass);

                if (nextGlass && nextGlass->isInteractive()) {
                    if (!storage_->flexInteraction) {
                        storage_->flexInteraction = std::make_shared<FlexInteraction>();
                        addInteraction(storage_->flexInteraction);
                    }
                    FlexGlowConfiguration glow;
                    glow.clearGlass = (nextGlass->style() == GlassEffectStyle::Clear);
                    storage_->flexInteraction->setGlowConfiguration(glow);
                } else if (storage_->flexInteraction) {
                    removeInteraction(storage_->flexInteraction);
                    storage_->flexInteraction.reset();
                }

                updateGlassTintSubscription();
                updateContentViewTraits();
                syncCornerGeometry();
            });
            setNeedsAnimationUpdate();
            return;
        }
    }

    storage_->endTransition();
    View::performWithoutAnimation([this] { applyEffectImmediate(); });
}

void VisualEffectView::setContinuousCornerRadius(double radius) {
    setCornerRadius(radius, true, CornerMask::All);
}

// Rounds internal backdrop, tint overlay, content, and glass SDF shapes without setting clipsToBounds on
// `layer`, so outer drop and ring shadows remain unclipped.
void VisualEffectView::setCornerRadius(double radius, bool continuous, CornerMask maskedCorners) {
    ensureConfigured();
    const double sanitized = std::isfinite(radius) ? std::max(0.0, radius) : 0.0;
    storage_->explicitCornerConfig = ExplicitCornerConfiguration{sanitized, continuous, maskedCorners};

    const lightmorph::CornerCurve curve =
        continuous ? lightmorph::CornerCurve::Continuous : lightmorph::CornerCurve::Circular;
    storage_->syncingLayerCorners = true;
    if (maskedCorners == CornerMask::All || sanitized == 0.0) {
        const double uniform = (maskedCorners == CornerMask::None) ? 0.0 : sanitized;
        layer()->setCornerRadius(uniform);
    } else {
        const lightmorph::CornerRadii radii{
            contains(maskedCorners, CornerMask::MinXMinY) ? sanitized : 0.0,
            contains(maskedCorners, CornerMask::MinXMaxY) ? sanitized : 0.0,
            contains(maskedCorners, CornerMask::MaxXMaxY) ? sanitized : 0.0,
            contains(maskedCorners, CornerMask::MaxXMinY) ? sanitized : 0.0,
        };
        layer()->setCornerRadii(radii);
    }
    layer()->setCornerCurve(curve);
    storage_->lastSyncedLayerRadii = layer()->cornerRadii();
    storage_->lastSyncedExplicitRadii = layer()->hasExplicitCornerRadii();
    storage_->lastSyncedLayerCurve = layer()->cornerCurve();
    storage_->syncingLayerCorners = false;

    syncCornerGeometry();
}

double VisualEffectView::effectiveCornerRadius() const {
    if (storage_->explicitCornerConfig.has_value()) {
        if (storage_->explicitCornerConfig->maskedCorners == CornerMask::None) {
            return 0.0;
        }
        return storage_->explicitCornerConfig->radius;
    }
    const double uniform = layer()->cornerRadius();
    if (!std::isnan(uniform)) {
        return uniform;
    }
    const auto &radii = layer()->cornerRadii();
    return std::max({radii.topLeft, radii.bottomLeft, radii.bottomRight, radii.topRight});
}

// BlurEffect views hit-test as opaque, returning `shared_from_this` when `pointInside(point)` is
// true and no subview inside `contentView` was hit. GlassEffect platters likewise hit-test their filled
// bounds so interactive Flex platters receive contact, while empty/container/vibrancy-only views pass
// through untouched regions.
std::shared_ptr<View> VisualEffectView::hitTest(lightmorph::Point point) {
    ensureConfigured();
    if (isHidden() || !isUserInteractionEnabled() || alpha() <= 0.01 || !pointInside(point)) {
        return nullptr;
    }

    if (storage_->contentView && storage_->contentView->superview().get() == this) {
        if (const auto local = convertPointToView(point, storage_->contentView)) {
            if (const auto hit = storage_->contentView->hitTest(*local)) {
                if (hit != storage_->contentView) {
                    return hit;
                }
            }
        }
    }

    const bool hitsPlatter = (dynamic_cast<const BlurEffect *>(storage_->effect.get()) != nullptr) ||
                             (dynamic_cast<const GlassEffect *>(storage_->effect.get()) != nullptr);
    if (hitsPlatter) {
        return shared_from_this();
    }
    return nullptr;
}

std::shared_ptr<detail::glass::GlassGroupView> VisualEffectView::glassGroupViewForTesting() const {
    auto *self = const_cast<VisualEffectView *>(this);
    self->ensureConfigured();
    if (dynamic_cast<const GlassContainerEffect *>(storage_->effect.get()) != nullptr) {
        self->notifyDescendantGlassViews();
        if (storage_->containerGlassBuckets.empty()) {
            self->ensureContainerGlassBucket(GlassEffectStyle::Regular, std::nullopt);
        }
        for (const auto &bucket : storage_->containerGlassBuckets) {
            if (bucket.groupView) {
                bucket.groupView->layoutIfNeeded();
            }
        }
        return storage_->containerGlassBuckets.empty() ? nullptr
                                                       : storage_->containerGlassBuckets.front().groupView;
    }
    if (dynamic_cast<const GlassEffect *>(storage_->effect.get()) != nullptr) {
        self->refreshGlassContainerAttachment();
        const auto group = storage_->registeredGlassGroup.lock();
        if (group) {
            group->layoutIfNeeded();
        }
        return group;
    }
    if (storage_->transitionKind == Storage::TransitionKind::Glass) {
        return storage_->standaloneGlassGroupView;
    }
    return nullptr;
}

std::shared_ptr<lightmorph::BackdropLayer> VisualEffectView::backdropLayerForTesting() const {
    const_cast<VisualEffectView *>(this)->ensureConfigured();
    if (storage_->backdropView && storage_->backdropView->superview().get() == this) {
        return storage_->backdropView->backdropLayer();
    }
    return nullptr;
}

std::shared_ptr<lightmorph::Layer> VisualEffectView::tintOverlayLayerForTesting() const {
    const_cast<VisualEffectView *>(this)->ensureConfigured();
    if (storage_->tintOverlayView && storage_->tintOverlayView->superview().get() == this) {
        return storage_->tintOverlayView->layer();
    }
    return nullptr;
}

// Sizes internal backdrop, tint, and content views directly to `bounds` and refreshes
// glass resolution on size changes.
void VisualEffectView::layoutSubviews() {
    View::layoutSubviews();
    ensureConfigured();

    const lightmorph::Rect rect = bounds();
    if (storage_->backdropView && storage_->backdropView->superview().get() == this) {
        storage_->backdropView->setFrame(rect);
        storage_->backdropView->layoutIfNeeded();
    }
    if (storage_->tintOverlayView && storage_->tintOverlayView->superview().get() == this) {
        storage_->tintOverlayView->setFrame(rect);
    }
    if (storage_->contentView && storage_->contentView->superview().get() == this) {
        storage_->contentView->setFrame(rect);
    }

    if (const auto *glass = dynamic_cast<const GlassEffect *>(storage_->effect.get())) {
        refreshGlassContainerAttachment();
        if (storage_->standaloneGlassGroupView &&
            storage_->transitionKind != Storage::TransitionKind::Glass &&
            rect.size != storage_->lastResolvedGlassSize) {
            const auto resolved = detail::glass::GlassMaterialProvider::resolve(makeGlassConfiguration(
                glass->style() == GlassEffectStyle::Clear ? detail::glass::GlassVariant::Clear
                                                          : detail::glass::GlassVariant::Regular,
                rect.size,
                traitCollection(),
                glass->tintColor(),
                storage_->glassTintAmountOverride
            ));
            storage_->presentedGlass = resolved;
            storage_->hasPresentedGlass = true;
            storage_->lastResolvedGlassSize = rect.size;
            storage_->standaloneGlassGroupView->setResolvedGlass(resolved);
        }
        if (const auto group = storage_->registeredGlassGroup.lock()) {
            group->layoutIfNeeded();
        }
        if (auto *ancestorContainer = ancestorGlassContainerView()) {
            ancestorContainer->refreshContainerBucketMaterials();
        }
    } else if (dynamic_cast<const GlassContainerEffect *>(storage_->effect.get()) != nullptr) {
        notifyDescendantGlassViews();
        for (auto &bucket : storage_->containerGlassBuckets) {
            if (bucket.groupView) {
                bucket.groupView->layoutIfNeeded();
            }
        }
        refreshContainerBucketMaterials();
    }
}

// Re-evaluates dynamic blur, vibrancy, and glass recipes when userInterfaceStyle, userInterfaceLevel, or
// displayScale changes.
void VisualEffectView::traitCollectionDidChange(const TraitCollection &previous) {
    View::traitCollectionDidChange(previous);
    ensureConfigured();

    const auto &current = traitCollection();
    const bool styleChanged =
        previous.userInterfaceStyle != current.userInterfaceStyle ||
        previous.accessibilityReduceTransparency != current.accessibilityReduceTransparency ||
        previous.accessibilityContrast != current.accessibilityContrast;
    const bool levelChanged = (previous.userInterfaceLevel != current.userInterfaceLevel);
    const bool scaleChanged = (previous.displayScale != current.displayScale);
    if (!styleChanged && !levelChanged && !scaleChanged) {
        return;
    }

    if (const auto *blur = dynamic_cast<const BlurEffect *>(storage_->effect.get())) {
        bool needsUpdate = false;
        if (blur->isSystemMaterial()) {
            const BlurEffectStyle s = *blur->style();
            const bool isDynamic =
                (s == BlurEffectStyle::SystemUltraThinMaterial || s == BlurEffectStyle::SystemThinMaterial ||
                 s == BlurEffectStyle::SystemMaterial || s == BlurEffectStyle::SystemThickMaterial ||
                 s == BlurEffectStyle::SystemChromeMaterial);
            needsUpdate = isDynamic && (styleChanged || levelChanged);
        } else if (blur->style().has_value()) {
            const BlurEffectStyle s = *blur->style();
            const bool isAutomatic = (s == BlurEffectStyle::Regular || s == BlurEffectStyle::Prominent);
            needsUpdate = scaleChanged || (isAutomatic && styleChanged);
        }
        if (needsUpdate ||
            previous.accessibilityReduceTransparency != current.accessibilityReduceTransparency) {
            const double duration = detail::ViewAnimationState::currentAnimationDuration();
            if (duration > 0.0 && storage_->presentedBlur.order != BlurFilterOrder::None) {
                const BlurRecipe target = resolveBlurRecipe(*blur, current);
                storage_->beginTransition(Storage::TransitionKind::Blur, *this);
                storage_->blurFrom = storage_->presentedBlur;
                storage_->blurTo = target;
                storage_->blurForceBrightness =
                    (storage_->blurFrom.brightness != 0.0) || (target.brightness != 0.0);
                setNeedsAnimationUpdate();
            } else {
                storage_->transitionKind = Storage::TransitionKind::None;
                View::performWithoutAnimation([this] { applyEffectImmediate(); });
            }
        }
        return;
    }

    if (const auto *vibrancy = dynamic_cast<const VibrancyEffect *>(storage_->effect.get())) {
        if (styleChanged && !vibrancy->usesVibrantMatrix()) {
            updateContentViewTraits();
        }
        return;
    }

    if (const auto *glass = dynamic_cast<const GlassEffect *>(storage_->effect.get())) {
        if (styleChanged || scaleChanged) {
            refreshGlass(*glass);
        }
        return;
    }

    if (dynamic_cast<const GlassContainerEffect *>(storage_->effect.get()) != nullptr) {
        if (styleChanged || scaleChanged) {
            storage_->transitionKind = Storage::TransitionKind::None;
            View::performWithoutAnimation([this] { applyEffectImmediate(); });
        }
    }
}

void VisualEffectView::refreshGlass(const GlassEffect &glass) {
    const double duration = detail::ViewAnimationState::currentAnimationDuration();
    if (duration > 0.0 && storage_->hasPresentedGlass && storage_->standaloneGlassGroupView &&
        ancestorGlassContainerView() == nullptr) {
        const auto target = detail::glass::GlassMaterialProvider::resolve(makeGlassConfiguration(
            glass.style() == GlassEffectStyle::Clear ? detail::glass::GlassVariant::Clear
                                                     : detail::glass::GlassVariant::Regular,
            bounds().size,
            traitCollection(),
            glass.tintColor(),
            storage_->glassTintAmountOverride
        ));
        storage_->beginTransition(Storage::TransitionKind::Glass, *this);
        storage_->glassFrom = storage_->presentedGlass;
        storage_->glassTo = target;
        setNeedsAnimationUpdate();
    } else {
        storage_->transitionKind = Storage::TransitionKind::None;
        View::performWithoutAnimation([this] { applyEffectImmediate(); });
    }
}

void VisualEffectView::updateGlassTintSubscription() {
    const bool drawsGlass = dynamic_cast<const GlassContainerEffect *>(storage_->effect.get()) != nullptr ||
                            (dynamic_cast<const GlassEffect *>(storage_->effect.get()) != nullptr &&
                             storage_->standaloneGlassGroupView);
    if (!drawsGlass || storage_->glassTintAmountOverride) {
        storage_->glassTintSubscription = {};
        return;
    }
    if (storage_->glassTintSubscription) {
        return;
    }
    const std::weak_ptr<VisualEffectView> weak =
        std::static_pointer_cast<VisualEffectView>(shared_from_this());
    storage_->glassTintSubscription = detail::GlobalState::shared().observeGlassTintAmount([weak] {
        if (const auto view = weak.lock()) {
            view->glassTintAmountDidChange();
        }
    });
}

void VisualEffectView::glassTintAmountDidChange() {
    if (dynamic_cast<const GlassContainerEffect *>(storage_->effect.get()) != nullptr) {
        refreshContainerBucketMaterials(true);
        return;
    }
    const auto *glass = dynamic_cast<const GlassEffect *>(storage_->effect.get());
    if (!glass) {
        return;
    }
    if (storage_->transitionKind == Storage::TransitionKind::Glass) {
        // A running transition keeps its progress and ends at the new material.
        storage_->glassTo = detail::glass::GlassMaterialProvider::resolve(makeGlassConfiguration(
            glass->style() == GlassEffectStyle::Clear ? detail::glass::GlassVariant::Clear
                                                      : detail::glass::GlassVariant::Regular,
            bounds().size,
            traitCollection(),
            glass->tintColor(),
            storage_->glassTintAmountOverride
        ));
        return;
    }
    refreshGlass(*glass);
}

void VisualEffectView::didMoveToWindow() {
    View::didMoveToWindow();
    ensureConfigured();
    if (dynamic_cast<const GlassEffect *>(storage_->effect.get()) != nullptr) {
        refreshGlassContainerAttachment();
    } else if (dynamic_cast<const GlassContainerEffect *>(storage_->effect.get()) != nullptr) {
        notifyDescendantGlassViews();
    }
}

void VisualEffectView::didMoveFromWindow(
    const std::shared_ptr<View> &fromWindow, const std::shared_ptr<View> &toWindow
) {
    View::didMoveFromWindow(fromWindow, toWindow);
    ensureConfigured();
    if (dynamic_cast<const GlassEffect *>(storage_->effect.get()) != nullptr) {
        refreshGlassContainerAttachment();
    } else if (dynamic_cast<const GlassContainerEffect *>(storage_->effect.get()) != nullptr) {
        notifyDescendantGlassViews();
    }
}

bool VisualEffectView::advanceAnimations(double timestamp) {
    if (storage_->transitionKind == Storage::TransitionKind::None) {
        return false;
    }

    if (!storage_->transitionStartTime.has_value()) {
        storage_->transitionStartTime = timestamp;
    }
    // It does not turn around where a spring goes past its end: what is gone does not come back.
    const double elapsed = std::max(0.0, timestamp - *storage_->transitionStartTime);
    const double progress = std::clamp(
        std::max(
            storage_->transitionProgress, storage_->transitionCurve ? storage_->transitionCurve(elapsed) : 1
        ),
        0.0,
        1.0
    );
    storage_->transitionProgress = progress;

    if (storage_->transitionKind == Storage::TransitionKind::Blur) {
        if (progress >= 1.0) {
            storage_->endTransition();
            View::performWithoutAnimation([this] { applyEffectImmediate(); });
            return false;
        }

        const BlurRecipe current = interpolateBlurRecipe(storage_->blurFrom, storage_->blurTo, progress);
        storage_->presentedBlur = current;
        if (storage_->backdropView) {
            storage_->backdropView->backdropLayer()->setScale(current.backdropScale);
            storage_->backdropView->backdropLayer()->setFilters(
                buildBackdropFilters(current, storage_->blurForceBrightness)
            );
            storage_->backdropView->setOwnColor(ownColorOf(current));
        }
        if (current.hasOverlay && storage_->tintOverlayView) {
            storage_->tintOverlayView->layer()->setBackgroundColor(
                lightmorph::Color{
                    current.overlayWhite, current.overlayWhite, current.overlayWhite, current.overlayAlpha
                }
            );
        }
        return true;
    }

    if (storage_->transitionKind == Storage::TransitionKind::Glass) {
        if (progress >= 1.0) {
            storage_->endTransition();
            View::performWithoutAnimation([this] { applyEffectImmediate(); });
            return false;
        }

        const auto current =
            detail::glass::ResolvedGlass::interpolated(storage_->glassFrom, storage_->glassTo, progress);
        storage_->presentedGlass = current;
        storage_->hasPresentedGlass = true;
        if (storage_->standaloneGlassGroupView) {
            storage_->standaloneGlassGroupView->setResolvedGlass(current);
        }
        return true;
    }

    return false;
}

void VisualEffectView::ensureConfigured() {
    if (storage_->configured || weak_from_this().expired()) {
        return;
    }
    storage_->configured = true;
    storage_->lastSyncedLayerRadii = layer()->cornerRadii();
    storage_->lastSyncedExplicitRadii = layer()->hasExplicitCornerRadii();
    storage_->lastSyncedLayerCurve = layer()->cornerCurve();

    layer()->addChangeObserver(storage_.get(), [this](lightmorph::LayerChange) {
        if (storage_->syncingLayerCorners) {
            return;
        }
        if (storage_->explicitCornerConfig.has_value()) {
            const bool changed = (layer()->cornerRadii() != storage_->lastSyncedLayerRadii) ||
                                 (layer()->hasExplicitCornerRadii() != storage_->lastSyncedExplicitRadii) ||
                                 (layer()->cornerCurve() != storage_->lastSyncedLayerCurve);
            if (changed) {
                storage_->explicitCornerConfig.reset();
            }
        }
        storage_->lastSyncedLayerRadii = layer()->cornerRadii();
        storage_->lastSyncedExplicitRadii = layer()->hasExplicitCornerRadii();
        storage_->lastSyncedLayerCurve = layer()->cornerCurve();
        syncCornerGeometry();
    });

    View::performWithoutAnimation([this] { applyEffectImmediate(); });
}

void VisualEffectView::applyEffectImmediate() {
    const auto *blur = dynamic_cast<const BlurEffect *>(storage_->effect.get());
    const auto *vibrancy = dynamic_cast<const VibrancyEffect *>(storage_->effect.get());
    const auto *glass = dynamic_cast<const GlassEffect *>(storage_->effect.get());
    const auto *container = dynamic_cast<const GlassContainerEffect *>(storage_->effect.get());

    // Tear down FlexInteraction unless an interactive GlassEffect remains active.
    if (!glass || !glass->isInteractive()) {
        if (storage_->flexInteraction) {
            removeInteraction(storage_->flexInteraction);
            storage_->flexInteraction.reset();
        }
    }

    // Tear down GlassEffect registration if no longer hosting GlassEffect.
    if (!glass) {
        if (const auto group = storage_->registeredGlassGroup.lock()) {
            group->removeTrackedElement(shared_from_this());
            storage_->registeredGlassGroup.reset();
        }
        if (storage_->standaloneGlassGroupView) {
            storage_->standaloneGlassGroupView->removeFromSuperview();
            storage_->standaloneGlassGroupView.reset();
        }
        storage_->hasPresentedGlass = false;
    }

    // Tear down GlassContainerEffect group views if no longer hosting GlassContainerEffect.
    if (!container && !storage_->containerGlassBuckets.empty()) {
        for (auto &bucket : storage_->containerGlassBuckets) {
            if (bucket.groupView) {
                bucket.groupView->removeFromSuperview();
            }
        }
        storage_->containerGlassBuckets.clear();
        notifyDescendantGlassViews();
    }

    // Tear down BlurEffect views if no longer hosting BlurEffect.
    if (!blur) {
        if (storage_->backdropView) {
            storage_->backdropView->removeFromSuperview();
        }
        if (storage_->tintOverlayView) {
            storage_->tintOverlayView->removeFromSuperview();
        }
        storage_->presentedBlur = BlurRecipe{};
    }

    const lightmorph::Rect rect = bounds();

    if (blur) {
        const BlurRecipe recipe = resolveBlurRecipe(*blur, traitCollection());
        storage_->presentedBlur = recipe;

        if (!storage_->backdropView) {
            storage_->backdropView = std::make_shared<BackdropHostView>(storage_->backdropGroupName);
        }
        storage_->backdropView->setFrame(rect);
        if (storage_->backdropView->superview().get() != this) {
            insertSubview(storage_->backdropView, 0);
        }
        storage_->backdropView->layoutIfNeeded();
        storage_->backdropView->backdropLayer()->setScale(recipe.backdropScale);
        storage_->backdropView->backdropLayer()->setFilters(buildBackdropFilters(recipe, false));
        storage_->backdropView->setOwnColor(ownColorOf(recipe));

        if (recipe.hasOverlay) {
            if (!storage_->tintOverlayView) {
                storage_->tintOverlayView = std::make_shared<View>();
                storage_->tintOverlayView->setUserInteractionEnabled(false);
                storage_->tintOverlayView->setShouldAdaptToMaterials(false);
                storage_->tintOverlayView->layer()->setName("VisualEffectTintOverlay");
            }
            storage_->tintOverlayView->setFrame(rect);
            if (storage_->tintOverlayView->superview().get() != this) {
                insertSubview(storage_->tintOverlayView, 1);
            }
            storage_->tintOverlayView->layer()->setBackgroundColor(
                lightmorph::Color{
                    recipe.overlayWhite, recipe.overlayWhite, recipe.overlayWhite, recipe.overlayAlpha
                }
            );
        } else if (storage_->tintOverlayView) {
            storage_->tintOverlayView->removeFromSuperview();
        }

        // Keep contentView above backdrop and tint overlay views.
        if (storage_->contentView && storage_->contentView->superview().get() == this) {
            addSubview(storage_->contentView);
            storage_->contentView->setFrame(rect);
        }
    } else if (vibrancy) {
        if (!storage_->contentView) {
            auto view = std::make_shared<View>();
            view->setUserInteractionEnabled(true);
            view->setClipsToBounds(false);
            view->setShouldAdaptToMaterials(false);
            view->layer()->setName("VisualEffectContentView");
            view->setFrame(rect);
            storage_->contentView = std::move(view);
            addSubview(storage_->contentView);
        } else if (storage_->contentView->superview().get() != this) {
            addSubview(storage_->contentView);
            storage_->contentView->setFrame(rect);
        }
    } else if (glass) {
        if (glass->isInteractive()) {
            if (!storage_->flexInteraction) {
                storage_->flexInteraction = std::make_shared<FlexInteraction>();
                addInteraction(storage_->flexInteraction);
            }
            FlexGlowConfiguration glow;
            glow.clearGlass = (glass->style() == GlassEffectStyle::Clear);
            storage_->flexInteraction->setGlowConfiguration(glow);
        }
        storage_->lastResolvedGlassSize = {-1.0, -1.0};
        refreshGlassContainerAttachment();
    } else if (container) {
        for (auto &bucket : storage_->containerGlassBuckets) {
            if (!bucket.groupView) {
                continue;
            }
            if (bucket.groupView->superview().get() != this) {
                insertPrivateSubview(bucket.groupView, 0);
                detachPrivateGlassClipping(bucket.groupView);
            }
            bucket.groupView->setSmoothness(container->spacing());
        }
        notifyDescendantGlassViews();
        for (const auto &bucket : storage_->containerGlassBuckets) {
            if (bucket.groupView) {
                bucket.groupView->layoutIfNeeded();
            }
        }
        refreshContainerBucketMaterials(true);
    }

    updateGlassTintSubscription();
    updateContentViewTraits();
    syncCornerGeometry();
}

void VisualEffectView::refreshGlassContainerAttachment() {
    const auto *glass = dynamic_cast<const GlassEffect *>(storage_->effect.get());
    if (!glass) {
        return;
    }
    // It has its own until it has appeared.
    if (storage_->transitionKind == Storage::TransitionKind::Glass && storage_->standaloneGlassGroupView) {
        return;
    }

    auto *ancestorContainer = ancestorGlassContainerView();
    const auto ancestorGroup =
        ancestorContainer ? ancestorContainer->ensureContainerGlassBucket(glass->style(), glass->tintColor())
                          : nullptr;
    const auto currentGroup = storage_->registeredGlassGroup.lock();

    if (ancestorGroup) {
        if (currentGroup && currentGroup != ancestorGroup) {
            currentGroup->removeTrackedElement(shared_from_this());
        }
        if (storage_->standaloneGlassGroupView) {
            storage_->standaloneGlassGroupView->removeFromSuperview();
            storage_->standaloneGlassGroupView.reset();
        }
        ancestorGroup->addTrackedElement(shared_from_this());
        ancestorGroup->setTrackedElementUnion(shared_from_this(), storage_->glassUnionIdentifier);
        storage_->registeredGlassGroup = ancestorGroup;
        storage_->hasPresentedGlass = false;

        // Register weak back-reference on the ancestor container so container removal re-homes children.
        const auto selfPtr = std::static_pointer_cast<VisualEffectView>(shared_from_this());
        const bool alreadyRecorded = std::any_of(
            ancestorContainer->storage_->trackedDescendants.begin(),
            ancestorContainer->storage_->trackedDescendants.end(),
            [&](const std::weak_ptr<VisualEffectView> &entry) { return entry.lock() == selfPtr; }
        );
        if (!alreadyRecorded) {
            ancestorContainer->storage_->trackedDescendants.push_back(selfPtr);
        }
        ancestorContainer->refreshContainerBucketMaterials();
        // The container's subscription covers the glass it draws for this view.
        updateGlassTintSubscription();
        return;
    }

    if (currentGroup && currentGroup != storage_->standaloneGlassGroupView) {
        currentGroup->removeTrackedElement(shared_from_this());
    }

    if (!storage_->standaloneGlassGroupView) {
        storage_->standaloneGlassGroupView =
            std::make_shared<detail::glass::GlassGroupView>(storage_->backdropGroupName);
        storage_->standaloneGlassGroupView->setSmoothness(0.0);
        insertPrivateSubview(storage_->standaloneGlassGroupView, 0);
        detachPrivateGlassClipping(storage_->standaloneGlassGroupView);
    } else if (storage_->standaloneGlassGroupView->superview().get() != this) {
        insertPrivateSubview(storage_->standaloneGlassGroupView, 0);
        detachPrivateGlassClipping(storage_->standaloneGlassGroupView);
    }

    storage_->standaloneGlassGroupView->addTrackedElement(shared_from_this());
    storage_->registeredGlassGroup = storage_->standaloneGlassGroupView;

    if (storage_->transitionKind != Storage::TransitionKind::Glass) {
        const lightmorph::Size size = bounds().size;
        const auto resolved = detail::glass::GlassMaterialProvider::resolve(makeGlassConfiguration(
            glass->style() == GlassEffectStyle::Clear ? detail::glass::GlassVariant::Clear
                                                      : detail::glass::GlassVariant::Regular,
            size,
            traitCollection(),
            glass->tintColor(),
            storage_->glassTintAmountOverride
        ));
        storage_->presentedGlass = resolved;
        storage_->hasPresentedGlass = true;
        storage_->lastResolvedGlassSize = size;
        storage_->standaloneGlassGroupView->setResolvedGlass(resolved);
    }
    updateGlassTintSubscription();
}

void VisualEffectView::notifyDescendantGlassViews() {
    auto previousDescendants = std::move(storage_->trackedDescendants);
    storage_->trackedDescendants.clear();

    for (const auto &weakDescendant : previousDescendants) {
        if (const auto descendant = weakDescendant.lock()) {
            descendant->ensureConfigured();
            descendant->refreshGlassContainerAttachment();
        }
    }

    const auto visitSubtree = [](auto &self, const std::shared_ptr<View> &node) -> void {
        for (const auto &child : node->subviews()) {
            if (auto *vev = dynamic_cast<VisualEffectView *>(child.get())) {
                vev->ensureConfigured();
                if (dynamic_cast<const GlassEffect *>(vev->storage_->effect.get()) != nullptr) {
                    vev->refreshGlassContainerAttachment();
                }
                if (dynamic_cast<const GlassContainerEffect *>(vev->storage_->effect.get()) != nullptr) {
                    // A nested GlassContainerEffect owns its own descendants.
                    continue;
                }
            }
            self(self, child);
        }
    };
    visitSubtree(visitSubtree, shared_from_this());
}

VisualEffectView *VisualEffectView::ancestorGlassContainerView() const {
    for (auto ancestor = superview(); ancestor; ancestor = ancestor->superview()) {
        if (auto *vev = dynamic_cast<VisualEffectView *>(ancestor.get())) {
            vev->ensureConfigured();
            if (dynamic_cast<const GlassContainerEffect *>(vev->storage_->effect.get()) != nullptr) {
                return vev;
            }
            if (dynamic_cast<const GlassEffect *>(vev->storage_->effect.get()) != nullptr) {
                // Glass on top of glass is not beside it, to join it.
                return nullptr;
            }
        }
    }
    return nullptr;
}

// Partitions grouped child GlassEffect views into one GlassGroupView per (GlassEffectStyle, tintColor)
// material configuration so siblings with the same material merge smoothly while distinct materials
// (e.g. Regular vs Clear or tinted) preserve their individual glass recipes.
std::shared_ptr<detail::glass::GlassGroupView>
VisualEffectView::ensureContainerGlassBucket(GlassEffectStyle style, const std::optional<Color> &tintColor) {
    const auto *container = dynamic_cast<const GlassContainerEffect *>(storage_->effect.get());
    if (!container) {
        return nullptr;
    }

    for (auto &bucket : storage_->containerGlassBuckets) {
        if (bucket.style == style && bucket.tintColor == tintColor && bucket.groupView) {
            if (bucket.groupView->superview().get() != this) {
                insertPrivateSubview(bucket.groupView, 0);
                detachPrivateGlassClipping(bucket.groupView);
            }
            bucket.groupView->setSmoothness(container->spacing());
            return bucket.groupView;
        }
    }

    auto groupView = std::make_shared<detail::glass::GlassGroupView>(storage_->backdropGroupName);
    groupView->layer()->setName("VisualEffectContainerGlassGroup");
    groupView->setSmoothness(container->spacing());
    insertPrivateSubview(groupView, static_cast<size_t>(storage_->containerGlassBuckets.size()));
    detachPrivateGlassClipping(groupView);

    const lightmorph::Size size = bounds().size;
    const auto resolved = detail::glass::GlassMaterialProvider::resolve(makeGlassConfiguration(
        style == GlassEffectStyle::Clear ? detail::glass::GlassVariant::Clear
                                         : detail::glass::GlassVariant::Regular,
        size,
        traitCollection(),
        tintColor,
        storage_->glassTintAmountOverride
    ));
    groupView->setResolvedGlass(resolved);

    storage_->containerGlassBuckets.push_back(
        Storage::ContainerGlassBucket{
            .style = style,
            .tintColor = tintColor,
            .groupView = groupView,
            .lastResolvedSize = {-1.0, -1.0},
        }
    );
    return groupView;
}

void VisualEffectView::refreshContainerBucketMaterials(bool force) {
    for (auto &bucket : storage_->containerGlassBuckets) {
        if (!bucket.groupView) {
            continue;
        }
        const lightmorph::Size materialSize = contourBoundsSize(*bucket.groupView, bounds().size);
        if (!force && materialSize == bucket.lastResolvedSize) {
            continue;
        }
        const auto resolved = detail::glass::GlassMaterialProvider::resolve(makeGlassConfiguration(
            bucket.style == GlassEffectStyle::Clear ? detail::glass::GlassVariant::Clear
                                                    : detail::glass::GlassVariant::Regular,
            materialSize,
            traitCollection(),
            bucket.tintColor,
            storage_->glassTintAmountOverride
        ));
        bucket.lastResolvedSize = materialSize;
        bucket.groupView->setResolvedGlass(resolved);
    }
}

// Propagates uniform or per-corner radii and corner curve onto internal backdrop, tint overlay, and
// content layers.
void VisualEffectView::syncCornerGeometry() {
    const bool explicitRadii = layer()->hasExplicitCornerRadii();
    const lightmorph::CornerRadii radii = layer()->cornerRadii();
    const double uniformRadius = explicitRadii ? 0.0 : layer()->cornerRadius();
    const lightmorph::CornerCurve curve = layer()->cornerCurve();
    const bool hasRounded = layer()->hasRoundedCorners();

    const auto applyToLayer = [&](const std::shared_ptr<lightmorph::Layer> &target, bool clipWhenRounded) {
        if (!target) {
            return;
        }
        if (explicitRadii) {
            target->setCornerRadii(radii);
        } else {
            target->setCornerRadius(uniformRadius);
        }
        target->setCornerCurve(curve);
        if (clipWhenRounded) {
            target->setClipToBounds(hasRounded);
        }
    };

    if (storage_->backdropView) {
        applyToLayer(storage_->backdropView->layer(), true);
        applyToLayer(storage_->backdropView->backdropLayer(), true);
    }
    if (storage_->tintOverlayView) {
        applyToLayer(storage_->tintOverlayView->layer(), true);
    }
    if (storage_->contentView) {
        applyToLayer(storage_->contentView->layer(), false);
    }
}

void VisualEffectView::updateContentViewTraits() {
    if (!storage_->contentView) {
        return;
    }

    const auto *blur = dynamic_cast<const BlurEffect *>(storage_->effect.get());
    const auto *vibrancy = dynamic_cast<const VibrancyEffect *>(storage_->effect.get());
    const auto *glass = dynamic_cast<const GlassEffect *>(storage_->effect.get());

    TraitCollection overrides;
    if (blur) {
        overrides.vibrancy = UserInterfaceVibrancy::Vibrant;
        storage_->contentView->setTextShouldRenderWithTintColor(false);
        storage_->contentView->setContentEffects({});
        if (storage_->ownsContentViewTint) {
            storage_->contentView->setTintColor(std::nullopt);
            storage_->ownsContentViewTint = false;
        }
    } else if (vibrancy) {
        overrides.vibrancy = UserInterfaceVibrancy::Vibrant;
        storage_->contentView->setTextShouldRenderWithTintColor(true);
        if (vibrancy->usesVibrantMatrix()) {
            storage_->contentView->setContentEffects({*vibrancy});
            storage_->contentView->setTintColor(
                Color::withWhite(1.0f, static_cast<float>(vibrancy->tintAlpha()))
            );
            storage_->ownsContentViewTint = true;
        } else {
            storage_->contentView->setContentEffects({});
            storage_->contentView->setTintColor(resolveTintOnlyVibrancyColor(*vibrancy, traitCollection()));
            storage_->ownsContentViewTint = true;
        }
    } else if (glass) {
        overrides.vibrancy = UserInterfaceVibrancy::Vibrant;
        overrides.userInterfaceRenderingMode = UserInterfaceRenderingMode::Materials;
        overrides.suggestedMonochromaticTreatment = MonochromaticTreatment::VibrantColorMatrix;
        storage_->contentView->setTextShouldRenderWithTintColor(false);
        storage_->contentView->setContentEffects({});
        if (storage_->ownsContentViewTint) {
            storage_->contentView->setTintColor(std::nullopt);
            storage_->ownsContentViewTint = false;
        }
    } else {
        storage_->contentView->setTextShouldRenderWithTintColor(false);
        storage_->contentView->setContentEffects({});
        if (storage_->ownsContentViewTint) {
            storage_->contentView->setTintColor(std::nullopt);
            storage_->ownsContentViewTint = false;
        }
    }

    storage_->contentView->setTraitOverrides(overrides);
}

} // namespace morphglass
