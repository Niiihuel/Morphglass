//
//  Created by ktiays on 2026/9/24.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Source/Menus/ContextMenu/Internal/LiquidMorph/SourceMorph/SourceMorph.h"
#include "Source/Animation/ViewAnimation/InProcessAnimationHost.h"
#include "Source/Menus/ContextMenu/Internal/LiquidMorph/LiquidMorphAnimationContext/LiquidMorphAnimationContext.h"
#include "Source/Menus/ContextMenu/Internal/LiquidMorph/MorphAnimationContainerView/MorphAnimationContainerView.h"
#include "Source/Menus/ContextMenu/Internal/LiquidMorph/ReparentingView/ReparentingView.h"
#include "Scene/PortalLayer.h"
#include "Morphglass/Views/View/MultiLayer.h"
#include "Morphglass/Views/View/View.h"
#include <algorithm>
#include <array>

namespace morphglass::detail::contextMenu {
namespace {
// The nearest container of the view that nothing clips. The closing menu is drawn there, beside the view it
// returns to, and it is larger than the card or scroll view that may hold that view.
std::shared_ptr<View> unclippedContainer(const std::shared_ptr<View> &view) {
    auto container = view->superview();
    for (auto ancestor = container; ancestor; ancestor = ancestor->superview()) {
        if (ancestor->clipsToBounds() && ancestor->superview()) {
            container = ancestor->superview();
        }
    }
    return container;
}

constexpr std::array glassOpacities{
    &glass::ResolvedGlass::outerRefractionOpacity,
    &glass::ResolvedGlass::blurOpacity0,
    &glass::ResolvedGlass::blurOpacity1,
    &glass::ResolvedGlass::blurOpacity2,
    &glass::ResolvedGlass::blurOpacity3,
    &glass::ResolvedGlass::blurFillDarkenOpacity,
    &glass::ResolvedGlass::blurFillLightenOpacity,
    &glass::ResolvedGlass::blurFillNormalOpacity,
    &glass::ResolvedGlass::faceFillOpacity,
    &glass::ResolvedGlass::faceOpacity,
    &glass::ResolvedGlass::bleedOpacity,
    &glass::ResolvedGlass::ringShadowOpacity,
    &glass::ResolvedGlass::shadowOpacity
};

// Clamp glass material opacities at 0 while letting radii and amounts follow spring undershoot.
glass::ResolvedGlass clampedOpacities(glass::ResolvedGlass glass) {
    for (const auto member : glassOpacities) {
        glass.*member = std::max(0.0, glass.*member);
    }
    return glass;
}

// The group's glass, resolved for its shape.
glass::ResolvedGlass sourceGlass(const MorphSource &source, const TraitCollection &traits) {
    if (!source.setGlassHidden) {
        // A source without glass, such as a filled button: the menu's glass, with its light and what it
        // bends, fades away as it returns.
        auto glass = glass::ResolvedGlass::identity();
        glass.lightingAmount = 0;
        return glass;
    }
    const auto &group = source.groupGlass;
    return glass::GlassMaterialProvider::resolve(
        {group && group->style() == GlassEffectStyle::Clear ? glass::GlassVariant::Clear
                                                            : glass::GlassVariant::Regular,
         source.groupRect.size,
         traits.userInterfaceStyle,
         group && group->tintColor() ? std::optional(group->tintColor()->components(traits)) : std::nullopt,
         traits.displayScale,
         std::nullopt,
         traits.accessibilityReduceTransparency,
         traits.accessibilityContrast == AccessibilityContrast::High}
    );
}

// Of the fade, of what comes and of what goes.
constexpr double enteringResponse = 0.5;
constexpr double leavingResponse = 0.4;

double cornerRadius(const MorphSource &source) {
    const double capsule = std::min(source.groupRect.size.width, source.groupRect.size.height) / 2;
    return std::min(source.groupCornerRadius.value_or(capsule), capsule);
}

// A replay of another view's rendering through a portal layer.
class PortalView final : public View {
    public:
    PortalView() {
        setUserInteractionEnabled(false);
        portal_ = std::make_shared<lightmorph::PortalLayer>();
        layer()->addSublayer(portal_);
    }

    // Replays `source` (a view's whole composition: its outermost layer) with `origin` of its
    // coordinates at the receiver's origin.
    void
    setSource(const std::shared_ptr<lightmorph::Layer> &source, lightmorph::Point origin, bool hidesSource) {
        portal_->setSourceLayer(source);
        portal_->setHidesSourceLayer(hidesSource);
        if (source) {
            const auto size = source->bounds().size;
            portal_->setFrame({-origin.x, -origin.y, size.width, size.height});
        }
    }

