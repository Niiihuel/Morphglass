//
//  Created by ktiays on 2026/9/24.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Source/Menus/ContextMenu/Internal/ContextMenuView.h"
#include "Source/Views/Dock/DockBalloon.h"
#include "Source/Animation/ViewAnimation/InProcessAnimationHost.h"
#include "Source/Menus/ContextMenu/Internal/ActionScrubbingHandoffGestureRecognizer/ActionScrubbingHandoffGestureRecognizer.h"
#include "Source/Menus/ContextMenu/Internal/ContextMenuFlocker/ContextMenuFlocker.h"
#include "Source/Menus/ContextMenu/Internal/ContextMenuPanController/ContextMenuPanController.h"
#include "Source/Menus/ContextMenu/Internal/LiquidMorph/LiquidMorphAnimationContext/LiquidMorphAnimationContext.h"
#include "Source/Menus/ContextMenu/Internal/LiquidMorph/MorphAnimationContainerView/MorphAnimationContainerView.h"
#include "Source/Menus/ContextMenu/Internal/LiquidMorph/ReparentingView/ReparentingView.h"
#include "Source/Menus/ContextMenu/Internal/SelectionDelayGestureRecognizer.h"
#include "Source/Menus/ContextMenuInteraction/Internal/MorphingPlatterView/MorphingPlatterView.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Events/EventDispatcher.h"
#include "Morphglass/Events/Touch.h"
#include "Morphglass/Gestures/ContinuousSelectionGestureRecognizer/ContinuousSelectionGestureRecognizer.h"
#include "Morphglass/Gestures/HoverGestureRecognizer/HoverGestureRecognizer.h"
#include "Morphglass/Gestures/TapGestureRecognizer/TapGestureRecognizer.h"
#include "Source/Interactions/PassthroughScrollInteraction/PassthroughScrollInteraction.h"
#include "Morphglass/Interactions/FlexInteraction/FlexInteraction.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Scene/PortalLayer.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace morphglass::detail::contextMenu {
namespace {
constexpr double scrollingSelectionAllowableMovement = 10;
constexpr double autoNavigationDelay = 0.5;
constexpr double unhighlightDelay = 0.1;
// Stacked submenus: the springs navigateDown and navigateUp build.
const Spring submenuSpring = Spring::fromResponse(0.4, 0.85);
const Spring submenuReturnSpring = Spring::fromResponse(0.4, 1.0);
// The submenu title's expansion uses plain view springs without morph speed scaling.
const Spring submenuTitleSpring = Spring::fromResponse(0.2, 1.0);
const Spring submenuTitleReturnSpring = Spring::fromResponse(0.5, 1.0);
// The parent shrinks to 0.97 about its attachment corner.
constexpr double parentScale = 0.97;
// Of the menu as it comes from what was pressed, and as it goes.
constexpr double dismissedScale = 0.2;
constexpr double minimumContainerInset = 8;

double lerp(double a, double b, double t) {
    return a + (b - a) * t;
}

lightmorph::Point lerp(lightmorph::Point a, lightmorph::Point b, double t) {
    return {lerp(a.x, b.x, t), lerp(a.y, b.y, t)};
}

lightmorph::Point rectCenter(lightmorph::Rect rect) {
    return {rect.origin.x + rect.size.width / 2, rect.origin.y + rect.size.height / 2};
}

bool contains(lightmorph::Rect rect, lightmorph::Point point) {
    return point.x >= rect.origin.x && point.y >= rect.origin.y &&
           point.x < rect.origin.x + rect.size.width && point.y < rect.origin.y + rect.size.height;
}

lightmorph::Transform3D scaleTransform(double scale, lightmorph::Point translation = {}) {
    lightmorph::Transform3D transform;
    transform.m11 = scale;
    transform.m22 = scale;
    transform.m41 = translation.x;
    transform.m42 = translation.y;
    return transform;
}

// The one with the identifier that the menu shows, also within the menus it displays inline.
std::shared_ptr<Menu> submenuOf(const Menu &menu, const std::string &identifier) {
    for (const auto &element : menu.children()) {
        if (const auto child = std::dynamic_pointer_cast<Menu>(element)) {
            if (child->identifier() == identifier) {
                return child;
            }
            const auto inside = child->displaysInline() ? submenuOf(*child, identifier) : nullptr;
            if (inside) {
                return inside;
            }
        }
    }
    return nullptr;
}

// The frame a view presents under its center-anchored transform, matching the glass SDF element
// scale and position.
lightmorph::Rect presentedFrame(const View &view) {
    const auto &m = view.outermostLayer()->transform();
    const auto size = view.bounds().size;
    const auto center = view.center();
    return {
        center.x + m.m41 - size.width * m.m11 / 2,
        center.y + m.m42 - size.height * m.m22 / 2,
        size.width * m.m11,
        size.height * m.m22
    };
}

double presentedScale(const View &view) {
    const auto &m = view.outermostLayer()->transform();
    return std::min(m.m11, m.m22);
}

// Only the fields that differ are written, in the order anchor point, bounds, centre, transform, alpha
// (alpha within 2.2e-16). The setters record view animations inside an animation scope.
void contextMenuItemLayoutApply(const auto &layout, View &view) {
    const auto layer = view.outermostLayer();
    if (layer->anchorPoint() != layout.anchorPoint) {
        layer->setAnchorPoint(layout.anchorPoint);
    }
    if (view.bounds() != layout.bounds) {
        view.setBounds(layout.bounds);
    }
    if (view.center() != layout.center) {
        view.setCenter(layout.center);
    }
    if (view.transform() != layout.transform) {
        view.setTransform(layout.transform);
    }
    if (std::abs(view.alpha() - layout.alpha) > std::numeric_limits<double>::epsilon()) {
        view.setAlpha(layout.alpha);
    }
}

class MenuFlexDelegate final : public FlexInteractionDelegate {
    public:
    std::function<bool(const FlexInteraction &, lightmorph::Point)> shouldBegin_;
    std::function<void()> didUpdate_;

    bool shouldBeginAtPoint(const FlexInteraction &interaction, lightmorph::Point point) override {
        return shouldBegin_ && shouldBegin_(interaction, point);
    }

    void didIssueUpdate(const FlexInteraction &, const FlexUpdate &) override {
        if (didUpdate_) {
            didUpdate_();
        }
    }
};

class ClipView final : public View {
    public:
    void setCornerRadius(double radius) {
        layer()->setCornerRadius(radius);
    }

    std::shared_ptr<View> hitTest(lightmorph::Point point) override {
        auto result = View::hitTest(point);
        return result.get() == this ? nullptr : result;
    }
};

} // namespace

class ContextMenuView::PanDelegate final : public ContextMenuPanControllerDelegate {
    public:
    explicit PanDelegate(ContextMenuView &owner) : owner_(&owner) {}

    bool
    panControllerShouldBeginAtLocation(lightmorph::Point locationInContainer, bool allowSwipeDown) override {
        if (!owner_ || owner_->dismissing_ || owner_->dismissed_) {
            return false;
        }
        if (!allowSwipeDown) {
            // While the initial long-press continuation touch is still held, allow gentle rubberbanding
            // simultaneously with action scrubbing handoff.
            return true;
        }
        if (owner_->isInsideMenu(locationInContainer)) {
            const auto list = owner_->currentListView();
            return !list || !list->scrollsContent();
        }
        return true;
    }

    double panControllerRestingPlatterHeight() const override {
        return owner_ ? owner_->layoutResult_.previewFrame.size.height : 0.0;
    }

    void panControllerDidUpdate() override {
        if (owner_) {
            owner_->updatePreviewTransition();
            owner_->setNeedsAnimationUpdate();
        }
    }

    void panControllerDidRequestDismiss(double verticalVelocity) override {
        if (owner_) {
            owner_->dismissFromPan(verticalVelocity);
        }
    }

    ContextMenuView *owner_ = nullptr;
};

std::optional<lightmorph::Rect> frameInWindow(const View &view, bool presented) {
    const auto parent = view.superview();
    const auto window = view.window();
    if (!parent || !window) {
        return std::nullopt;
    }
    auto size = view.bounds().size;
    auto center = view.center();
    if (presented) {
        // The width is rounded and the height floored to pixels.
        const double pixel = std::max(1.0, view.traitCollection().displayScale);
        const auto &m = view.outermostLayer()->transform();
        center = {center.x + m.m41, center.y + m.m42};
        size = {
            std::round(size.width * m.m11 * pixel) / pixel, std::floor(size.height * m.m22 * pixel) / pixel
        };
    }
    const auto middle = parent->convertPointToView(center, window);
    if (!middle) {
        return std::nullopt;
    }
    return lightmorph::Rect{middle->x - size.width / 2, middle->y - size.height / 2, size.width, size.height};
}

std::optional<ContextMenuSource>
sourceInGlass(const std::shared_ptr<VisualEffectView> &glass, const std::shared_ptr<View> &item) {
    ContextMenuSource source;
    source.resolveLayout = [weakGlass = std::weak_ptr(glass),
                            weakItem = std::weak_ptr(item)]() -> std::optional<ContextMenuSourceLayout> {
        const auto glass = weakGlass.lock();
        const auto item = weakItem.lock();
        const auto group = glass ? frameInWindow(*glass) : std::nullopt;
        const auto part = item ? frameInWindow(*item) : std::nullopt;
        return group && part ? std::optional(ContextMenuSourceLayout{*group, *part}) : std::nullopt;
    };
    const auto layout = source.resolveLayout();
    if (!layout) {
        return std::nullopt;
    }
    source.groupRect = layout->groupRect;
    source.presentedGroupRect = frameInWindow(*glass, true).value_or(layout->groupRect);
    source.itemRect = layout->itemRect;
    source.groupContent = glass->contentView();
    source.itemContent = item;
    source.sender = item;
    source.rightToLeft =
        glass->effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    source.groupGlass = std::dynamic_pointer_cast<const GlassEffect>(glass->effect());
    if (glass->effect()) {
        source.setGlassHidden = [weakGlass = std::weak_ptr(glass), effect = glass->effect()](bool hidden) {
            if (const auto glass = weakGlass.lock()) {
                glass->setEffect(hidden ? nullptr : effect);
            }
        };
    }
    return source;
}

