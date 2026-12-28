//
//  Created by ktiays on 2026/9/27.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Source/Views/NavigationBar/Internal/PlatterContainerView.h"
#include <algorithm>

namespace morphglass::detail::navigationBar {
PlatterContainerView::PlatterContainerView() : glass_(makeGlass()) {
    layer()->setName("NavigationBarPlatterContainer");
    glass_->layer()->setName("NavigationBarPlatterGlass");
    resolveGlass();
    glassTintSubscription_ =
        GlobalState::shared().observeGlassTintAmount([this] { refreshGlassMaterials(); });
}

PlatterContainerView::~PlatterContainerView() = default;

std::shared_ptr<glass::GlassGroupView> PlatterContainerView::makeGlass() const {
    auto glass = std::make_shared<glass::GlassGroupView>();
    glass->setUserInteractionEnabled(false);
    glass->setSmoothness(12);
    return glass;
}

void PlatterContainerView::setPlatterShapes(
    std::vector<glass::GlassShape> shapes,
    lightmorph::Size materialSize,
    std::vector<SeparatePlatter> separate
) {
    if (!glass_->superview()) {
        // The glass is private and below the container's own layer, so the platter views, the
        // container's subviews, sit above it.
        insertPrivateSubview(glass_, 0);
    }
    glass_->setShapes(std::move(shapes));
    if (materialSize != materialSize_) {
        materialSize_ = materialSize;
        resolveGlass();
    }
    while (separateGlasses_.size() > separate.size()) {
        separateGlasses_.back()->removeFromSuperview();
        separateGlasses_.pop_back();
    }
    separatePlatters_.resize(separateGlasses_.size());
    while (separateGlasses_.size() < separate.size()) {
        auto glass = makeGlass();
        glass->layer()->setName("NavigationBarSeparatePlatterGlass");
        // Above the union's glass and below the container's own layer: the private slots before the
        // original layer's.
        insertPrivateSubview(glass, 1 + separateGlasses_.size());
        separateGlasses_.push_back(glass);
    }
    for (size_t index = 0; index < separate.size(); ++index) {
        const auto &platter = separate[index];
        const auto &glass = separateGlasses_[index];
        glass->setShapes({platter.shape});
        glass->setAlpha(std::clamp(platter.opacity, 0.0, 1.0));
        const auto *resolved = index < separatePlatters_.size() ? &separatePlatters_[index] : nullptr;
        if (!resolved || resolved->materialSize != platter.materialSize ||
            resolved->tintAmount != platter.tintAmount || resolved->tint != platter.tint) {
            glass->setResolvedGlass(resolvedGlassFor(platter));
        }
    }
    separatePlatters_ = std::move(separate);
}

const std::vector<glass::GlassShape> &PlatterContainerView::platterShapes() const {
    return glass_->shapes();
}

std::shared_ptr<View> PlatterContainerView::hitTest(lightmorph::Point point) {
    auto result = View::hitTest(point);
    return result.get() == this ? nullptr : result;
}

const glass::ResolvedGlass &PlatterContainerView::resolvedGlass() const {
    return glass_->resolvedGlass();
}

void PlatterContainerView::traitCollectionDidChange(const TraitCollection &previous) {
    View::traitCollectionDidChange(previous);
    if (previous.hasDifferentColorAppearance(traitCollection()) ||
        previous.displayScale != traitCollection().displayScale) {
        refreshGlassMaterials();
    }
}

void PlatterContainerView::refreshGlassMaterials() {
    resolveGlass();
    for (size_t index = 0; index < separateGlasses_.size(); ++index) {
        separateGlasses_[index]->setResolvedGlass(resolvedGlassFor(separatePlatters_[index]));
    }
}

void PlatterContainerView::resolveGlass() {
    // The container renders a single unified glass surface for its SDF union, resolved once for the
    // platters' laid-out size.
    glass_->setResolvedGlass(resolvedGlassFor(materialSize_));
}

glass::ResolvedGlass PlatterContainerView::resolvedGlassFor(const SeparatePlatter &platter) const {
    if (platter.tintAmount <= 0) {
        return resolvedGlassFor(platter.materialSize);
    }
    auto tint = platter.tint.components(traitCollection());
    tint.alpha *= static_cast<float>(platter.tintAmount);
    return resolvedGlassFor(platter.materialSize, tint);
}

glass::ResolvedGlass PlatterContainerView::resolvedGlassFor(
    lightmorph::Size size, const std::optional<lightmorph::Color> &tint
) const {
    // Platter containers use the regular glass variant.
    return glass::GlassMaterialProvider::resolve(
        {glass::GlassVariant::Regular,
         size,
         traitCollection().userInterfaceStyle,
         tint,
         traitCollection().displayScale,
         std::nullopt,
         traitCollection().accessibilityReduceTransparency,
         traitCollection().accessibilityContrast == AccessibilityContrast::High}
    );
}
} // namespace morphglass::detail::navigationBar