    private:
    std::shared_ptr<lightmorph::PortalLayer> portal_;
};
} // namespace

SourceMorph::SourceMorph(MorphSource &source)
    : source_(source), context_(std::make_shared<LiquidMorphAnimationContext>()), morph_(context_) {
    // The lensing layer is inside the shared container's kick view, above its glass group.
    context_->sharedAnimationContainerView()->kickView()->layer()->addSublayer(morph_.layer());
}

SourceMorph::~SourceMorph() {
    restoreSourceGlass();
}

void SourceMorph::installIn(const std::shared_ptr<View> &container) {
    concealer_ = std::make_shared<PortalView>();
    concealer_->layer()->setOpacity(0);
    container->addSubview(concealer_);
}

void SourceMorph::hideSource() {
    // Hide the whole source glass group while its menu is shown.
    if (source_.setGlassHidden && !hidesSourceGlass_) {
        hidesSourceGlass_ = true;
        source_.setGlassHidden(true);
    }
    const auto group = source_.groupContent.lock();
    if (!group) {
        return;
    }
    // The group's whole composition is replayed and hidden through its outermost layer, which must
    // stay the same layer while the menu holds it, even when the flex glow comes or goes.
    if (!multiLayerAssertion_) {
        multiLayerAssertion_ = group->takeMultiLayerAssertion();
    }
    if (concealer_) {
        std::static_pointer_cast<PortalView>(concealer_)
            ->setSource(group->outermostLayer(), source_.groupContentOrigin, true);
    }
}

void SourceMorph::endSourceHiding() {
    // Released at the start of dismissal; the morph's own portal keeps the group hidden until the
    // dismissal morph completes.
    if (concealer_) {
        std::static_pointer_cast<PortalView>(concealer_)->setSource(nullptr, {}, false);
    }
}

bool SourceMorph::updateSourceLayout() {
    // The presented rects stay if the source is no longer available.
    const auto layout = source_.resolveLayout ? source_.resolveLayout() : std::nullopt;
    if (!layout) {
        return false;
    }
    const bool changed = layout->groupRect != source_.groupRect || layout->itemRect != source_.itemRect;
    source_.groupRect = layout->groupRect;
    source_.itemRect = layout->itemRect;
    return changed;
}

void SourceMorph::start(const MorphDestination &destination, bool expanding) {
    if (!running_) {
        fades_ = destination.container->traitCollection().accessibilityReduceMotion;
    }
    if (fades_) {
        startFade(destination, expanding);
        return;
    }
    // The source group morphs into the menu through the tapped item. Each item is replayed by a portal
    // that hides it. The presentation's group blob starts from the group's model size about its presented
    // centre, at its presented (flex) scale. Once the menu has begun to dismiss, the group is back at its
    // layout frame.
    returned_ |= !expanding;
    const auto &size = source_.groupRect.size;
    const bool fromPresentedGroup = !returned_ && source_.presentedGroupRect.size.width > 0;
    const auto &presented = fromPresentedGroup ? source_.presentedGroupRect : source_.groupRect;
    morph::MorphItem collapsed;
    collapsed.frame = {
        presented.origin.x + (presented.size.width - size.width) / 2,
        presented.origin.y + (presented.size.height - size.height) / 2,
        size.width,
        size.height
    };
    collapsed.scale = fromPresentedGroup && size.width > 0 ? presented.size.width / size.width : 1;
    collapsed.cornerRadius = cornerRadius(source_);
    if (const auto group = source_.groupContent.lock()) {
        collapsed.content = {
            group->outermostLayer(),
            {source_.groupContentOrigin.x, source_.groupContentOrigin.y, size.width, size.height},
            true
        };
        collapsed.coordinator = std::make_shared<MorphableCoordinator>(
            group, unclippedContainer(group), source_.groupReparentingContainer
        );
    }
    const auto &frame = destination.frame;
    morph::MorphItem expanded;
    expanded.frame = frame;
    expanded.cornerRadius = destination.cornerRadius;
    expanded.anchorY = destination.hangsDown ? 0 : 1;
    expanded.content = {destination.content->layer(), {0, 0, frame.size.width, frame.size.height}, true};
    expanded.coordinator = std::make_shared<MorphableCoordinator>(destination.content, destination.container);
    morph::MorphPivot pivot;
    pivot.frame = source_.itemRect;
    pivot.coordinator = collapsed.coordinator;
    morph_.setContainerSize(destination.windowSize);
    morph_.setPointScale(destination.container->traitCollection().displayScale);
    const auto &spring = expanding ? presentationSpring : dismissalSpring;
    morph_.morph(collapsed, expanded, pivot, expanding, spring);
    glassMaterial_.retarget(expanding ? 0 : 1, spring.response, spring.dampingRatio);
    running_ = true;
    // Every reparenting view's user interaction follows !isDismiss.
    context_->setReparentingViewsUserInteractionEnabled(expanding);
}

void SourceMorph::startFade(const MorphDestination &destination, bool expanding) {
    if (!running_) {
        presence_.snap(expanding ? 0 : 1);
        sourcePresence_.snap(expanding ? 1 : 0);
    }
    presence_.retarget(expanding ? 1 : 0, expanding ? enteringResponse : leavingResponse, 1);
    sourcePresence_.retarget(expanding ? 0 : 1, expanding ? leavingResponse : enteringResponse, 1);
    running_ = true;
    fadingDestination_ = destination.container;
    if (const auto group = source_.groupContent.lock()) {
        const auto &container = context_->sharedAnimationContainerView();
        const MorphableCoordinator item(group, unclippedContainer(group), source_.groupReparentingContainer);
        context_->configureMorphAnimationHierarchyIfNeeded(&item);
        context_->configureReparentingView({&item});
        if (!fadingSource_) {
            fadingSource_ = std::make_shared<PortalView>();
        }
        View::performWithoutAnimation([&] {
            container->kickView()->addSubview(fadingSource_);
            fadingSource_->setFrame(source_.groupRect);
        });
        std::static_pointer_cast<PortalView>(fadingSource_)
            ->setSource(group->outermostLayer(), source_.groupContentOrigin, true);
    }
    updateFade();
}

void SourceMorph::updateFade() {
    View::performWithoutAnimation([&] {
        if (const auto destination = fadingDestination_.lock()) {
            destination->setAlpha(static_cast<float>(std::clamp(presence_.value(), 0.0, 1.0)));
        }
        if (fadingSource_) {
            fadingSource_->setAlpha(static_cast<float>(std::clamp(sourcePresence_.value(), 0.0, 1.0)));
        }
    });
}

void SourceMorph::animateReturn(const std::function<void()> &animations) {
    if (fades_) {
        return;
    }
    animateUsingSpringWithDampingRatio(
        dismissalSpring.dampingRatio, dismissalSpring.response, false, animations
    );
}

void SourceMorph::setWindowSize(lightmorph::Size size) {
    morph_.setContainerSize(size);
    if (const auto &container = context_->sharedAnimationContainerView(); container->superview()) {
        container->setFrame(container->superview()->bounds());
    }
}

bool SourceMorph::isMoving() {
    if (fades_) {
        return presence_.isRunning() || sourcePresence_.isRunning();
    }
    return morph_.advance(0);
}

bool SourceMorph::advance(double delta) {
    if (!running_) {
        return false;
    }
    if (fades_) {
        const bool enters = presence_.advance(delta, SpringTolerance::standard());
        const bool leaves = sourcePresence_.advance(delta, SpringTolerance::standard());
        updateFade();
        return enters || leaves;
    }
    const bool moves = morph_.advance(delta);
    return glassMaterial_.advance(delta, SpringTolerance::standard()) || moves;
}

void SourceMorph::updateGlass(const glass::ResolvedGlass &destination, const TraitCollection &traits) {
    if (!running_) {
        return;
    }
    // The morph's SDF elements join the container's glass group (smoothness 0, 20 pt gaussian until union).
    const auto glass = glassView();
    if (fades_) {
        glass->setGaussianRadius(0);
        glass->setShapes({{source_.groupRect, cornerRadius(source_)}});
        glass->setResolvedGlass(sourceGlass(source_, traits));
        glass->setAlpha(
            source_.setGlassHidden ? static_cast<float>(std::clamp(sourcePresence_.value(), 0.0, 1.0)) : 0
        );
        return;
    }
    const auto shapes = morph_.shapes();
    const double returned = glassMaterial_.value();
    glass->setGaussianRadius(morph_.unionGaussianRadius());
    glass->setShapes({{shapes[0].rect, shapes[0].cornerRadius}, {shapes[1].rect, shapes[1].cornerRadius}});
    glass->setResolvedGlass(clampedOpacities(
        glass::ResolvedGlass::interpolated(destination, sourceGlass(source_, traits), returned)
    ));
    // Glass that does nothing still redraws what is behind it, softened and with an edge.
    glass->setAlpha(source_.setGlassHidden ? 1 : std::clamp((1 - returned) * 4, 0.0, 1.0));
}

void SourceMorph::rest() {
    morph_.finish();
    if (fadingSource_) {
        fadingSource_->removeFromSuperview();
        std::static_pointer_cast<PortalView>(fadingSource_)->setSource(nullptr, {}, false);
    }
    context_->removeFromHierarchyAtRest();
    running_ = false;
}

void SourceMorph::finish() {
    rest();
    context_->teardown();
    endSourceHiding();
    multiLayerAssertion_.reset();
    restoreSourceGlass();
}

void SourceMorph::restoreSourceGlass() {
    if (hidesSourceGlass_ && source_.setGlassHidden) {
        source_.setGlassHidden(false);
    }
    hidesSourceGlass_ = false;
}

std::shared_ptr<glass::GlassGroupView> SourceMorph::glassView() const {
    return context_->sharedAnimationContainerView()->glassView();
}
} // namespace morphglass::detail::contextMenu
