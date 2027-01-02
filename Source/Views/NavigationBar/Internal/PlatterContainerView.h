//
//  Created by ktiays on 2026/9/27.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once
#include "Source/Application/Internal/GlobalState.h"
#include "Source/Glass/GlassGroupView/GlassGroupView.h"
#include "Morphglass/Views/View/View.h"
#include <vector>

namespace morphglass::detail::navigationBar {
// The bar's platter container: every platter is one element of a single glass group whose contour is their
// SDF union (setSmoothness). A platter that grows out of or merges into a neighbor therefore shares its
// glass rather than drawing a separate glass surface. The platter views above the glass carry each element's
// geometry, flex, and glow while the container draws the shared glass.
class PlatterContainerView final : public View {
    public:
    PlatterContainerView();

    ~PlatterContainerView() override;

    // A platter that appears or disappears on its own: its whole group, glass included, springs its
    // opacity. An SDF element has no opacity of its own (Lightmorph counts an element only at opacity zero or
    // not at all), so such a platter is drawn as a glass of its own at its opacity instead of as an element
    // of the union, and the material resolves for its laid-out size. So is a platter with a tint, whose glass
    // has the tint in proportion to `tintAmount`.
    struct SeparatePlatter {
        glass::GlassShape shape;
        double opacity = 1;
        lightmorph::Size materialSize;
        Color tint;
        double tintAmount = 0;
    };

    // The elements, in the container's coordinates, and the size the glass material resolves for;
    // then the platters with a glass of their own.
    void setPlatterShapes(
        std::vector<glass::GlassShape> shapes,
        lightmorph::Size materialSize,
        std::vector<SeparatePlatter> separate = {}
    );

    const std::vector<glass::GlassShape> &platterShapes() const;

    // From how far the platters begin to join. No more than what is between them at rest, where they would
    // be joined already.
    void setSmoothness(double smoothness) {
        glass_->setSmoothness(smoothness);
    }

    // The separate platters' glasses, in the order given to setPlatterShapes.
    const std::vector<std::shared_ptr<glass::GlassGroupView>> &separateGlasses() const {
        return separateGlasses_;
    }

    const glass::ResolvedGlass &resolvedGlass() const;

    // The container takes no touches; the items in its glass interaction views do.
    std::shared_ptr<View> hitTest(lightmorph::Point point) override;

    protected:
    void traitCollectionDidChange(const TraitCollection &previous) override;

    private:
    void resolveGlass();

    // Resolves the union's glass and the separate platters' again for a new appearance or tint amount.
    void refreshGlassMaterials();

    std::shared_ptr<glass::GlassGroupView> makeGlass() const;

    glass::ResolvedGlass
    resolvedGlassFor(lightmorph::Size size, const std::optional<lightmorph::Color> &tint = {}) const;

    glass::ResolvedGlass resolvedGlassFor(const SeparatePlatter &platter) const;

    std::shared_ptr<glass::GlassGroupView> glass_;
    lightmorph::Size materialSize_;
    std::vector<std::shared_ptr<glass::GlassGroupView>> separateGlasses_;
    std::vector<SeparatePlatter> separatePlatters_;
    Subscription glassTintSubscription_;
};
} // namespace morphglass::detail::navigationBar
