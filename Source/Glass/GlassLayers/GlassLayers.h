//
//  Created by ktiays on 2026/9/24.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Source/Glass/GlassMaterialProvider/GlassMaterialProvider.h"
#include "Scene/ColorMatrixFilter.h"
#include "Scene/SDFEffect.h"
#include <vector>

namespace lightmorph {
class GlassBackgroundFilter;
class GlassForegroundFilter;
class SDFLayer;
class VibrantColorMatrixFilter;
} // namespace lightmorph

namespace morphglass::detail::glass {
// Applying resolved inputs to the Lightmorph filters that render them. Every glass in Morphglass goes
// through these, whether it uses GlassLayers or composes its own stages, as the lens does.
void applyBackground(lightmorph::GlassBackgroundFilter &filter, const ResolvedGlass &glass);

void applyForeground(lightmorph::GlassForegroundFilter &filter, const ResolvedGlass &glass);

// Configures the glass background filter's drop shadow (opacity, radius, offset, and color).
void applyDropShadow(lightmorph::GlassBackgroundFilter &filter, const ResolvedGlass &glass);

// The key and fill lights of the highlight effect for `glass`.
void applyHighlight(lightmorph::SDFKeyFillHighlightEffect &effect, const ResolvedGlass &glass);

double backdropScale(const ResolvedGlass &glass, double pixelLength);

// Points by which the glass backdrop capture extends beyond the glass bounds.
double sdfBackdropMargin(const ResolvedGlass &glass);

// The key and fill highlight effect with its fixed curvature and diffuse terms.
lightmorph::SDFKeyFillHighlightEffect makeHighlight();

// The color matrix of the vibrant highlight layer, from the glass beneath to its light.
lightmorph::ColorMatrix highlightVibrancy(const ResolvedGlass &glass);

// Layers through which a resolved glass renders: the backdrop with the background glass filter
// (including lighting and drop shadow), the foreground that spreads the colors at the rim of a recipe with
// aberration, and the vibrant key-and-fill highlight. The owner supplies the contour fields and places the
// stages.
class GlassLayers {
    public:
    // `contour` shapes every stage and reads as the glass's shape (its effect becomes the output
    // effect); the highlight reads the shared element container through `highlightContour`, whose effect
    // becomes the key and fill highlight and which it masks the vibrancy with.
    GlassLayers(
        std::shared_ptr<lightmorph::SDFLayer> contour, std::shared_ptr<lightmorph::SDFLayer> highlightContour
    );

    ~GlassLayers();

    // Back to front: background, foreground, highlight.
    const std::vector<std::shared_ptr<lightmorph::Layer>> &stages() const {
        return stages_;
    }

    const std::shared_ptr<lightmorph::Layer> &highlightStage() const {
        return stages_.back();
    }

    void apply(const ResolvedGlass &glass);

    // The display scale the backdrop's capture scale is estimated for; zero is taken as one.
    void setDisplayScale(double displayScale);

    // The backdrop stage (the first): its bounds are the glass's, outset by its margin.
    const std::shared_ptr<lightmorph::Layer> &backdropStage() const {
        return stages_[0];
    }

    const ResolvedGlass &resolvedGlass() const {
        return glass_;
    }

    private:
    std::shared_ptr<lightmorph::GlassBackgroundFilter> background_;
    std::shared_ptr<lightmorph::GlassForegroundFilter> foreground_;
    std::shared_ptr<lightmorph::SDFLayer> highlightContour_;
    lightmorph::SDFKeyFillHighlightEffect highlight_;
    std::shared_ptr<lightmorph::VibrantColorMatrixFilter> vibrancy_;
    std::vector<std::shared_ptr<lightmorph::Layer>> stages_;
    ResolvedGlass glass_;
    double displayScale_ = 1;
    bool applied_ = false;

    void applyBackdrop();
};
} // namespace morphglass::detail::glass
