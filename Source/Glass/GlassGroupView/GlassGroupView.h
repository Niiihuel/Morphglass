//
//  Created by ktiays on 2026/9/24.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Source/Glass/GlassMaterialProvider/GlassMaterialProvider.h"
#include "Morphglass/Views/View/View.h"
#include "Scene/SDFLayer.h"
#include <optional>
#include <string>
#include <vector>

namespace morphglass::detail::glass {
// One element of a glass contour, in the view's coordinates.
struct GlassShape {
    lightmorph::Rect rect;
    double cornerRadius = 0;
    lightmorph::CornerCurve cornerCurve = lightmorph::CornerCurve::Continuous;
    // Per-corner radii in place of `cornerRadius`.
    std::optional<lightmorph::CornerRadii> cornerRadii;
    // Turns the rectangle about its middle. Identity leaves it along the axes.
    lightmorph::Transform3D transform;

    // Around the rectangle once it is turned.
    lightmorph::Rect extent() const;

    bool operator==(const GlassShape &) const = default;
};

// Glass group view backed by an SDF layer whose contour is the union of its tracked shapes.
// LiquidMorphAnimation can add elements to the group and apply union smoothness through gaussianRadius.
class GlassGroupView final : public View {
    public:
    explicit GlassGroupView(const std::optional<std::string> &backdropGroupName = std::nullopt);

    ~GlassGroupView() override;

    // Shapes outside the view's bounds still render; the material extent follows the shapes.
    void setShapes(std::vector<GlassShape> shapes);

    const std::vector<GlassShape> &shapes() const {
        return shapes_;
    }

    // Registers `view` as a tracked element whose contour shape follows the view wherever it is drawn.
    // Tracks the view's bounds, corner radius/radii, curve, visibility, position, and transform so the
    // glass stays untransformed in the group while its contour follows the view in group coordinates.
    void addTrackedElement(const std::shared_ptr<View> &view);

    void removeTrackedElement(const std::shared_ptr<View> &view);

    // The tracked elements with the same identifier are one shape around all of them.
    void setTrackedElementUnion(const std::shared_ptr<View> &view, std::optional<std::string> identifier);

    // The shapes the contour is made of: the explicit shapes, then the tracked elements.
    const std::vector<GlassShape> &contourShapes() const {
        return contourShapes_;
    }

    // Smooth-union width on the contour SDF layer across neighbouring shapes; zero takes the exact
    // minimum. See lightmorph::SDFLayer::smoothness.
    void setSmoothness(double smoothness);

    // Gaussian blur radius on the contour SDF layer; see lightmorph::SDFLayer::gaussianRadius.
    void setGaussianRadius(double radius);

    double gaussianRadius() const;

    // Its own group, or that of its window.
    void updateBackdropGroup();

    // Its own group is only for a window that has none.
    void setPrefersWindowBackdropGroup(bool prefers);

    void setResolvedGlass(const ResolvedGlass &glass);

    const ResolvedGlass &resolvedGlass() const;

    protected:
    void didMoveToWindow() override;

    void traitCollectionDidChange(const TraitCollection &previous) override;

    void layoutSubviews() override;

    private:
    void updateGeometry();

    void updateTrackedElements();

    struct Storage;
    const std::optional<std::string> backdropGroupName_;
    bool prefersWindowBackdropGroup_ = false;
    std::unique_ptr<Storage> storage_;
    std::vector<GlassShape> shapes_;
    std::vector<GlassShape> contourShapes_;
};
} // namespace morphglass::detail::glass