bool prioritizesFirstElements(MenuElementOrder order, const View &source) {
    if (order != MenuElementOrder::Automatic) {
        return order == MenuElementOrder::Priority;
    }
    if (source.traitCollection().userInterfaceIdiom == UserInterfaceIdiom::Mac) {
        return false;
    }
    for (auto view = source.superview(); view; view = view->superview()) {
        if (std::dynamic_pointer_cast<ScrollView>(view)) {
            return false;
        }
    }
    return true;
}

ContextMenuView::ContextMenuView(std::shared_ptr<Menu> menu, ContextMenuSource source)
    : menu_(std::move(menu)), source_(std::move(source)), morph_(source_),
      isRichPresentation_(source_.isRichPresentation || source_.preview.has_value()) {
    layer()->setName("ContextMenuContainer");
    setAccessibilityViewIsModal(true);
}

std::vector<AccessibilityElement> ContextMenuView::accessibilityElements() const {
    const auto list = currentListView();
    if (!list) {
        return {};
    }
    const auto self =
        std::static_pointer_cast<ContextMenuView>(std::const_pointer_cast<View>(shared_from_this()));
    std::vector<AccessibilityElement> result;
    for (const auto &element : list->elements()) {
        AccessibilityElement item;
        item.label = element->title();
        if (item.label.empty() && element->image()) {
            item.label = element->image()->accessibilityLabel();
        }
        item.value = element->subtitle();
        item.traits = AccessibilityTraits::Button;
        const auto action = std::dynamic_pointer_cast<Action>(element);
        if (action && action->state() != MenuElementState::Off) {
            item.traits = item.traits | AccessibilityTraits::Selected;
        }
        if (!element->canBeHighlighted()) {
            item.traits = item.traits | AccessibilityTraits::NotEnabled;
        }
        if (const auto rect = list->rectForElement(*element)) {
            const auto origin = list->convertPointToView(rect->origin, self).value_or(lightmorph::Point{});
            item.frame = {origin.x, origin.y, rect->size.width, rect->size.height};
        }
        item.focused = element == list->highlightedElement();
        item.activate = [weak = std::weak_ptr(self), chosen = std::weak_ptr(element)] {
            if (const auto self = weak.lock()) {
                self->selectElement(chosen.lock());
            }
        };
        result.push_back(std::move(item));
    }
    return result;
}

void ContextMenuView::buildHierarchy() {
    if (!lists_.empty()) {
        return;
    }
    const auto self = std::static_pointer_cast<ContextMenuView>(shared_from_this());
    // The menu view holds the menu's glass and content, so touches on a list's scroll view reach its
    // recognizers too.
    menuView_ = std::make_shared<View>();
    menuView_->layer()->setName("ContextMenuView");
    // Its elements are given one by one.
    menuView_->setAccessibilityElementsHidden(true);
    if (isRichPresentation_) {
        dimmingView_ = std::make_shared<VisualEffectView>();
        dimmingView_->setBackgroundColor(Color::dynamic([](const TraitCollection &traits) {
            return Color::withWhite(0, traits.userInterfaceStyle == UserInterfaceStyle::Dark ? 0.48f : 0.2f);
        }));
        addSubview(dimmingView_);
        platterTransition_ = std::make_shared<View>();
        platterTransition_->layer()->setName("ContextMenuPlatterTransitionView");
        platterTransition_->setAccessibilityElementsHidden(true);
        addSubview(platterTransition_);

        if (source_.handedOffPlatter) {
            source_.handedOffPlatter->removeFromSuperview();
            previewPlatter_ = std::move(source_.handedOffPlatter);
            hasPreviewContent_ = true;
        } else if (source_.preview) {
            if (const auto preview = source_.preview->lock()) {
                previewPlatter_ = MorphingPlatterView::createForPresentation(preview);
                hasPreviewContent_ = previewPlatter_ != nullptr;
            }
        }
        if (previewPlatter_) {
            previewPlatter_->setUserInteractionEnabled(true);
            platterTransition_->addSubview(previewPlatter_);
            previewTap_ = std::make_shared<TapGestureRecognizer>();
            previewTap_->addTarget(self, &ContextMenuView::handlePreviewTap);
            previewPlatter_->addGestureRecognizer(previewTap_);

            if (!source_.secondaryPlatters.empty()) {
                flocker_ = ContextMenuFlocker::create(
                    std::move(source_.secondaryPlatters), platterTransition_, previewPlatter_
                );
            }
        }
        platterTransition_->addSubview(menuView_);
    } else {
        addSubview(menuView_);
    }
    glass_ = std::make_shared<glass::GlassGroupView>();
    menuView_->addSubview(glass_);
    contentHost_ = std::make_shared<View>();
    contentHost_->layer()->setName("ContextMenuContent");
    contentHost_->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
    contentClip_ = std::make_shared<ClipView>();
    contentClip_->setClipsToBounds(true);
    contentHost_->addSubview(contentClip_);
    menuView_->addSubview(contentHost_);
    morph_.installIn(menuView_);
    Level root;
    root.list = std::make_shared<ListView>(menu_, false, source_.rightToLeft);
    root.host = contentHost_;
    root.clip = contentClip_;
    root.glass = glass_;
    root.scale.snap(1);
    root.opacity.snap(1);
    contentClip_->addSubview(root.list);
    root.list->setDeferredElementHandler(relayout());
    installFlex(root);
    lists_.push_back(std::move(root));

    const auto weak = std::weak_ptr(std::static_pointer_cast<ContextMenuView>(shared_from_this()));
    selection_ = std::make_shared<ContinuousSelectionGestureRecognizer>();
    selection_->setCancelsTouchesInView(false);
    selection_->setShouldReceive([weak](const PointerEvent &event) {
        const auto self = weak.lock();
        if (!self || self->dismissing_) {
            return false;
        }
        const auto window = self->window();
        const auto point = window ? window->convertPointToView(event.location, self) : std::nullopt;
        return point && self->isInsideMenu(*point);
    });
    selection_->setSimultaneousRecognition([weak](std::shared_ptr<GestureRecognizer> other) {
        const auto self = weak.lock();
        for (auto view = other ? other->view() : nullptr; view && self; view = view->superview()) {
            if (view == self) {
                return true;
            }
        }
        return false;
    });
    selection_->addTarget(weak.lock(), &ContextMenuView::handleSelectionGesture);
    menuView_->addGestureRecognizer(selection_);
    selectionDelay_ = std::make_shared<SelectionDelayGestureRecognizer>();
    selectionDelay_->setCancelsTouchesInView(false);
    selectionDelay_->setDelaysTouchesEnded(false);
    selectionDelay_->setShouldReceive([weak](const PointerEvent &event) {
        const auto self = weak.lock();
        if (!self || self->dismissing_) {
            return false;
        }
        const auto window = self->window();
        const auto point = window ? window->convertPointToView(event.location, self) : std::nullopt;
        return point && self->isInsideMenu(*point);
    });
    selectionDelay_->setSimultaneousRecognition([](std::shared_ptr<GestureRecognizer>) { return true; });
    menuView_->addGestureRecognizer(selectionDelay_);
    selection_->requireFailureOf(selectionDelay_);
    if (isRichPresentation_) {
        auto dismissTap = std::make_shared<TapGestureRecognizer>();
        dismissTap->addTarget(weak.lock(), &ContextMenuView::dismissFromBackground);
        dimmingView_->addGestureRecognizer(dismissTap);
        if (hasPreviewContent_) {
            panDelegate_ = std::make_unique<PanDelegate>(*this);
            panController_ = ContextMenuPanController::create(self, panDelegate_.get());
        }
    } else {
        // Phone glass menus pass background contacts through. A tap outside dismisses and is eaten; a drag
        // outside dismisses once it moves 10 points and continues in the content behind.
        passthrough_ = std::make_shared<detail::PassthroughScrollInteraction>();
        passthrough_->setShouldInteract([weak](lightmorph::Point windowPoint) {
            const auto self = weak.lock();
            const auto window = self ? self->window() : nullptr;
            if (!window || self->dismissing_) {
                return false;
            }
            window->hitTest(windowPoint);
            return self->lastHitTestPassedThrough_;
        });
        passthrough_->setDidRecognize([weak](detail::PassthroughEndReason, lightmorph::Point) {
            if (const auto self = weak.lock()) {
                self->dismiss(DismissalReason::OutsideTap, true);
            }
            return true;
        });
        addInteraction(passthrough_);
    }
    hover_ = std::make_shared<HoverGestureRecognizer>();
    hover_->addTarget(weak.lock(), &ContextMenuView::handleHoverGesture);
    menuView_->addGestureRecognizer(hover_);
    // Attach the scrubbing handoff recognizer with 0 hysteresis when the menu allows immediate selection.
    handoff_ = std::make_shared<ActionScrubbingHandoffGestureRecognizer>();
    if (source_.allowsImmediateSelection) {
        handoff_->setHysteresis(0);
    }
    handoff_->addTarget(weak.lock(), &ContextMenuView::handleActionHandoffGesture);
    addGestureRecognizer(handoff_);
}

