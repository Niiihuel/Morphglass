//
//  Created by ktiays on 2026/9/24.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Source/Glass/GlassMaterialProvider/GlassMaterialProvider.h"
#include "Source/Application/Internal/GlobalState.h"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <numbers>

namespace morphglass::detail::glass {
namespace {
constexpr double pi = std::numbers::pi;

double lerp(double a, double b, double t) {
    return a + (b - a) * t;
}

double shorterSide(lightmorph::Size size) {
    return std::max(0.0, std::min(size.width, size.height));
}

// The key and fill highlight spread: 80 degrees up to 96 points, 90 degrees from 192 points,
// shared across regular glass and both lens configurations.
double highlightSpread(double m) {
    return lerp(80 * pi / 180, pi / 2, std::clamp((m - 96) / 96, 0.0, 1.0));
}

// The middle of the tint amount, at which the recipes have their standard values.
constexpr double standardTintAmount = 0.5;

// A parameter that follows the tint amount in two straight lines: `clear` at 0, `standard` at 0.5, `tinted`
// at 1.
double tinting(double clear, double standard, double tinted, double tintAmount) {
    const double end = tintAmount < standardTintAmount ? clear : tinted;
    return standard + (end - standard) * std::abs(2 * tintAmount - 1);
}

// Regular glass recipe interpolated between small (<= 64 pt) and large (>= 160 pt) sizes.
ResolvedGlass resolveRegular(lightmorph::Size size, bool dark, double tintAmount) {
    const double m = shorterSide(size);
    const double t = std::clamp((m - 64) / 96, 0.0, 1.0);
    ResolvedGlass result;
    result.backdropScale = {GlassBackdropScale::Kind::Perceptual, 0};
    result.innerRefractionAmount = -std::min(m / 2, 60.0);
    result.innerRefractionHeight = std::min(m / 4, 20.0);
    result.outerRefractionAmount = std::max(16.0, m / 4);
    result.outerRefractionHeight = std::max(16.0, m / 5);
    result.outerRefractionDistance = -1;
    result.outerRefractionOpacity = 0.6;
    result.blurRadius = 5;
    result.blurDistance = -m / 2;
    result.blurDistance1 = -1;
    result.blurOpacity0 = 0.8 * t;
    result.blurOpacity1 = 0.4 * t;
    result.blurOpacity2 = 0.5;
    result.blurOpacity3 = 1;
    result.blurFillRadius = 8;
    const double blurFillBlendOpacity = tinting(0.675, 0.9, 0.9, tintAmount);
    result.blurFillDarkenOpacity = dark ? blurFillBlendOpacity : 0;
    result.blurFillLightenOpacity = dark ? 0 : blurFillBlendOpacity;
    result.blurFillNormalOpacity = tintAmount;
    result.faceWhite = dark ? 1.125 : 1.03;
    result.faceBlack = dark ? 0.125 : 0.4;
    result.faceSaturation = dark ? 1.375 : 1.2;
    // Light: 20% white, from none when clear to 50% when tinted. Dark: transparent black, to 50% of a dark
    // gray when tinted.
    result.faceFillOpacity = dark ? tinting(0, 0, 0.5, tintAmount) : tinting(0, 0.2, 0.5, tintAmount);
    result.faceFillWhite = dark ? tinting(0.125, 0, 0.125, tintAmount) : 1;
    result.faceOpacity = 1;
    // Light: 0.94 at every size. Dark: 0.6 for the small preset, falling to 0.35 (0.45 when clear), which
    // it reaches at 104 points (0.55 at 72, 0.45 at 88, 0.375 at 100).
    result.faceMaxLuminance =
        dark ? lerp(0.6, tinting(0.45, 0.35, 0.35, tintAmount), std::clamp((m - 64) / 40, 0.0, 1.0)) : 0.94;
    result.bleed = 0.35 * m;
    result.bleedBlurRadius = t > 0 ? std::min(0.35 * m, 160.0) : 0;
    result.bleedOpacity = (dark ? 0.8 : 0.5) * t;
    result.gradientOvalization = result.bleedOpacity > 0 ? 0.5 : 0;
    result.bleedDistance = 1;
    result.bleedWhite = dark ? 0.5 : 1;
    result.bleedBlack = dark ? 0.125 : 0.9;
    result.bleedSaturation = dark ? 1 : 1.2;
    result.bleedDarkenBlend = !dark;
    result.ringShadowWidth = 4;
    result.ringShadowBlurRadius = 5;
    result.ringShadowOffset = 8;
    result.ringShadowOpacity = 0.06;
    result.ringShadowMask = 1;
    result.shadowOpacity = lerp(0.04, dark ? 0.6 : 0.4, t);
    result.shadowRadius = lerp(4, 24, t);
    result.shadowOffset = 8;
    result.lightingAmount = 0.4;
    result.lightingHeight = 8.0 / 15.0;
    result.lightingSpread = dark ? 5.0 * pi / 12.0 : 106.0 * pi / 180.0;
    result.highlightSpread = highlightSpread(m);
    return result;
}

// The glass behind the keys of a keyboard: an even face that lets a fifth of the colors through, or a third
// in the dark. Measured on iOS 27's over white, gray, black and four colors.
ResolvedGlass resolveKeyboard(lightmorph::Size size, bool dark) {
    auto glass = resolveRegular(size, dark, standardTintAmount);
    glass.blurOpacity0 = glass.blurOpacity1 = 0.35;
    glass.blurFillRadius = 0;
    glass.blurFillDarkenOpacity = glass.blurFillLightenOpacity = glass.blurFillNormalOpacity = 0;
    glass.bleed = glass.bleedBlurRadius = glass.bleedOpacity = glass.gradientOvalization = 0;
    glass.shadowOpacity = glass.ringShadowOpacity = 0;
    glass.faceFillOpacity = 0;
    glass.faceMaxLuminance = 1;
    if (dark) {
        glass.faceWhite = 0.218;
        glass.faceBlack = 0.125;
        glass.faceSaturation = 0.32;
    } else {
        // Its gray is a bit blue, which only a tint can be.
        glass.faceWhite = 1;
        glass.faceBlack = 0;
        glass.faceSaturation = 1;
        glass.tintShade = {0.962f, 0.968f, 0.994f, 1};
        glass.tintLight = {0.848f, 0.854f, 0.88f, 1};
        glass.tintOpacity = 0.79;
    }
    return glass;
}

// Clear glass recipe: lighter blur and stronger refraction with no bleed or drop shadow, and a blur fill only
// above the middle of the tint amount.
ResolvedGlass resolveClear(lightmorph::Size size, double tintAmount) {
    const double m = shorterSide(size);
    ResolvedGlass result;
    result.backdropScale = {GlassBackdropScale::Kind::Fixed, 0.5};
    result.shadowColor = {0, 0, 0, 0.1f};
    result.ringShadowMask = 0;
    result.innerRefractionAmount = -std::min(0.65 * m, 60.0);
    result.innerRefractionHeight = std::min(0.36 * m, 20.0);
    result.outerRefractionAmount = 0.2 * m;
    result.outerRefractionHeight = 0.125 * m;
    result.outerRefractionDistance = -1;
    result.blurRadius = tinting(0, 0.75, 0.75, tintAmount);
    result.blurDistance = -m / 2;
    result.blurDistance1 = -1;
    result.blurOpacity0 = 1;
    result.blurOpacity1 = 0.5;
    result.blurOpacity2 = 0.5;
    result.blurOpacity3 = 1;
    if (tintAmount > standardTintAmount) {
        result.blurFillRadius = 8;
        result.blurFillNormalOpacity = tinting(0, 0, 1, tintAmount);
        result.minimumBackdropMargin = 16;
    }
    result.faceWhite = 1.08;
    result.faceBlack = 0.125;
    result.faceSaturation = 1.06;
    result.faceOpacity = 1;
    result.bleedDistance = 1;
    result.bleedBlack = 0.75;
    result.bleedSaturation = 1.2;
    result.shadowOffset = 8;
    result.lightingAmount = 0.4;
    result.lightingHeight = 8.0 / 15.0;
    result.lightingSpread = 5.0 * pi / 12.0;
    result.highlightSpread = highlightSpread(m);
    result.highlightLuminance = 1.268;
    result.highlightChroma = 1.33;
    result.highlightBias = 0.2;
    return result;
}

// The Dock's: clear glass with a gray that stays over anything. Measured on macOS 27's over white, gray,
// black and five colors, at the middle of the tint amount. Toward clear it loses its gray, and toward tinted it
// fills as any.
ResolvedGlass resolveDock(lightmorph::Size size, bool dark, double tintAmount) {
    auto glass = resolveClear(size, tintAmount);
    const auto gray = [&](double clear, double standard) {
        return tinting(clear, standard, standard, tintAmount);
    };
    // In the dark the brightest gets less of it.
    glass.faceWhite = gray(glass.faceWhite, dark ? 0.93 : 229.0 / 255);
    glass.faceBlack = gray(glass.faceBlack, (dark ? 12.0 : 38.0) / 255);
    glass.faceSaturation = gray(glass.faceSaturation, dark ? 1.27 : 1.22);
    glass.faceMaxLuminance = dark ? gray(1, 0.7225) : 1;
    if (tintAmount > standardTintAmount) {
        glass.faceFillOpacity = tinting(0, 0, 0.5, tintAmount);
        glass.faceFillWhite = dark ? 0.125 : 1;
    }
    glass.highlightLuminance = dark ? 0.695 : 1;
    glass.highlightBias = dark ? 0.252 : 0.2;
    return glass;
}

// Glass that hides what is behind it keeps its light and its shadow, and takes from all that is there only a
// hue, or also its brightness when it is clear. Measured on iOS 27's over plain colors and over stripes, and
// on macOS 27's over bands of color, which tell the blur.
ResolvedGlass hiding(ResolvedGlass glass, double m, bool regular, bool dark) {
    glass.innerRefractionAmount = glass.innerRefractionHeight = 0;
    glass.outerRefractionAmount = glass.outerRefractionHeight = glass.outerRefractionOpacity = 0;
    glass.blurRadius = regular ? 15 : std::max(33.0, 4.1 * std::sqrt(m));
    glass.blurOpacity0 = glass.blurOpacity1 = glass.blurOpacity2 = glass.blurOpacity3 = 1;
    glass.blurFillRadius = 0;
    glass.blurFillDarkenOpacity = glass.blurFillLightenOpacity = glass.blurFillNormalOpacity = 0;
    glass.bleed = glass.bleedBlurRadius = glass.bleedOpacity = glass.gradientOvalization = 0;
    glass.faceFillOpacity = 0;
    glass.faceMaxLuminance = 1;
    if (regular) {
        glass.faceWhite = dark ? 20.0 / 255 : 1;
        glass.faceBlack = dark ? 20.0 / 255 : 250.0 / 255;
        glass.faceSaturation = dark ? 0.27 : 0.17;
        glass.shadowOpacity *= dark ? 0.4 : 1;
        glass.ringShadowOpacity = 0;
    } else {
        // It is darkest over white, where what is on it needs it most.
        glass.faceWhite = dark ? 0 : 64.0 / 255;
        glass.faceBlack = dark ? 24.0 / 255 : 88.0 / 255;
        glass.faceSaturation = dark ? 0.52 : 0.67;
    }
    return glass;
}

// Glass with more contrast bends and blurs as any, and only its face covers more, toward the color of the
// appearance or, when it is clear, toward black. Measured on iOS 27's over nine grays and five colors.
ResolvedGlass contrasting(ResolvedGlass glass, bool regular, bool dark) {
    if (regular && !dark) {
        glass.faceFillOpacity = 0.5425;
        glass.faceSaturation = 0.965;
    } else {
        glass.faceFillOpacity = 0;
        glass.faceWhite = regular ? 0.23 : 99.0 / 255;
        glass.faceBlack = regular ? 0.106 : 17.0 / 255;
        glass.faceSaturation = regular ? 0.49 : 0.52;
    }
    glass.bleedOpacity *= dark ? 0.85 : 0.7;
    return glass;
}

// A color with its HSL lightness and saturation set, which may lie outside of the displayed range.
lightmorph::Color toned(const lightmorph::Color &color, double lightness, double chroma) {
    const auto [minimum, maximum] = std::minmax({color.red, color.green, color.blue});
    const auto channel = [&](float value) {
        return static_cast<float>(lightness + chroma * ((value - minimum) / (maximum - minimum) - 0.5));
    };
    return {channel(color.red), channel(color.green), channel(color.blue), 1};
}

// The two ends a tint takes along the luminance of its glass. Measured on iOS 27 with 32 tints over five
// grays, within 3 of 255. Regular glass in dark mode has the tint at its darkest and lightens from there; any
// other has it at its lightest and deepens.
void applyTint(ResolvedGlass &glass, const lightmorph::Color &tint, bool lightens) {
    glass.tintOpacity = tint.alpha;
    const auto [minimum, maximum] = std::minmax({tint.red, tint.green, tint.blue});
    if (minimum == maximum) {
        const auto matrix = std::bit_cast<std::array<float, 20>>(
            GlassMaterialProvider::ResolvedStyleProvider::resolveAdaptiveColor(
                tint, UserInterfaceStyle::Light
            )
        );
        const float shade = matrix[4];
        const float light = matrix[0] + matrix[4];
        glass.tintShade = {shade, shade, shade, 1};
        glass.tintLight = {light, light, light, 1};
        return;
    }
    const double lightness = (minimum + maximum) / 2;
    const double chroma = maximum - minimum;
    const double saturation = chroma / (1 - std::abs(2 * lightness - 1));
    const auto extended = [](double from, double to, double at) {
        return static_cast<float>(lerp(from, to, at));
    };
    if (lightens) {
        constexpr double darkest = 0.15;
        const double lighter = std::min(1.0, 1.14 * lightness);
        glass.tintLight = toned(tint, lighter, 0.927 * saturation * (1 - std::abs(2 * lighter - 1)));
        for (const auto channel :
             {&lightmorph::Color::red, &lightmorph::Color::green, &lightmorph::Color::blue}) {
            glass.tintShade.*channel = extended(glass.tintLight.*channel, tint.*channel, 1 / (1 - darkest));
        }
        return;
    }
    constexpr double depth = 0.53;
    const double lift = lightness > 0.5 ? std::pow(lightness / (1 - lightness), 1.175) : 1;
    glass.tintLight = {tint.red, tint.green, tint.blue, 1};
    glass.tintShade = toned(tint, depth * lightness, 1.265 * depth * chroma * lift);
    for (const auto channel :
         {&lightmorph::Color::red, &lightmorph::Color::green, &lightmorph::Color::blue}) {
        glass.tintShade.*channel = std::max(glass.tintShade.*channel, -0.176f * tint.*channel);
    }
}

// Lifted lens glass recipe for slider (`!control`) and control (`control`) lenses.
ResolvedGlass resolveLens(
    lightmorph::Size size,
    bool control,
    bool dark,
    std::optional<lightmorph::Color> controlTint,
    double displayScale
) {
    const double m = shorterSide(size);
    ResolvedGlass result;
    result.backdropScale = {GlassBackdropScale::Kind::Fixed, 1};
    // Clamped by the refraction converter: the amount to at least -60, the height to at most 20.
    result.innerRefractionAmount = std::max((control ? -0.15 : -0.3) * m, -60.0);
    result.innerRefractionHeight = std::min((control ? 0.1 : 0.18) * m, 20.0);
    result.outerRefractionDistance = -1;
    result.blurDistance = -10;
    result.faceBlack = control ? 0 : 0.1;
    result.faceOpacity = 1;
    result.bleedDistance = 1;
    result.bleedDarkenBlend = !dark;
    result.ringShadowWidth = 4;
    result.ringShadowBlurRadius = 3;
    result.ringShadowOffset = 8;
    result.ringShadowOpacity = control ? 0.1 : (dark ? 0.4 : 0.15);
    result.ringShadowMask = 0;
    result.shadowOpacity = control ? 0.001 : 0.0018;
    result.shadowRadius = 8;
    result.shadowOffset = 7;
    result.shadowColor = {0, 0, 0, 1};
    if (!control && controlTint) {
        // Control tint shadow preserves hue, scales HSL saturation to one quarter, and sets lightness
        // to 0.45.
        const auto color = *controlTint;
        const float minimum = std::min({color.red, color.green, color.blue});
        const float maximum = std::max({color.red, color.green, color.blue});
        const float lightness = (minimum + maximum) / 2;
        const float denominator = 1 - std::abs(2 * lightness - 1);
        const float factor = denominator > 0 ? 0.225f / denominator : 0;
        result.shadowColor = {
            0.45f + (color.red - lightness) * factor,
            0.45f + (color.green - lightness) * factor,
            0.45f + (color.blue - lightness) * factor,
            1
        };
    }
    result.lightingAmount = 0.5;
    result.lightingHeight = 1;
    result.lightingSpread = 2 * pi / 3;
    // Offset key-fill lighting by two display pixels.
    result.lightingOffset = -2 / (displayScale > 0 ? displayScale : 1);
    result.highlightSpread = highlightSpread(m);
    result.aberrationAmount = control ? m / 19 : 0;
    result.aberrationOffset = m / 1.8;
    result.aberrationAngle = -pi / 12;
    // Foreground edge band (opacity 1 to 0 from the start to the edge) fades dispersion in over the outer 14
    // points of a lifted tab bar's lens of 70, and in proportion in others: the same 14 would reach the
    // middle of a segmented control's and color a symbol at rest there. The slider lens has no aberration or
    // foreground refraction, so this band has no visible effect there.
    result.foregroundEdgeStart = -0.2 * m;
    result.contentLensingAmount = control ? -0.2 * m : 0;
    result.contentLensingHeight = control ? 0.16 * m : 0;
    return result;
}

// The lens over enlarged text: it bends only what is next to the rim, but turns it over.
ResolvedGlass resolveLoupe(lightmorph::Size size, bool dark, double displayScale) {
    auto result = resolveLens(size, true, dark, std::nullopt, displayScale);
    const double m = shorterSide(size);
    result.innerRefractionAmount = -0.32 * m;
    result.innerRefractionHeight = 0.12 * m;
    result.aberrationAmount = 0.6;
    // Over black it is seen as a gray.
    result.faceFillOpacity = dark ? 0.06 : 0;
    result.ringShadowOpacity = 0.07;
    result.ringShadowWidth = 8;
    result.ringShadowBlurRadius = 8;
    result.ringShadowOffset = 0;
    result.ringShadowMask = 1;
    result.shadowOpacity = 0.06;
    result.shadowRadius = 8;
    result.shadowOffset = 8;
    return result;
}
} // namespace

ResolvedGlass ResolvedGlass::identity() {
    // The rest end of the lens recipe: no refraction, face or shadows, and the foreground's and
    // lighting's resting bands.
    ResolvedGlass result;
    result.faceWhite = 1;
    result.faceSaturation = 1;
    result.ringShadowBlurRadius = 1;
    result.ringShadowMask = 1;
    result.shadowOffset = 8;
    result.lightingAmount = 0.4;
    result.lightingSpread = 5 * pi / 12;
    result.highlightSpread = 80 * pi / 180;
    result.aberrationAngle = pi / 2;
    result.aberrationHeight = 6.6;
    result.foregroundRefractionHeight = 16;
    result.foregroundRefractionOffset = -3.3;
    result.foregroundEdgeOpacityEnd = 1;
    return result;
}

ResolvedGlass
ResolvedGlass::interpolated(const ResolvedGlass &from, const ResolvedGlass &to, double progress) {
    ResolvedGlass result;
    for (auto member :
         {&ResolvedGlass::gradientOvalization,
          &ResolvedGlass::innerRefractionAmount,
          &ResolvedGlass::innerRefractionHeight,
          &ResolvedGlass::outerRefractionAmount,
          &ResolvedGlass::outerRefractionHeight,
          &ResolvedGlass::outerRefractionDistance,
          &ResolvedGlass::outerRefractionOpacity,
          &ResolvedGlass::blurRadius,
          &ResolvedGlass::blurDistance,
          &ResolvedGlass::blurDistance1,
          &ResolvedGlass::blurOpacity0,
          &ResolvedGlass::blurOpacity1,
          &ResolvedGlass::blurOpacity2,
          &ResolvedGlass::blurOpacity3,
          &ResolvedGlass::blurFillRadius,
          &ResolvedGlass::blurFillDarkenOpacity,
          &ResolvedGlass::blurFillLightenOpacity,
          &ResolvedGlass::blurFillNormalOpacity,
          &ResolvedGlass::faceWhite,
          &ResolvedGlass::faceBlack,
          &ResolvedGlass::faceSaturation,
          &ResolvedGlass::faceFillOpacity,
          &ResolvedGlass::faceOpacity,
          &ResolvedGlass::faceMaxLuminance,
          &ResolvedGlass::tintOpacity,
          &ResolvedGlass::bleed,
          &ResolvedGlass::bleedBlurRadius,
          &ResolvedGlass::bleedOpacity,
          &ResolvedGlass::bleedDistance,
          &ResolvedGlass::bleedWhite,
          &ResolvedGlass::bleedBlack,
          &ResolvedGlass::bleedSaturation,
          &ResolvedGlass::ringShadowWidth,
          &ResolvedGlass::ringShadowBlurRadius,
          &ResolvedGlass::ringShadowOffset,
          &ResolvedGlass::ringShadowOpacity,
          &ResolvedGlass::ringShadowMask,
          &ResolvedGlass::shadowOpacity,
          &ResolvedGlass::shadowRadius,
          &ResolvedGlass::shadowOffset,
          &ResolvedGlass::lightingAmount,
          &ResolvedGlass::lightingHeight,
          &ResolvedGlass::lightingSpread,
          &ResolvedGlass::lightingOffset,
          &ResolvedGlass::lightingColorBias,
          &ResolvedGlass::highlightSpread,
          &ResolvedGlass::highlightLuminance,
          &ResolvedGlass::highlightChroma,
          &ResolvedGlass::highlightBias,
          &ResolvedGlass::aberrationAmount,
          &ResolvedGlass::aberrationOffset,
          &ResolvedGlass::aberrationAngle,
          &ResolvedGlass::aberrationHeight,
          &ResolvedGlass::foregroundRefractionHeight,
          &ResolvedGlass::foregroundRefractionOffset,
          &ResolvedGlass::foregroundEdgeStart,
          &ResolvedGlass::foregroundEdgeOpacityEnd,
          &ResolvedGlass::contentLensingAmount,
          &ResolvedGlass::contentLensingHeight}) {
        result.*member = lerp(from.*member, to.*member, progress);
    }
    result.shadowColor = {
        static_cast<float>(lerp(from.shadowColor.red, to.shadowColor.red, progress)),
        static_cast<float>(lerp(from.shadowColor.green, to.shadowColor.green, progress)),
        static_cast<float>(lerp(from.shadowColor.blue, to.shadowColor.blue, progress)),
        static_cast<float>(lerp(from.shadowColor.alpha, to.shadowColor.alpha, progress))
    };
    // A glass without a tint takes the colors of the other end.
    const auto &shaded = from.tintOpacity > 0 ? from : to;
    const auto &tinted = to.tintOpacity > 0 ? to : from;
    for (const auto end : {&ResolvedGlass::tintShade, &ResolvedGlass::tintLight}) {
        for (const auto channel :
             {&lightmorph::Color::red, &lightmorph::Color::green, &lightmorph::Color::blue}) {
            result.*end.*channel =
                static_cast<float>(lerp(shaded.*end.*channel, tinted.*end.*channel, progress));
        }
    }
    // The fill's level interpolates premultiplied, so a transparent end adds no gray of its own.
    result.faceFillWhite =
        result.faceFillOpacity > 0
            ? lerp(
                  from.faceFillWhite * from.faceFillOpacity, to.faceFillWhite * to.faceFillOpacity, progress
              ) / result.faceFillOpacity
            : to.faceFillWhite;
    result.minimumBackdropMargin = std::max(from.minimumBackdropMargin, to.minimumBackdropMargin);
    result.bleedDarkenBlend = to.bleedDarkenBlend;
    result.tintCoversRim = tinted.tintCoversRim;
    result.backdropScale = to.backdropScale;
    return result;
}

namespace {
// Key and fill highlight height, effect offset, and color bias derived from the pixel length (1 / scale).
// At 1x scale the height cancels the offset, selecting stroke-mode lighting.
ResolvedGlass withPixelLengthLighting(ResolvedGlass glass, double displayScale) {
    const double pixelLength = 1 / (displayScale > 0 ? displayScale : 1);
    glass.lightingHeight = pixelLength < 0.5 ? 1.5 * pixelLength : pixelLength;
    glass.lightingOffset = pixelLength < 0.5 ? -1.5 * pixelLength : -pixelLength;
    glass.lightingColorBias = pixelLength < 0.5 ? -0.3 : -0.25;
    return glass;
}
} // namespace

ResolvedGlass GlassMaterialProvider::resolve(const GlassConfiguration &configuration) {
    const bool dark = configuration.userInterfaceStyle == UserInterfaceStyle::Dark;
    const double tintAmount =
        configuration.tintAmount ? *configuration.tintAmount : GlobalState::shared().glassTintAmount();
    switch (configuration.variant) {
        case GlassVariant::Keyboard:
            if (!configuration.reducesTransparency && !configuration.increasesContrast) {
                return withPixelLengthLighting(
                    resolveKeyboard(configuration.size, dark), configuration.displayScale
                );
            }
            [[fallthrough]];
        case GlassVariant::Dock:
            if (!configuration.reducesTransparency && !configuration.increasesContrast) {
                auto result = withPixelLengthLighting(
                    resolveDock(configuration.size, dark, tintAmount), configuration.displayScale
                );
                // Its outline is darker in the dark.
                result.lightingColorBias -= dark ? 0.055 : 0;
                return result;
            }
            [[fallthrough]];
        case GlassVariant::Regular:
        case GlassVariant::Clear: {
            const bool regular = configuration.variant != GlassVariant::Clear;
            auto result = regular ? resolveRegular(configuration.size, dark, tintAmount)
                                  : resolveClear(configuration.size, tintAmount);
            if (configuration.reducesTransparency) {
                result = hiding(result, shorterSide(configuration.size), regular, dark);
            } else if (configuration.increasesContrast) {
                result = contrasting(result, regular, dark);
            }
            if (configuration.controlTint) {
                applyTint(result, *configuration.controlTint, regular && dark);
                result.tintCoversRim = !dark;
            }
            return withPixelLengthLighting(result, configuration.displayScale);
        }
        case GlassVariant::Slider:
            return resolveLens(
                configuration.size, false, dark, configuration.controlTint, configuration.displayScale
            );
        case GlassVariant::Control:
            return resolveLens(configuration.size, true, dark, std::nullopt, configuration.displayScale);
        case GlassVariant::Loupe:
            return resolveLoupe(configuration.size, dark, configuration.displayScale);
    }
    return resolveRegular(configuration.size, dark, tintAmount);
}

lightmorph::ColorMatrix GlassMaterialProvider::ResolvedStyleProvider::resolveAdaptiveColor(
    lightmorph::Color color, UserInterfaceStyle colorScheme
) {
    constexpr float minDenominator = 1.0f / 256.0f;
    constexpr float maxBlackClamp = 255.0f / 256.0f;
    const std::array<float, 3> channels{color.red, color.green, color.blue};
    const float maximum = std::max({color.red, color.green, color.blue});
    const float minimum = std::min({color.red, color.green, color.blue});
    std::array<float, 20> matrix{};
    if (maximum == minimum) {
        // Achromatic tint: combine source-over with screen/multiply contrast expansion.
        const float white = std::max(maximum + (1.0f - maximum) * 0.8f, minDenominator);
        const float black = std::min(maximum * 0.2f, maxBlackClamp);
        const float inverseWhite = 1.0f / white;
        const float inverseBlack = 1.0f / (1.0f - black);
        const float gain = 0.25f * inverseWhite * inverseBlack;
        const float bias = (0.75f * maximum * inverseWhite + 1.0f - inverseWhite) * inverseBlack;
        for (size_t row = 0; row < 3; ++row) {
            matrix[row * 5 + row] = gain;
            matrix[row * 5 + 4] = bias;
        }
    } else {
        const bool dark = colorScheme == UserInterfaceStyle::Dark;
        const float saturation = maximum > 0.0f ? (maximum - minimum) / maximum : 0.0f;
        const float achromaticWeight = 1.0f - saturation;
        std::array<float, 3> direction{};
        float normSquared = 0.0f;
        float sum = 0.0f;
        for (size_t column = 0; column < 3; ++column) {
            direction[column] = dark ? channels[column] : 1.0f - channels[column];
            normSquared += direction[column] * direction[column];
            sum += direction[column];
        }
        for (size_t row = 0; row < 3; ++row) {
            const float baseBias = channels[row] - (dark ? 0.0f : 0.5f);
            if (normSquared <= 1e-6f) {
                matrix[row * 5 + row] = -saturation + achromaticWeight * 0.5f;
                matrix[row * 5 + 4] = saturation + achromaticWeight * baseBias;
                continue;
            }
            const float projectionScale =
                dark ? 0.5f / normSquared : 0.3f * (0.5f + 0.5f * channels[row]) / normSquared;
            for (size_t column = 0; column < 3; ++column) {
                matrix[row * 5 + column] = saturation * projectionScale * direction[column];
            }
            matrix[row * 5 + row] += achromaticWeight * 0.5f;
            const float chromaticBias = dark ? channels[row] : channels[row] - sum * projectionScale;
            matrix[row * 5 + 4] = saturation * chromaticBias + achromaticWeight * baseBias;
        }
    }
    matrix[18] = color.alpha;
    return std::bit_cast<lightmorph::ColorMatrix>(matrix);
}
} // namespace morphglass::detail::glass
