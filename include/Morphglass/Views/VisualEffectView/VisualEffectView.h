//
//  Created by ktiays on 2026/11/13.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Morphglass/Animation/Animation.h"
#include "Morphglass/Views/View/View.h"
#include "Morphglass/VisualEffects/BlurEffect.h"
#include "Morphglass/VisualEffects/GlassContainerEffect.h"
#include "Morphglass/VisualEffects/GlassEffect.h"
#include "Morphglass/VisualEffects/VibrancyEffect.h"
#include "Morphglass/VisualEffects/VisualEffect.h"
#include <memory>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace lightmorph {
class BackdropLayer;
} // namespace lightmorph

namespace morphglass::detail::glass {
class GlassGroupView;
} // namespace morphglass::detail::glass

namespace morphglass {

// How the glass of a container comes and goes. With MatchedGeometry it comes out of the nearest glass, and
// goes back into it, if there is one within the container's spacing; otherwise, and with Materialize, the
// material itself appears in its place. The content fades and focuses with both.
enum class GlassEffectTransition { Identity, MatchedGeometry, Materialize };

// Hosts a BlurEffect, VibrancyEffect, GlassEffect, or GlassContainerEffect and places client
// subviews inside its lazily created contentView.
// A material is kept while nothing behind it changes, however much moves over it. Inside a view with an alpha
// below 1 or with a mask it is drawn again in every frame: such an alpha belongs in what is behind the
// material.
class VisualEffectView : public View {
    public:
    // Views with the same backdrop group name and capture scale sample behind the first member.
    // A glass container owns the capture groups for glass in its content view.
    explicit VisualEffectView(
        std::shared_ptr<const VisualEffect> effect = nullptr,
        std::optional<std::string> backdropGroupName = std::nullopt
    );

    ~VisualEffectView() override;

    std::shared_ptr<VisualEffect> effect() const;

    // Copies `effect`, updates or animates the backing material, and clears any active blur, vibrancy, or
    // glass effect when nullptr.
    void setEffect(std::shared_ptr<const VisualEffect> effect);

    // Morphglass design: draws this view's glass at a fixed tint amount, clear (0) to tinted (1), instead of
    // the system's Liquid Glass setting; nullopt follows the setting again. Glass inside a glass container is
    // drawn by the container, so it takes the container's.
    void setGlassTintAmountOverride(std::optional<double> amount);

    std::optional<double> glassTintAmountOverride() const;

    // The glass of the views of a container with the same identifier, style and tint is one shape around all
    // of them. For glass that turns into another one, SwiftUI's glassEffectID, see MatchedGeometry.
    const std::optional<std::string> &glassUnionIdentifier() const;

    void setGlassUnionIdentifier(std::optional<std::string> identifier);

    // Shows or hides this view's glass and its content. The rest of `changes` happen in the same animation,
    // and the window is laid out after them: a stack makes room for the view, or takes it back, meanwhile.
    void setGlassHidden(
        bool hidden,
        GlassEffectTransition transition = GlassEffectTransition::MatchedGeometry,
        const Animation &animation = Animation::smooth(),
        const std::function<void()> &changes = {},
        std::function<void(bool finished)> completion = {}
    );

    // Lazily creates and attaches the content container view above internal backdrop and overlay views.
    const std::shared_ptr<View> &contentView();

    // Rounds internal backdrop, overlay, content, and glass shapes without clipping outer shadows on
    // `layer`.
    void setContinuousCornerRadius(double radius);

    void setCornerRadius(double radius, bool continuous, CornerMask maskedCorners = CornerMask::All);

    double effectiveCornerRadius() const;

    std::shared_ptr<View> hitTest(lightmorph::Point point) override;

    // Internal inspection accessors for focused hierarchy and material tests.
    std::shared_ptr<detail::glass::GlassGroupView> glassGroupViewForTesting() const;

    std::shared_ptr<lightmorph::BackdropLayer> backdropLayerForTesting() const;

    std::shared_ptr<lightmorph::Layer> tintOverlayLayerForTesting() const;

    protected:
    void layoutSubviews() override;

    void traitCollectionDidChange(const TraitCollection &previous) override;

    void didMoveToWindow() override;

    void didMoveFromWindow(
        const std::shared_ptr<View> &fromWindow, const std::shared_ptr<View> &toWindow
    ) override;

    bool advanceAnimations(double timestamp) override;

    void animatableDataDidChange() override;

    private:
    // The glass out of which this one comes, or into which it goes, when its place is a frame of its
    // superview.
    std::shared_ptr<VisualEffectView> glassNear(lightmorph::Rect frame, bool appears) const;
    // The container's glass that is on its way into `goal`, or into any other. A goal is always one that
    // stays.
    std::vector<std::shared_ptr<VisualEffectView>> glassLeavingInto(const VisualEffectView *goal) const;
    // It ends where its goal ends.
    void placeLeavingGlass() const;

    void updateContentBlur();

    // Has it come or go: out of other glass or into it, or materializing.
    void appear(bool matched);

    // Has it grow for an instant because of the glass that comes out of `source` or goes into it, whose
    // place is `other`.
    void pulseGlass(const VisualEffectView &source, lightmorph::Rect other, bool blurs);

    void ensureConfigured();

    void applyEffectImmediate();

    void refreshGlassContainerAttachment();

    void notifyDescendantGlassViews();

    VisualEffectView *ancestorGlassContainerView() const;

    std::shared_ptr<detail::glass::GlassGroupView>
    ensureContainerGlassBucket(GlassEffectStyle style, const std::optional<Color> &tintColor);

    void refreshContainerBucketMaterials(bool force = false);

    // Resolves this view's glass effect again; standalone glass animates inside an animation block.
    void refreshGlass(const GlassEffect &glass);

    // Observes the system's glass tint amount while this view draws glass of its own.
    void updateGlassTintSubscription();

    void glassTintAmountDidChange();

    void syncCornerGeometry();

    void updateContentViewTraits();

    struct Storage;
    std::unique_ptr<Storage> storage_;
};

} // namespace morphglass