void ContextMenuView::installFlex(Level &level) {
    if (!flexDelegate_) {
        const auto weak = std::weak_ptr(std::static_pointer_cast<ContextMenuView>(shared_from_this()));
        auto delegate = std::make_shared<MenuFlexDelegate>();
        delegate->shouldBegin_ = [weak](const FlexInteraction &interaction, lightmorph::Point point) {
            const auto self = weak.lock();
            if (!self || self->dismissing_) {
                return false;
            }
            for (const auto &level : self->lists_) {
                if (level.flex.get() == &interaction) {
                    const auto bounds = level.host->bounds();
                    return !level.closing && level.list->isUserInteractionEnabled() &&
                           point.x >= bounds.origin.x && point.y >= bounds.origin.y &&
                           point.x <= bounds.origin.x + bounds.size.width &&
                           point.y <= bounds.origin.y + bounds.size.height;
                }
            }
            return false;
        };
        delegate->didUpdate_ = [weak] {
            if (const auto self = weak.lock()) {
                self->updateGlass();
                self->updateSubmenus();
            }
        };
        flexDelegate_ = delegate;
    }
    const auto viewGlass = glass::ViewGlass::contextMenu();
    if (!viewGlass.flexible) {
        return;
    }
    level.flex = std::make_shared<FlexInteraction>();
    level.flex->setPreferredVariant(viewGlass.flexVariant);
    level.flex->setPreferredFlexSources(FlexSources::All);
    level.flex->setDelegate(flexDelegate_);
    level.host->addInteraction(level.flex);
}

std::function<void()> ContextMenuView::relayout() {
    const auto weak = std::weak_ptr(std::static_pointer_cast<ContextMenuView>(shared_from_this()));
    return [weak] {
        if (auto self = weak.lock()) {
            self->setNeedsLayout();
            self->setNeedsAnimationUpdate();
        }
    };
}

// A menu released before its dismissal finished stops hiding its source group's glass and releases platters.
ContextMenuView::~ContextMenuView() {
    if (panDelegate_) {
        panDelegate_->owner_ = nullptr;
    }
    if (panController_) {
        panController_->detach();
        panController_.reset();
    }
    if (flocker_) {
        flocker_->tearDown();
        flocker_.reset();
    }
    if (previewPlatter_) {
        previewPlatter_->tearDown();
        previewPlatter_.reset();
    }
    if (source_.handedOffPlatter) {
        source_.handedOffPlatter->tearDown();
        source_.handedOffPlatter.reset();
    }
    for (auto &secondary : source_.secondaryPlatters) {
        if (secondary.platter) {
            secondary.platter->tearDown();
        }
    }
}

double ContextMenuView::presentationProgress() const {
    if (usesBasicMorph()) {
        return previewTransition_.value();
    }
    return morph_.isRunning() ? morph_.progress() : (dismissed_ ? 0 : 1);
}

double ContextMenuView::actionsViewWidth() const {
    // The default width, whatever the titles. At accessibility sizes, the container less its horizontal
    // content margin on each side; the Glass accessibilityMenuMaximumWidthProvider gives the same for the
    // screen, and the smaller wins.
    if (!isAccessibilityCategory(traitCollection().preferredContentSizeCategory)) {
        const double needed = lists_.empty() ? 0 : lists_.front().list->widthForTitles();
        const auto &metrics = metricsFor(traitCollection());
        return std::clamp(needed, metrics.defaultMenuWidth, metrics.maximumMenuWidth);
    }
    const auto size = bounds().size;
    const auto safe = safeAreaInsets();
    // Horizontal content margin: 16 pt up to 402 pt usable width or when side safe insets exist,
    // 20 pt otherwise.
    const double width = size.width - safe.left - safe.right;
    const double margin = width <= 402 || (safe.left > 0 && safe.right > 0) ? 16 : 20;
    return std::max(0.0, size.width - 2 * margin);
}

void ContextMenuView::computeMenuFrame() {
    const auto size = bounds().size;
    const auto safe = safeAreaInsets();
    const double top = std::max(minimumContainerInset, safe.top);
    const double left = std::max(minimumContainerInset, safe.left);
    const double bottom = std::max(minimumContainerInset, safe.bottom);
    const double right = std::max(minimumContainerInset, safe.right);
    const lightmorph::Rect content{
        left, top, std::max(0.0, size.width - left - right), std::max(0.0, size.height - top - bottom)
    };
    const auto list = lists_.front().list;
    auto menuSize = list->preferredSize(std::min(actionsViewWidth(), content.size.width));
    menuSize.height = list->heightThatFits({menuSize.width, content.size.height});
    if (usesBasicMorph()) {
        if (dimmingView_) {
            dimmingView_->setFrame(bounds());
        }
        if (platterTransition_) {
            platterTransition_->setFrame(bounds());
        }
        ContextMenuLayoutInput input;
        input.containerSize = size;
        input.safeAreaInsets = safe;
        input.regularHorizontalSizeClass =
            traitCollection().horizontalSizeClass == UserInterfaceSizeClass::Regular;
        input.rightToLeft = source_.rightToLeft;
        input.isCompact = !isRichPresentation_;
        input.hasPreview = hasPreviewContent_;
        input.hasCustomPreview = hasPreviewContent_ && source_.expandedPreview != nullptr;
        input.attachmentPoint = source_.attachmentPoint.value_or(rectCenter(source_.groupRect));
        input.sourcePreviewRect = source_.groupRect;
        input.menuWidth = actionsViewWidth();
        input.menuPreferredHeight = menuSize.height;
        input.displayScale = traitCollection().displayScale;
        if (input.hasCustomPreview) {
            const auto existing = source_.expandedPreview->bounds().size;
            if (existing.width > 0 && existing.height > 0) {
                input.customPreviewPreferredSize = existing;
            } else {
                input.customPreviewPreferredSize = source_.expandedPreview->sizeThatFits(
                    {std::min(content.size.width, ContextMenuLayoutArbiter::customPreviewMaxWidth),
                     std::min(content.size.height * 0.75, ContextMenuLayoutArbiter::customPreviewMaxHeight)}
                );
            }
        }
        layoutResult_ = ContextMenuLayoutArbiter::computeLayout(input);
        menuFrame_ = layoutResult_.menuFrame;
        anchor_ = layoutResult_.menuAnchorPoint.x;
        verticalAnchor_ = layoutResult_.menuAnchorPoint.y;
        hangsDown_ = layoutResult_.hangsDown;
        if (layoutResult_.alignedCenter) {
            source_.alignment = MenuAlignment::Center;
        } else {
            source_.alignment =
                layoutResult_.alignedLeading ? MenuAlignment::Leading : MenuAlignment::Trailing;
        }
        if (source_.arrowEdge) {
            placeBesideArrow(content);
        }
        previewFrame_ = layoutResult_.previewFrame;
        previewCenter_ = rectCenter(layoutResult_.previewFrame);
        previewScale_ = layoutResult_.previewScale;
        if (previewPlatter_ && source_.expandedPreview && !expandedPreviewInstalled_) {
            expandedPreviewInstalled_ = true;
            previewPlatter_->setExpandedPreview(source_.expandedPreview, layoutResult_.previewBoundsSize);
        }
        resolveGlass();
        return;
    }
    // The layout arbiter places the menu against the group as presented when the menu was requested, flex
    // included; that rect never changes afterwards.
    const auto &group =
        source_.presentedGroupRect.size.width > 0 ? source_.presentedGroupRect : source_.groupRect;
    hangsDown_ = rectCenter(group).y <= size.height / 2;
    list->setReversed(!hangsDown_ && source_.prioritizesFirstElements);
    double y = hangsDown_ ? group.origin.y : group.origin.y + group.size.height - menuSize.height;
    const double offset = rectCenter(source_.itemRect).x - size.width / 2;
    const double deadZone = std::max(size.width * 0.05, 2.0);
    double x = group.origin.x + (group.size.width - menuSize.width) / 2;
    if (offset > deadZone) {
        source_.alignment = source_.rightToLeft ? MenuAlignment::Leading : MenuAlignment::Trailing;
        x = group.origin.x + group.size.width - menuSize.width - source_.backButtonOffset;
        anchor_ = 1;
    } else if (offset < -deadZone) {
        source_.alignment = source_.rightToLeft ? MenuAlignment::Trailing : MenuAlignment::Leading;
        x = group.origin.x + source_.backButtonOffset;
        anchor_ = 0;
    } else {
        source_.alignment = MenuAlignment::Center;
        anchor_ = 0.5;
    }
    x = std::clamp(
        x,
        content.origin.x,
        std::max(content.origin.x, content.origin.x + content.size.width - menuSize.width)
    );
    y = std::clamp(
        y,
        content.origin.y,
        std::max(content.origin.y, content.origin.y + content.size.height - menuSize.height)
    );
    menuFrame_ = {x, y, menuSize.width, menuSize.height};
    resolveGlass();
}

