//
//  Created by ktiays on 2026/9/24.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Scene/ColorMatrix.h"
#include "Scene/Layer.h"
#include "Morphglass/Traits/TraitCollection.h"
#include <optional>

namespace morphglass::detail::glass {
enum class GlassVariant { Regular, Clear, Control, Slider, Loupe, Keyboard, Dock };

// Inputs from which a glass recipe is resolved. Shape size and color scheme determine the resolved
// parameters; Unspecified user interface style resolves as Light.
struct GlassConfiguration {
    GlassVariant variant = GlassVariant::Regular;
    lightmorph::Size size;
    UserInterfaceStyle userInterfaceStyle = UserInterfaceStyle::Light;
    std::optional<lightmorph::Color> controlTint;
    // Display scale of the environment in which the glass resolves.
    double displayScale = 3;
    // The glass tint amount, clear (0) to tinted (1), in place of the system's (GlobalState). Lenses do not
    // follow either.
    std::optional<double> tintAmount;
    // Glass that hides what is behind it. Lenses do not follow it either.
    bool reducesTransparency = false;
    // Glass that stands out more from what is behind it and from what is on it, as a person asks for.
    bool increasesContrast = false;
};

// Whether what has these traits is the content of a glass.
inline bool isOnGlass(const TraitCollection &traits) {
    return traits.userInterfaceRenderingMode == UserInterfaceRenderingMode::Materials;
}

// How a glass recipe chooses the resolution of its backdrop capture. Fixed stores an explicit scale;
// Perceptual estimates the scale from blur parameters.
struct GlassBackdropScale {
    enum class Kind { Fixed, Perceptual };
    Kind kind = Kind::Perceptual;
    double value = 0;

    bool operator==(const GlassBackdropScale &) const = default;
};

// Resolved layer inputs for a glass surface. Every scalar field interpolates linearly so glass can
// animate smoothly between sizes, variants, or from identity().
struct ResolvedGlass {
    // Element gradient ovalization applied to contour shapes.
    double gradientOvalization = 0;
    // Background refraction.
    double innerRefractionAmount = 0;
    double innerRefractionHeight = 0;
    double outerRefractionAmount = 0;
    double outerRefractionHeight = 0;
    double outerRefractionDistance = 0;
    double outerRefractionOpacity = 0;
    // Background blur distances and per-band opacities.
    double blurRadius = 0;
    double blurDistance = 0;
    double blurDistance1 = 0;
    double blurOpacity0 = 0;
    double blurOpacity1 = 0;
    double blurOpacity2 = 0;
    double blurOpacity3 = 0;
    double blurFillRadius = 0;
    double blurFillDarkenOpacity = 0;
    double blurFillLightenOpacity = 0;
    double blurFillNormalOpacity = 0;
    // Background face color transfer and fill.
    double faceWhite = 1;
    double faceBlack = 0;
    double faceSaturation = 1;
    double faceFillOpacity = 0;
    // The face fill's gray level, white (1) to black (0).
    double faceFillWhite = 1;
    double faceOpacity = 0;
    // Maximum face luminance on an SDR target.
    double faceMaxLuminance = 1;
    // What a tint turns the face to without luminance and at full luminance; a clear tint has no opacity.
    lightmorph::Color tintShade{0, 0, 0, 1};
    lightmorph::Color tintLight{1, 1, 1, 1};
    double tintOpacity = 0;
    // Whether the tint colors the rim outside of the shape too. Not animatable: interpolation takes the
    // destination's value.
    bool tintCoversRim = false;
    // Edge bleed (bleed amount and bleed height share one value).
    double bleed = 0;
    double bleedBlurRadius = 0;
    double bleedOpacity = 0;
    double bleedDistance = 0;
    double bleedWhite = 1;
    double bleedBlack = 0;
    double bleedSaturation = 1;
    // Whether bleed uses a darken blend. Not animatable: interpolation takes the destination's value.
    bool bleedDarkenBlend = true;
    // Ring shadow.
    double ringShadowWidth = 0;
    double ringShadowBlurRadius = 0;
    double ringShadowOffset = 0;
    double ringShadowOpacity = 0;
    double ringShadowMask = 1;
    // Drop shadow (shadowRadius is the filter's radius parameter, not a Gaussian standard deviation).
    double shadowOpacity = 0;
    double shadowRadius = 0;
    double shadowOffset = 0;
    lightmorph::Color shadowColor{0, 0, 0, 0.3f};
    // Key and fill highlight inputs rendered by the background filter as glass lighting.
    double lightingAmount = 0;
    double lightingHeight = 0;
    double lightingSpread = 0;
    double lightingOffset = 0;
    double lightingColorBias = -0.3;
    // Key and fill highlight light spread in radians, and the color transfer from the glass to its light.
    double highlightSpread = 0;
    double highlightLuminance = 0.912;
    double highlightChroma = 1.1765;
    double highlightBias = 0.147;
    // Foreground chromatic aberration and refraction.
    double aberrationAmount = 0;
    double aberrationOffset = 0;
    double aberrationAngle = 0;
    double aberrationHeight = 0;
    double foregroundRefractionHeight = 0;
    double foregroundRefractionOffset = 0;
    double foregroundEdgeStart = 0;
    double foregroundEdgeOpacityEnd = 0;
    // Content lensing displacement and map height for content beneath the glass.
    double contentLensingAmount = 0;
    double contentLensingHeight = 0;
    // The recipe's backdrop scale. Not animatable: an interpolated glass takes the destination's,
    // and the estimate reads the interpolated inputs.
    GlassBackdropScale backdropScale;
    // The least margin of the backdrop capture, in points. Not animatable: an interpolated glass takes the
    // larger.
    double minimumBackdropMargin = 0;

    // Identity glass that leaves its backdrop unchanged, used as the starting endpoint when a lens lifts.
    static ResolvedGlass identity();

    // Linearly interpolates resolved glass parameters.
    static ResolvedGlass interpolated(const ResolvedGlass &from, const ResolvedGlass &to, double progress);

    bool operator==(const ResolvedGlass &) const = default;
};

// Resolves a GlassConfiguration into concrete glass layer parameters.
class GlassMaterialProvider {
    public:
    class ResolvedStyleProvider {
        public:
        static lightmorph::ColorMatrix
        resolveAdaptiveColor(lightmorph::Color color, UserInterfaceStyle colorScheme);
    };

    static ResolvedGlass resolve(const GlassConfiguration &configuration);
};
} // namespace morphglass::detail::glass