void ContextMenuView::placeBesideArrow(const lightmorph::Rect &content) {
    // Measured on macOS 27: how far the arrow is from the start of the menu.
    constexpr double inset = 27;
    const auto tip = *source_.attachmentPoint;
    const auto size = menuFrame_.size;
    const bool isBelow = source_.arrowEdge == ScreenEdge::Bottom;
    lightmorph::Point origin{tip.x - inset, tip.y - inset};
    if (isBelow) {
        origin.y = tip.y - dock::panelArrow.length - size.height;
    } else {
        origin.x = source_.arrowEdge == ScreenEdge::Left ? tip.x + dock::panelArrow.length
                                                         : tip.x - dock::panelArrow.length - size.width;
    }
    const auto within = [](double value, double start, double length, double taken) {
        return std::clamp(value, start, std::max(start, start + length - taken));
    };
    // On whole points, for its text.
    menuFrame_.origin = {
        std::round(within(origin.x, content.origin.x, content.size.width, size.width)),
        std::round(within(origin.y, content.origin.y, content.size.height, size.height))
    };
    layoutResult_.menuFrame = menuFrame_;
    anchor_ = size.width > 0 ? std::clamp((tip.x - menuFrame_.origin.x) / size.width, 0.0, 1.0) : 0;
    verticalAnchor_ = size.height > 0 ? std::clamp((tip.y - menuFrame_.origin.y) / size.height, 0.0, 1.0) : 1;
    layoutResult_.menuAnchorPoint = {anchor_, verticalAnchor_};
    hangsDown_ = !isBelow;
}

void ContextMenuView::resolveGlass() {
    menuGlass_ = glass::ViewGlass::contextMenu().resolve(menuFrame_.size, traitCollection());
    if (source_.arrowEdge && traitCollection().userInterfaceStyle == UserInterfaceStyle::Dark) {
        // Measured on macOS 27: a line almost black goes around it.
        menuGlass_.ringShadowWidth = 1;
        menuGlass_.ringShadowBlurRadius = 0;
        menuGlass_.ringShadowOffset = 0;
        menuGlass_.ringShadowOpacity = 0.85;
    }
}

void ContextMenuView::traitCollectionDidChange(const TraitCollection &previous) {
    View::traitCollectionDidChange(previous);
    if (glass_ && glass_->window() && previous.hasDifferentColorAppearance(traitCollection())) {
        refreshGlassMaterials();
    }
    if (previous.preferredContentSizeCategory != traitCollection().preferredContentSizeCategory) {
        setNeedsLayout();
        setNeedsAnimationUpdate();
    }
}

void ContextMenuView::refreshGlassMaterials() {
    resolveGlass();
    glass_->setResolvedGlass(menuGlass_);
    morph_.updateGlass(menuGlass_, traitCollection());
    for (size_t index = 1; index < lists_.size(); ++index) {
        updateSubmenuGlass(lists_[index]);
    }
}

void ContextMenuView::startMorph(bool expanding) {
    morph_.start(
        {contentHost_,
         menuView_,
         menuFrame_,
         bounds().size,
         metricsFor(traitCollection()).cornerRadius,
         hangsDown_},
        expanding
    );
}

ContextMenuView::ContextMenuItemLayout ContextMenuView::presentedMenuLayout() const {
    const auto size = bounds().size;
    const auto item = rectCenter(source_.itemRect);
    const lightmorph::Point attachment{
        std::clamp(item.x, menuFrame_.origin.x, menuFrame_.origin.x + menuFrame_.size.width),
        std::clamp(item.y, menuFrame_.origin.y, menuFrame_.origin.y + menuFrame_.size.height)
    };
    ContextMenuItemLayout layout;
    if (usesBasicMorph()) {
        layout.bounds = {0, 0, menuFrame_.size.width, menuFrame_.size.height};
        layout.anchorPoint = {anchor_, verticalAnchor_};
        layout.center = {
            menuFrame_.origin.x + anchor_ * menuFrame_.size.width,
            menuFrame_.origin.y + verticalAnchor_ * menuFrame_.size.height
        };
        return layout;
    }
    layout.bounds = {0, 0, size.width, size.height};
    layout.anchorPoint = {
        size.width > 0 ? attachment.x / size.width : 0.5, size.height > 0 ? attachment.y / size.height : 0.5
    };
    layout.center = attachment;
    return layout;
}

ContextMenuView::ContextMenuItemLayout ContextMenuView::dismissedMenuLayout() const {
    auto layout = presentedMenuLayout();
    const bool still = traitCollection().accessibilityReduceMotion;
    if (usesBasicMorph()) {
        if (!still) {
            layout.bounds.size.height = std::min(layout.bounds.size.height, 110.0);
        }
        if (previewPlatter_) {
            const auto preview =
                previewPlatter_
                    ->currentSourceFrameInView(
                        std::const_pointer_cast<ContextMenuView>(
                            std::static_pointer_cast<const ContextMenuView>(shared_from_this())
                        )
                    )
                    .value_or(source_.groupRect);
            layout.center.x =
                std::clamp(layout.center.x, preview.origin.x, preview.origin.x + preview.size.width);
            layout.center.y =
                std::clamp(layout.center.y, preview.origin.y, preview.origin.y + preview.size.height);
        }
    }
    if (!still) {
        layout.transform = scaleTransform(dismissedScale);
    }
    layout.alpha = 0;
    return layout;
}

std::shared_ptr<glass::GlassGroupView> ContextMenuView::morphGlassView() const {
    return morph_.glassView();
}

void ContextMenuView::retargetDismissingMenuToPreview() {
    if (!dismissing_ || !morph_.isRunning()) {
        return;
    }
    const auto views = morph_.context()->reparentingViews();
    animateUsingSpringBehavior({1.0, 0.2}, false, [&] {
        for (const auto &view : views) {
            view->setAlpha(0);
        }
    });
}

void ContextMenuView::openUnderSource() {
    // The compact layout leaves 2 points to a side of its point.
    constexpr lightmorph::Point spacing{-2, 13};
    const auto rect = source_.itemRect;
    source_.attachmentPoint = {
        source_.rightToLeft ? rect.origin.x + rect.size.width - spacing.x : rect.origin.x + spacing.x,
        rect.origin.y + rect.size.height + spacing.y
    };
    source_.groupContent.reset();
    source_.itemContent.reset();
    source_.groupGlass = nullptr;
    source_.setGlassHidden = nullptr;
    source_.resolveLayout = nullptr;
}

void ContextMenuView::present(bool animated) {
    // On a television what opens a menu stays in place.
    if (traitCollection().userInterfaceIdiom == UserInterfaceIdiom::TV && !usesBasicMorph()) {
        openUnderSource();
    }
    buildHierarchy();
    setFrame(superview() ? superview()->bounds() : bounds());
    computeMenuFrame();
    glassTintSubscription_ =
        GlobalState::shared().observeGlassTintAmount([this] { refreshGlassMaterials(); });
    elapsed_ = 0;
    timestamp_ = -1;
    presented_ = !animated;
    morph_.hideSource();
    // Apply the presented menu layout immediately without animation before starting the morph.
    View::performWithoutAnimation([&] { contextMenuItemLayoutApply(presentedMenuLayout(), *menuView_); });
    if (usesBasicMorph()) {
        previewTransition_.snap(animated ? 0 : 1);
        previewTransition_.setTarget(1);
        if (previewPlatter_) {
            const auto &handoff = source_.handedOffPlatterState;
            previewScaleChannel_.snap(animated && hasPreviewContent_ ? handoff.scale : previewScale_);
            previewScaleChannel_.setVelocity(animated && hasPreviewContent_ ? handoff.scaleVelocity : 0);
            previewScaleChannel_.setTarget(previewScale_);
            previewShadowChannel_.snap(
                animated && hasPreviewContent_
                    ? handoff.shadowOpacity
                    : (hasPreviewContent_ ? MorphingPlatterView::shadowMaxOpacity : 0.0)
            );
            previewShadowChannel_.setVelocity(animated && hasPreviewContent_ ? handoff.shadowVelocity : 0);
            previewShadowChannel_.setTarget(hasPreviewContent_ ? MorphingPlatterView::shadowMaxOpacity : 0.0);
            previewRadiusChannel_.snap(
                animated && hasPreviewContent_ ? handoff.radiusProgress : (hasPreviewContent_ ? 1.0 : 0.0)
            );
            previewRadiusChannel_.setVelocity(animated && hasPreviewContent_ ? handoff.radiusVelocity : 0);
            previewRadiusChannel_.setTarget(hasPreviewContent_ ? 1.0 : 0.0);
        }
        if (flocker_) {
            flocker_->flock(animated);
        }
        updatePreviewTransition();
    } else if (animated) {
        startMorph(true);
    }
    becomeFirstResponder();
    setNeedsLayout();
    setNeedsAnimationUpdate();
    // Once the transition has prepared its views (Morphglass: laid out the menu), the presentation's
    // customViewForTouchContinuation, when it is in a window, takes the touches still down.
    if (const auto window = this->window()) {
        layoutIfNeeded();
        highlightFirstElement();
        window->performTouchContinuation(shared_from_this());
        if (const auto dispatcher = EventDispatcher::eventDispatcherForView(*this)) {
            dispatcher->runTouchContinuationActions();
        }
        if (panController_) {
            panController_->setWaitingForInitialTouchEnd(handoff_->hasActiveEvents());
        }
    }
}

void ContextMenuView::dismiss(DismissalReason, bool animated, std::function<void()> alongside) {
    if (dismissing_) {
        if (!animated && usesBasicMorph()) {
            finishDismissal();
        }
        if (alongside) {
            alongside();
            retargetDismissalToSourceLayout();
        }
        return;
    }
    dismissing_ = true;
    setAccessibilityElementsHidden(true);
    if (willDismiss_) {
        const auto handler = willDismiss_;
        handler();
    }
    autoNavigateAt_ = -1;
    unhighlightAt_ = -1;
    highlight(nullptr, false);
    // DismissalTransitionWillBegin unhighlights every list at once: a chosen row's highlight disappears
    // without a fade.
    for (auto &level : lists_) {
        level.list->clearHighlightImmediately();
    }
    resignFirstResponder();
    if (const auto returnFocus = std::exchange(returnsFocus_, {})) {
        returnFocus();
    }
    setUserInteractionEnabled(false);
    // The dismissal morph takes the content through a portal of its layer; the flex, its
    // transform and its glow end with the menu.
    for (auto &level : lists_) {
        if (level.flex) {
            level.host->removeInteraction(level.flex);
            level.flex.reset();
        }
    }
    morph_.endSourceHiding();
    if (panController_) {
        panController_->prepareForDismissal();
    }
    if (usesBasicMorph()) {
        previewTransition_.setTarget(0);
        if (pendingDismissVelocity_ > 0) {
            const double normalizedVelocity = std::clamp(pendingDismissVelocity_ / 300.0, 0.5, 10.0);
            previewTransition_.setVelocity(std::min(previewTransition_.velocity(), -normalizedVelocity));
            pendingDismissVelocity_ = 0;
        }
        if (previewPlatter_) {
            previewScaleChannel_.setTarget(1.0);
            previewShadowChannel_.setTarget(0.0);
            previewRadiusChannel_.setTarget(0.0);
        }
        if (flocker_) {
            flocker_->unflock(animated);
        }
    } else if (animated) {
        for (size_t index = 1; index < lists_.size(); ++index) {
            lists_[index].opacity.setTarget(0);
        }
        morph_.updateSourceLayout();
        startMorph(false);
        morph_.animateReturn([&] { contextMenuItemLayoutApply(dismissedMenuLayout(), *menuView_); });
    }
    if (alongside) {
        alongside();
        if (animated) {
            retargetDismissalToSourceLayout();
        }
    }
    if (!animated) {
        finishDismissal();
        return;
    }
    setNeedsLayout();
    setNeedsAnimationUpdate();
}

void ContextMenuView::retargetDismissalToSourceLayout() {
    if (!dismissing_ || dismissed_ || !morph_.isRunning()) {
        return;
    }
    // What the action changed may have moved the source, and the views that it is in, only in part.
    if (const auto window = this->window()) {
        window->layoutIfNeeded();
    }
    if (morph_.updateSourceLayout()) {
        startMorph(false);
        setNeedsLayout();
    }
}

void ContextMenuView::collapseSubmenusImmediately() {
    autoNavigateAt_ = -1;
    unhighlightAt_ = -1;
    unselectableElement_.reset();
    while (lists_.size() > 1) {
        lists_.back().glass->removeFromSuperview();
        lists_.back().host->removeFromSuperview();
        lists_.pop_back();
    }
    if (!lists_.empty()) {
        auto &root = lists_.front();
        root.scale.snap(1);
        root.opacity.snap(1);
        root.list->setConcealedElement(nullptr);
        root.list->setEmphasized(true);
        root.list->setUserInteractionEnabled(true);
        root.list->setContentAlpha(1);
    }
}

void ContextMenuView::replaceMenu(std::shared_ptr<Menu> menu) {
    if (!menu || dismissing_ || dismissed_) {
        return;
    }
    menu_ = std::move(menu);
    if (lists_.empty()) {
        return;
    }
    // As in UIKit, the submenus that are open are replaced too. If one is gone, or going, they all close.
    std::vector menus{menu_};
    for (size_t index = 1; index < lists_.size() && menus.back(); ++index) {
        const auto &level = lists_[index];
        menus.push_back(level.closing ? nullptr : submenuOf(*menus.back(), level.list->menu()->identifier()));
    }
    if (!menus.back()) {
        collapseSubmenusImmediately();
        menus.resize(1);
    }
    for (size_t index = 0; index < menus.size(); ++index) {
        lists_[index].list->setMenu(menus[index]);
        if (index > 0) {
            lists_[index - 1].list->setConcealedElement(menus[index]);
        }
    }
    setNeedsLayout();
    layoutIfNeeded();
    for (size_t index = 1; index < lists_.size(); ++index) {
        auto &level = lists_[index];
        auto &rest = level.restRect;
        const double room = bounds().size.height - rest.origin.y - minimumContainerInset;
        rest.origin.x = menuFrame_.origin.x;
        rest.size.width = menuFrame_.size.width;
        rest.size.height = level.list->heightThatFits({rest.size.width, room});
        level.frame[0].setTarget(rest.origin.x);
        level.frame[2].setTarget(rest.size.width);
        level.frame[3].setTarget(rest.size.height);
    }
    setNeedsAnimationUpdate();
}

bool ContextMenuView::resumePresentation(std::shared_ptr<Menu> menu) {
    if (!dismissing_ || dismissed_ || (!morph_.isRunning() && !usesBasicMorph())) {
        return false;
    }
    if (menu) {
        menu_ = std::move(menu);
    }
    dismissing_ = false;
    setAccessibilityElementsHidden(false);
    setUserInteractionEnabled(true);
    collapseSubmenusImmediately();
    lists_.front().list->setMenu(menu_);
    for (auto &level : lists_) {
        if (!level.flex) {
            installFlex(level);
        }
    }
    if (usesBasicMorph()) {
        computeMenuFrame();
        previewTransition_.setTarget(1);
        if (previewPlatter_) {
            previewScaleChannel_.setTarget(previewScale_);
            previewShadowChannel_.setTarget(hasPreviewContent_ ? MorphingPlatterView::shadowMaxOpacity : 0.0);
            previewRadiusChannel_.setTarget(hasPreviewContent_ ? 1.0 : 0.0);
        }
        if (flocker_) {
            flocker_->flock(true);
        }
        if (panController_) {
            panController_->setEnabled(true);
        }
        updatePreviewTransition();
    } else {
        morph_.updateSourceLayout();
        source_.presentedGroupRect = source_.groupRect;
        computeMenuFrame();
        morph_.hideSource();
        View::performWithoutAnimation([&] { contextMenuItemLayoutApply(presentedMenuLayout(), *menuView_); });
        startMorph(true);
    }
    becomeFirstResponder();
    setNeedsLayout();
    setNeedsAnimationUpdate();
    if (const auto window = this->window()) {
        layoutIfNeeded();
        window->performTouchContinuation(shared_from_this());
        if (const auto dispatcher = EventDispatcher::eventDispatcherForView(*this)) {
            dispatcher->runTouchContinuationActions();
        }
        if (panController_) {
            panController_->setWaitingForInitialTouchEnd(handoff_->hasActiveEvents());
        }
    }
    return true;
}

void ContextMenuView::finishDismissal() {
    if (dismissed_) {
        return;
    }
    dismissed_ = true;
    glassTintSubscription_ = {};
    if (panController_) {
        panController_->detach();
        panController_.reset();
    }
    if (flocker_) {
        flocker_->tearDown();
        flocker_.reset();
    }
    if (previewPlatter_) {
        previewPlatter_->tearDown();
        previewPlatter_.reset();
    }
    morph_.finish();
    const auto lifetime = shared_from_this();
    removeFromSuperview();
    if (auto handler = std::move(didDismiss_)) {
        handler();
    }
}

void ContextMenuView::layoutSubviews() {
    if (lists_.empty()) {
        return;
    }
    if (auto parent = superview()) {
        if (bounds().size != parent->bounds().size) {
            setFrame(parent->bounds());
        }
    }
    const auto previous = menuFrame_;
    computeMenuFrame();
    if (previous.size != menuFrame_.size && lists_.size() > 1) {
        for (size_t index = 1; index < lists_.size(); ++index) {
            lists_[index].frame[0].snap(menuFrame_.origin.x);
            lists_[index].frame[2].snap(menuFrame_.size.width);
        }
    }
    if (morph_.isRunning() && previous != menuFrame_) {
        startMorph(!dismissing_);
    }
    morph_.setWindowSize(bounds().size);
    if (usesBasicMorph()) {
        if (previewPlatter_) {
            previewScaleChannel_.setTarget(dismissing_ ? 1.0 : previewScale_);
        }
        updatePreviewTransition();
    } else if (!dismissing_) {
        contextMenuItemLayoutApply(presentedMenuLayout(), *menuView_);
    }
    updateGlass();
    updateSubmenus();
}

void ContextMenuView::updatePreviewTransition() {
    const auto t = previewTransition_.value();
    const auto panState = panController_ ? panController_->visualState() : PanVisualState{};
    const auto start = dismissedMenuLayout();
    auto layout = presentedMenuLayout();
    const double collapse = panState.menuCollapseProgress;
    const double menuVisibility = std::clamp(t, 0.0, 1.0) * (1.0 - collapse);
    layout.bounds.size.height =
        std::max(1.0, std::lerp(start.bounds.size.height, layout.bounds.size.height, t));
    layout.center = {
        std::lerp(start.center.x, layout.center.x, t) + panState.platterOffset.x,
        std::lerp(start.center.y, layout.center.y, t) + panState.platterOffset.y
    };
    const double baseScale = std::max(0.01, std::lerp(start.transform.m11, 1.0, t));
    const double collapsedScale = std::lerp(1.0, dismissedScale, collapse);
    layout.transform = scaleTransform(std::max(0.01, baseScale * collapsedScale));
    layout.alpha = std::clamp(menuVisibility, 0.0, 1.0);
    contextMenuItemLayoutApply(layout, *menuView_);
    if (dimmingView_) {
        dimmingView_->setAlpha(std::clamp(t * (1.0 - 0.35 * collapse), 0.0, 1.0));
    }
    if (previewPlatter_) {
        const auto self = std::static_pointer_cast<ContextMenuView>(shared_from_this());
        const auto liveSourceRect =
            previewPlatter_->currentSourceFrameInView(self).value_or(source_.groupRect);
        const auto origin = rectCenter(liveSourceRect);
        const lightmorph::Point platterCenter{
            std::lerp(origin.x, previewCenter_.x, t) + panState.platterOffset.x,
            std::lerp(origin.y, previewCenter_.y, t) + panState.platterOffset.y
        };
        const double platterScale =
            std::max(0.01, previewScaleChannel_.value() * panState.platterScaleMultiplier);
        if (previewPlatter_->hasExpandedPreview()) {
            const auto collapsedSize = previewPlatter_->collapsedSize();
            const auto expandedSize = layoutResult_.previewBoundsSize;
            const lightmorph::Size morphedSize{
                std::max(1.0, std::lerp(collapsedSize.width, expandedSize.width, t)),
                std::max(1.0, std::lerp(collapsedSize.height, expandedSize.height, t))
            };
            previewPlatter_->setBounds({0, 0, morphedSize.width, morphedSize.height});
            previewPlatter_->setCenter(platterCenter);
            previewPlatter_->setTransform(scaleTransform(platterScale));
            previewPlatter_->setPresentationAppearance(
                previewShadowChannel_.value(), previewRadiusChannel_.value(), t
            );
        } else {
            previewPlatter_->setBounds(
                {0, 0, layoutResult_.previewBoundsSize.width, layoutResult_.previewBoundsSize.height}
            );
            previewPlatter_->setCenter(platterCenter);
            previewPlatter_->setTransform(scaleTransform(platterScale));
            previewPlatter_->setPresentationAppearance(
                previewShadowChannel_.value(), previewRadiusChannel_.value(), 0.0
            );
        }
        if (flocker_) {
            const auto platterBounds = previewPlatter_->bounds().size;
            flocker_->updateFlockLocation(
                platterCenter,
                {platterBounds.width * platterScale, platterBounds.height * platterScale},
                platterScale
            );
        }
    }
}

void ContextMenuView::updateGlass() {
    if (lists_.empty() || menuFrame_.size.width <= 0) {
        return;
    }
    const auto &root = lists_.front();
    // The resting content, scaled about its attachment corner while a submenu covers it.
    const double levelScale = root.scale.value();
    const bool basicMorph = usesBasicMorph();
    const double displayedHeight =
        basicMorph ? std::max(1.0, menuView_->bounds().size.height) : menuFrame_.size.height;
    const double displayedRadius = std::min(
        metricsFor(traitCollection()).cornerRadius, std::min(menuFrame_.size.width, displayedHeight) / 2
    );
    const lightmorph::Point corner{
        menuFrame_.origin.x + menuFrame_.size.width * anchor_, menuFrame_.origin.y
    };
    const auto origin = basicMorph ? menuFrame_.origin : lightmorph::Point{};
    contentHost_->setBounds({0, 0, menuFrame_.size.width, displayedHeight});
    contentHost_->setCenter(
        {corner.x - origin.x + (menuFrame_.origin.x + menuFrame_.size.width / 2 - corner.x) * levelScale,
         corner.y - origin.y + (menuFrame_.origin.y + displayedHeight / 2 - corner.y) * levelScale}
    );
    contentHost_->setTransform(scaleTransform(levelScale));
    contentClip_->setFrame({0, 0, menuFrame_.size.width, displayedHeight});
    std::static_pointer_cast<ClipView>(contentClip_)->setCornerRadius(displayedRadius);
    // Clip the flex glow to the host's rounded corners so it matches the glass shape.
    contentHost_->layer()->setCornerRadius(displayedRadius);
    const double listOffsetY =
        basicMorph ? -verticalAnchor_ * (menuFrame_.size.height - displayedHeight) : 0.0;
    root.list->setFrame({0, listOffsetY, menuFrame_.size.width, menuFrame_.size.height});
    glass_->setFrame(menuView_->bounds());
    const bool morphing = morph_.isRunning();
    glass_->setHidden(morph_.replacesGlass());
    if (root.flex && root.flex->isGlowEnabled() == morphing) {
        // The glow blends with what is behind the menu, so the morph's shape cannot hold it.
        root.flex->setGlowEnabled(!morphing);
    }
    morph_.updateGlass(menuGlass_, traitCollection());
    // The glass matches the content under its level scale and flex.
    glass_->setGaussianRadius(0);
    std::vector<glass::GlassShape> shapes{
        {presentedFrame(*contentHost_), displayedRadius * presentedScale(*contentHost_)}
    };
    if (source_.arrowEdge) {
        const auto tip = *source_.attachmentPoint;
        shapes.push_back(
            dock::arrowShape(
                dock::panelArrow,
                *source_.arrowEdge,
                {tip.x - menuFrame_.origin.x, tip.y - menuFrame_.origin.y}
            )
        );
        glass_->setSmoothness(dock::panelArrow.joint);
    }
    glass_->setShapes(std::move(shapes));
    glass_->setResolvedGlass(menuGlass_);
}

bool ContextMenuView::advanceAnimations(double timestamp) {
    const double delta = timestamp_ < 0 ? 0 : std::clamp(timestamp - timestamp_, 0.0, 0.1);
    timestamp_ = timestamp;
    elapsed_ += delta;
    bool pending = false;
    if (usesBasicMorph()) {
        const auto &parameters = dismissing_ ? SourceMorph::dismissalSpring : SourceMorph::presentationSpring;
        const bool still = traitCollection().accessibilityReduceMotion;
        const auto spring = Spring::fromResponse(parameters.response, still ? 1 : parameters.dampingRatio);
        pending |= previewTransition_.advance(delta, spring, SpringTolerance::standard());
        if (previewPlatter_) {
            pending |= previewScaleChannel_.advance(delta, spring, SpringTolerance::standard());
            pending |= previewShadowChannel_.advance(delta, spring, SpringTolerance::standard());
            pending |= previewRadiusChannel_.advance(delta, spring, SpringTolerance::standard());
        }
        if (panController_) {
            pending |= panController_->advance(delta);
        }
        if (flocker_) {
            pending |= flocker_->advance(delta);
        }
        updatePreviewTransition();
        presented_ = !dismissing_ && !pending;
    }
    pending |= morph_.advance(delta);
    for (size_t index = 0; index < lists_.size(); ++index) {
        auto &level = lists_[index];
        const bool covered = index + 1 < lists_.size() && !lists_[index + 1].closing;
        level.scale.setTarget(covered ? parentScale : 1);
        pending |= level.scale.advance(
            delta, covered ? submenuSpring : submenuReturnSpring, SpringTolerance::standard()
        );
        if (index > 0) {
            for (auto &value : level.frame) {
                pending |= value.advance(
                    delta, level.closing ? submenuReturnSpring : submenuSpring, SpringTolerance::standard()
                );
            }
            pending |= level.opacity.advance(
                delta, level.closing ? submenuReturnSpring : submenuSpring, SpringTolerance::standard()
            );
            level.title.setTarget(level.closing ? 0 : 1);
            pending |= level.title.advance(
                delta,
                level.closing ? submenuTitleReturnSpring : submenuTitleSpring,
                SpringTolerance::standard()
            );
        }
    }
    while (lists_.size() > 1 && lists_.back().closing && lists_.back().frame[3].isSettled({0.5, 5.0}) &&
           lists_.back().opacity.isSettled({0.01, 0.1})) {
        lists_.back().glass->removeFromSuperview();
        lists_.back().host->removeFromSuperview();
        lists_.pop_back();
        lists_.back().list->setConcealedElement(nullptr);
        lists_.back().list->setEmphasized(true);
        lists_.back().list->setUserInteractionEnabled(true);
    }
    if (unhighlightAt_ >= 0) {
        pending = true;
        if (elapsed_ >= unhighlightAt_) {
            unhighlightAt_ = -1;
            highlight(nullptr, false);
        }
    }
    if (autoNavigateAt_ >= 0) {
        pending = true;
        if (elapsed_ >= autoNavigateAt_) {
            autoNavigateAt_ = -1;
            // Select the hovered submenu when the auto-navigation timer fires, then mark it unselectable
            // in the newly shown list (the submenu's title row after opening, or the parent's row after
            // returning).
            const auto menu = autoNavigateMenu_.lock();
            if (menu && currentListView() && currentListView()->highlightedElement() == menu) {
                selectElement(menu);
                unselectableElement_ = menu;
            }
        }
    }
    if (morph_.isRunning() && !dismissing_ && !morph_.isMoving()) {
        // Remove the morph views once presentation settles, then flash the scroll indicator if scrollable.
        morph_.rest();
        presented_ = true;
        lists_.front().list->flashScrollIndicators();
    }
    updateGlass();
    updateSubmenus();
    if (dismissing_ && !pending) {
        finishDismissal();
        return false;
    }
    if (!pending) {
        timestamp_ = -1;
    }
    return pending;
}

lightmorph::Rect ContextMenuView::displayedFrame(const Level &level) {
    return {
        level.frame[0].value(),
        level.frame[1].value(),
        std::max(0.0, level.frame[2].value()),
        std::max(0.0, level.frame[3].value())
    };
}

void ContextMenuView::updateSubmenuGlass(const Level &level) {
    level.glass->setResolvedGlass(
        glass::ViewGlass::contextMenu().resolve(displayedFrame(level).size, traitCollection())
    );
}

void ContextMenuView::updateSubmenus() {
    for (size_t index = 1; index < lists_.size(); ++index) {
        auto &level = lists_[index];
        const auto frame = displayedFrame(level);
        const double opacity = std::clamp(level.opacity.value(), 0.0, 1.0);
        const double radius = std::min(
            metricsFor(traitCollection()).cornerRadius, std::min(frame.size.width, frame.size.height) / 2
        );
        level.host->setBounds({0, 0, frame.size.width, frame.size.height});
        const auto origin = usesBasicMorph() ? menuFrame_.origin : lightmorph::Point{};
        level.host->setCenter(
            {frame.origin.x - origin.x + frame.size.width / 2,
             frame.origin.y - origin.y + frame.size.height / 2}
        );
        level.glass->setFrame(menuView_->bounds());
        level.glass->setShapes({{presentedFrame(*level.host), radius * presentedScale(*level.host)}});
        updateSubmenuGlass(level);
        level.glass->setAlpha(opacity);
        std::static_pointer_cast<ClipView>(level.clip)->setCornerRadius(radius);
        level.host->layer()->setCornerRadius(radius);
        level.clip->setFrame({0, 0, frame.size.width, frame.size.height});
        // Expand from the parent's row: keep the menu's horizontal position, start the title centered on
        // the parent row, and settle it at the top of the list.
        const double span = level.restRect.size.height - level.rowRect.size.height;
        const double expansion =
            span > 0 ? std::clamp((frame.size.height - level.rowRect.size.height) / span, 0.0, 1.0) : 1;
        const auto size = level.list->preferredSize(menuFrame_.size.width);
        level.list->setFrame(
            {level.restRect.origin.x - frame.origin.x,
             -metricsFor(traitCollection()).edgeInset * (1 - expansion),
             menuFrame_.size.width,
             std::min(size.height, level.restRect.size.height)}
        );
        level.list->setTitleExpansion(level.title.value(), level.closing);
    }
    for (auto &level : lists_) {
        const double covered = std::clamp((1 - level.scale.value()) / (1 - parentScale), 0.0, 1.0);
        level.list->setContentAlpha(1 - 0.5 * covered);
    }
}

void ContextMenuView::pushSubmenu(const std::shared_ptr<Menu> &menu) {
    autoNavigateAt_ = -1;
    auto &parent = lists_.back();
    const auto row = parent.list->rectForElement(*menu);
    if (!row) {
        return;
    }
    Level level;
    level.list = std::make_shared<ListView>(menu, true, source_.rightToLeft);
    // The title expands from the parent's row, with that row's margins and image column.
    if (const auto leading = parent.list->rowLeading(*menu)) {
        level.list->setExpansionSource(*leading);
    }
    level.glass = std::make_shared<glass::GlassGroupView>();
    level.host = std::make_shared<View>();
    level.host->layer()->setName("ContextMenuSubmenuContent");
    level.host->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
    level.clip = std::make_shared<ClipView>();
    level.clip->setClipsToBounds(true);
    level.host->addSubview(level.clip);
    level.clip->addSubview(level.list);
    level.list->setDeferredElementHandler(relayout());
    menuView_->addSubview(level.glass);
    menuView_->addSubview(level.host);
    installFlex(level);
    // Row rectangles are in the parent list; convert through its host and scale.
    const auto origin = parent.list->convertPointToView({row->origin.x, row->origin.y}, shared_from_this());
    const double parentLevelScale = parent.scale.value();
    lightmorph::Rect start{
        (origin ? origin->x : menuFrame_.origin.x) + metricsFor(traitCollection()).highlightInset,
        origin ? origin->y : menuFrame_.origin.y,
        (row->size.width - 2 * metricsFor(traitCollection()).highlightInset) * parentLevelScale,
        row->size.height * parentLevelScale
    };
    // The submenu keeps the menu's width and puts its title row where the
    // shrunken parent row ends up; its top section inset sits above the row.
    const double anchorY = menuFrame_.origin.y;
    const double rowTop = anchorY + (start.origin.y - anchorY) * parentScale / parentLevelScale;
    const double top = std::max(minimumContainerInset, rowTop - metricsFor(traitCollection()).edgeInset);
    const double height = level.list->heightThatFits(
        {menuFrame_.size.width, bounds().size.height - top - minimumContainerInset}
    );
    const std::array<double, 4> starts{start.origin.x, start.origin.y, start.size.width, start.size.height};
    const std::array<double, 4> targets{menuFrame_.origin.x, top, menuFrame_.size.width, height};
    for (size_t index = 0; index < 4; ++index) {
        level.frame[index].snap(starts[index]);
        level.frame[index].setTarget(targets[index]);
    }
    level.rowRect = start;
    level.restRect = {targets[0], targets[1], targets[2], targets[3]};
    level.opacity.snap(0);
    level.opacity.setTarget(1);
    level.scale.snap(1);
    parent.list->setHighlightedElement(nullptr);
    parent.list->setConcealedElement(menu);
    parent.list->setEmphasized(false);
    parent.list->setUserInteractionEnabled(false);
    lists_.push_back(std::move(level));
    updateSubmenus();
    setNeedsAnimationUpdate();
    continueTouchesIntoMenuViewIfSelecting();
    highlightFirstElement();
}

void ContextMenuView::highlightFirstElement() {
    if (traitCollection().userInterfaceIdiom != UserInterfaceIdiom::TV) {
        return;
    }
    // The first of a submenu is its title.
    const auto elements = currentListView()->highlightableElements();
    if (const size_t first = lists_.size() > 1 ? 1 : 0; first < elements.size()) {
        highlight(elements[first], false);
    }
}

void ContextMenuView::continueTouchesIntoMenuViewIfSelecting() {
    if (!selection_->isActive()) {
        return;
    }
    if (const auto window = this->window()) {
        window->performTouchContinuation(menuView_);
    }
}

void ContextMenuView::popSubmenu() {
    if (lists_.size() < 2 || lists_.back().closing) {
        return;
    }
    autoNavigateAt_ = -1;
    auto &level = lists_.back();
    auto &parent = lists_[lists_.size() - 2];
    level.closing = true;
    level.list->setUserInteractionEnabled(false);
    level.list->setHighlightedElement(nullptr);
    if (const auto row = parent.list->rectForElement(*level.list->menu())) {
        const auto origin =
            parent.list->convertPointToView({row->origin.x, row->origin.y}, shared_from_this());
        if (origin) {
            level.frame[0].setTarget(origin->x + metricsFor(traitCollection()).highlightInset);
            level.frame[1].setTarget(
                menuFrame_.origin.y + (origin->y - menuFrame_.origin.y) / parent.scale.value()
            );
            level.frame[2].setTarget(row->size.width - 2 * metricsFor(traitCollection()).highlightInset);
            level.frame[3].setTarget(row->size.height);
            level.rowRect = {
                level.frame[0].target(),
                level.frame[1].target(),
                level.frame[2].target(),
                level.frame[3].target()
            };
        }
    }
    level.opacity.setTarget(0);
    parent.list->setEmphasized(true);
    if (traitCollection().userInterfaceIdiom == UserInterfaceIdiom::TV) {
        parent.list->setHighlightedElement(level.list->menu());
    }
    setNeedsAnimationUpdate();
    continueTouchesIntoMenuViewIfSelecting();
}

void ContextMenuView::selectElement(const std::shared_ptr<MenuElement> &element) {
    if (!element || dismissing_ || !element->canBeHighlighted()) {
        return;
    }
    autoNavigateAt_ = -1;
    if (lists_.size() > 1 && element == lists_.back().list->menu()) {
        popSubmenu();
        return;
    }
    if (auto menu = std::dynamic_pointer_cast<Menu>(element)) {
        pushSubmenu(menu);
        return;
    }
    auto action = std::dynamic_pointer_cast<Action>(element);
    if (!action) {
        return;
    }
    const auto sender = std::dynamic_pointer_cast<Responder>(source_.sender.lock());
    if (action->keepsMenuPresented()) {
        action->performWithSender(sender);
        for (const auto &level : lists_) {
            level.list->reloadData();
        }
        highlight(action, false);
        unhighlightAt_ = elapsed_ + unhighlightDelay;
        setNeedsLayout();
        setNeedsAnimationUpdate();
        return;
    }
    const auto weak = std::weak_ptr(action);
    dismiss(DismissalReason::Selection, true, [weak, sender] {
        if (auto current = weak.lock()) {
            current->performWithSender(sender);
        }
    });
}

std::shared_ptr<MenuElement> ContextMenuView::elementAt(lightmorph::Point point) const {
    if (lists_.empty()) {
        return nullptr;
    }
    const auto &level = lists_.back();
    if (level.closing) {
        return nullptr;
    }
    const auto self = std::const_pointer_cast<ContextMenuView>(
        std::static_pointer_cast<const ContextMenuView>(shared_from_this())
    );
    const auto local = self->convertPointToView(point, level.list);
    return local ? level.list->elementAtPoint(*local) : nullptr;
}

bool ContextMenuView::isInsideMenu(lightmorph::Point point) const {
    const auto self = std::const_pointer_cast<ContextMenuView>(
        std::static_pointer_cast<const ContextMenuView>(shared_from_this())
    );
    for (const auto &level : lists_) {
        const auto local = self->convertPointToView(point, level.list);
        if (local && contains(level.list->bounds(), *local)) {
            return true;
        }
    }
    return false;
}

void ContextMenuView::highlight(const std::shared_ptr<MenuElement> &element, bool fromTouch) {
    if (lists_.empty()) {
        return;
    }
    auto &level = lists_.back();
    // Nothing changes unless the selection gained or lost its touches since the last call
    // (hasTrackingTouch), or the row is neither the highlighted one nor the unselectable one; otherwise
    // the tracking state is recorded, the auto-navigation timer and the unselectable row are cleared, and
    // the row is highlighted.
    const bool tracking = selection_->numberOfTouches() != 0;
    const auto unselectable = unselectableElement_.lock();
    if (tracking == hasTrackingTouch_ &&
        (level.list->highlightedElement() == element || (element && element == unselectable))) {
        return;
    }
    hasTrackingTouch_ = tracking;
    unselectableElement_.reset();
    level.list->setHighlightedElement(element);
    autoNavigateAt_ = -1;
    const auto menu = std::dynamic_pointer_cast<Menu>(element);
    if (fromTouch && menu) {
        autoNavigateMenu_ = menu;
        autoNavigateAt_ = elapsed_ + autoNavigationDelay;
        setNeedsAnimationUpdate();
    }
}

void ContextMenuView::handleSelectionGesture() {
    const auto state = selection_->state();
    const auto location = selection_->locationInView(shared_from_this());
    if (state == GestureState::Began) {
        unhighlightAt_ = -1;
        // Scrolling lists give the touch to the scroll view after 10 points.
        const auto list = currentListView();
        const double movement = list && list->scrollsContent() ? scrollingSelectionAllowableMovement : 0;
        selection_->setAllowableMovement({0, movement});
    }
    if (state == GestureState::Began || state == GestureState::Changed) {
        highlight(location ? elementAt(*location) : nullptr, true);
        scrollFromChevron(location);
        return;
    }
    scrollFromChevron(std::nullopt);
    const auto list = currentListView();
    const auto highlighted = list ? list->highlightedElement() : nullptr;
    if (state == GestureState::Ended && highlighted) {
        selectElement(highlighted);
        if (!dismissing_ && unhighlightAt_ < 0) {
            highlight(nullptr, false);
        }
        return;
    }
    // Ending or cancelling over an ancestor menu list pops back to that parent menu and clears the
    // unselectable row.
    if (location && lists_.size() > 1) {
        std::shared_ptr<ListView> containing;
        for (auto level = lists_.rbegin(); level != lists_.rend() && !containing; ++level) {
            const auto local = convertPointToView(*location, level->list);
            if (!level->closing && local && contains(level->list->bounds(), *local)) {
                containing = level->list;
            }
        }
        if (containing && containing != list) {
            popSubmenu();
        }
    }
    unselectableElement_.reset();
    if (currentListView() == list) {
        highlight(nullptr, false);
    }
}

void ContextMenuView::handleHoverGesture() {
    // A pointer highlights the row under it and clears it when it leaves.
    if (dismissing_ || selection_->numberOfTouches() > 0) {
        return;
    }
    const auto state = hover_->state();
    if (state == GestureState::Began || state == GestureState::Changed) {
        const auto location = hover_->locationInView(shared_from_this());
        if (restingPointer_ && location && restingPointer_->x == location->x &&
            restingPointer_->y == location->y) {
            return;
        }
        restingPointer_.reset();
        highlight(location ? elementAt(*location) : nullptr, false);
        scrollFromChevron(location);
    } else {
        highlight(nullptr, false);
        scrollFromChevron(std::nullopt);
    }
}

void ContextMenuView::scrollFromChevron(std::optional<lightmorph::Point> location) {
    if (const auto list = currentListView()) {
        list->scrollFromChevron(location ? convertPointToView(*location, list) : std::nullopt);
    }
}

void ContextMenuView::moveHighlight(int direction) {
    const auto list = currentListView();
    if (!list) {
        return;
    }
    const auto elements = list->highlightableElements();
    if (elements.empty()) {
        return;
    }
    const auto current = list->highlightedElement();
    auto it = std::find(elements.begin(), elements.end(), current);
    size_t index = 0;
    if (it == elements.end()) {
        index = direction > 0 ? 0 : elements.size() - 1;
    } else {
        const auto position = static_cast<size_t>(it - elements.begin());
        index =
            direction > 0 ? std::min(position + 1, elements.size() - 1) : (position > 0 ? position - 1 : 0);
    }
    restingPointer_ = hover_->locationInView(shared_from_this());
    scrollFromChevron(std::nullopt);
    highlight(elements[index], false);
    list->scrollToElement(*elements[index]);
}

bool ContextMenuView::handleKeyEvent(const KeyEvent &event) {
    if (!event.pressed || dismissing_) {
        return View::handleKeyEvent(event);
    }
    const auto list = currentListView();
    const auto highlighted = list ? list->highlightedElement() : nullptr;
    switch (event.key) {
        case Key::Escape:
            if (lists_.size() > 1 && traitCollection().userInterfaceIdiom == UserInterfaceIdiom::TV) {
                popSubmenu();
            } else {
                dismiss(DismissalReason::Cancel, true);
            }
            return true;
        case Key::Left:
            if (lists_.size() > 1) {
                popSubmenu();
            }
            return true;
        case Key::Right:
            if (auto menu = std::dynamic_pointer_cast<Menu>(highlighted);
                menu && !(lists_.size() > 1 && menu == list->menu())) {
                pushSubmenu(menu);
            }
            return true;
        case Key::Up:
            moveHighlight(-1);
            return true;
        case Key::Down:
            moveHighlight(1);
            return true;
        case Key::Return:
        case Key::Space:
            if (highlighted) {
                selectElement(highlighted);
            }
            return true;
        default:
            return View::handleKeyEvent(event);
    }
}

bool ContextMenuView::scrollToTopFromTouchAtScreenLocation(lightmorph::Point) {
    return true;
}

void ContextMenuView::didMoveToWindow() {
    View::didMoveToWindow();
    if (const auto window = this->window()) {
        window->registerScrollToTopView(shared_from_this());
    }
}

void ContextMenuView::dismissFromBackground() {
    dismiss(DismissalReason::OutsideTap, true);
}

void ContextMenuView::handlePreviewTap() {
    if (dismissing_ || dismissed_) {
        return;
    }
    const auto action = source_.onPreviewAction;
    dismiss(DismissalReason::Selection, true, action);
}

void ContextMenuView::dismissFromPan(double verticalVelocity) {
    if (dismissing_ || dismissed_) {
        return;
    }
    pendingDismissVelocity_ = verticalVelocity;
    dismiss(DismissalReason::Cancel, true);
}

std::shared_ptr<View> ContextMenuView::hitTest(lightmorph::Point point) {
    lastHitTestPassedThrough_ = false;
    if (dismissing_ || isHidden()) {
        return nullptr;
    }
    // Check menu first (topmost visual layer).
    if (isInsideMenu(point)) {
        // Rows are passive; a scrolling list keeps its own pan. Everything else is the menu view.
        auto result = View::hitTest(point);
        for (auto view = result; view; view = view->superview()) {
            if (auto scroll = std::dynamic_pointer_cast<ScrollView>(view)) {
                return scroll;
            }
        }
        return menuView_;
    }
    // Next check the preview platter so tapping commits preview action and dragging pans the platter.
    if (previewPlatter_ && hasPreviewContent_ && !previewPlatter_->isHidden()) {
        const auto local = convertPointToView(point, previewPlatter_);
        if (local && contains(previewPlatter_->bounds(), *local)) {
            return previewPlatter_;
        }
    }
    // Outside both menu and preview: dimming view consumes taps for rich presentations; compact and bar
    // menus pass contacts through to the content behind.
    if (dimmingView_) {
        return dimmingView_;
    }
    // On the desktop and on a television a menu takes everything while it is open: a press outside only
    // closes it, and the wheel moves nothing.
    if (traitCollection().userInterfaceIdiom == UserInterfaceIdiom::Mac ||
        traitCollection().userInterfaceIdiom == UserInterfaceIdiom::TV) {
        return shared_from_this();
    }
    lastHitTestPassedThrough_ = true;
    return nullptr;
}

void ContextMenuView::touchesBegan(const Touches &touches, const Event &event) {
    View::touchesBegan(touches, event);
    if (!touches.empty() && touches.front()->view().get() == this) {
        dismissFromBackground();
    }
}

void ContextMenuView::handleActionHandoffGesture() {
    const auto state = handoff_->state();
    if (state == GestureState::Ended || state == GestureState::Cancelled || state == GestureState::Failed) {
        if (panController_) {
            panController_->setWaitingForInitialTouchEnd(false);
        }
        return;
    }
    if (state != GestureState::Began && state != GestureState::Changed) {
        return;
    }
    const auto location = handoff_->locationInView(shared_from_this());
    if (location && isInsideMenu(*location) && kickstartActionScrubbingWithGesture(*handoff_)) {
        handoff_->setEnabled(false);
        handoff_->setEnabled(true);
    }
}

bool ContextMenuView::kickstartActionScrubbingWithGesture(ActionScrubbingHandoffGestureRecognizer &handoff) {
    if (handoff.hasActiveEvents() && selection_->state() == GestureState::Possible) {
        const auto handoffView = handoff.view();
        const auto selectionView = selection_->view();
        const auto handoffDispatcher =
            handoffView ? EventDispatcher::eventDispatcherForView(*handoffView) : nullptr;
        const auto selectionDispatcher =
            selectionView ? EventDispatcher::eventDispatcherForView(*selectionView) : nullptr;
        // Ignore touch transfer if the handoff and selection recognizers belong to different dispatchers.
        if (handoffDispatcher && handoffDispatcher == selectionDispatcher) {
            selection_->transferTouchesFromGestureRecognizer(
                std::static_pointer_cast<GestureRecognizer>(handoff.shared_from_this())
            );
            handoffDispatcher->runTouchContinuationActions();
        }
    }
    return selection_->state() != GestureState::Possible;
}
} // namespace morphglass::detail::contextMenu
