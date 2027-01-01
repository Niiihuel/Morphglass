//
//  Created by ktiays on 2026/9/24.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Source/Application/Internal/GlobalState.h"
#include "Source/Glass/GlassGroupView/GlassGroupView.h"
#include "Source/Glass/ViewGlass/ViewGlass.h"
#include "Source/Menus/ContextMenu/Internal/ContextMenuLayoutArbiter/ContextMenuLayoutArbiter.h"
#include "Source/Menus/ContextMenu/Internal/LiquidMorph/SourceMorph/SourceMorph.h"
#include "Source/Menus/ContextMenu/Internal/ListView.h"
#include "Source/Menus/ContextMenuInteraction/Internal/GravityWellEffect/GravityWellEffect.h"
#include "Morphglass/Animation/SpringState.h"
#include <functional>
#include <optional>
#include <vector>

namespace morphglass {
namespace detail {
class PassthroughScrollInteraction;
}
class ContinuousSelectionGestureRecognizer;
class FlexInteraction;
class FlexInteractionDelegate;
class HoverGestureRecognizer;
class TapGestureRecognizer;
class VisualEffectView;
} // namespace morphglass

namespace morphglass::detail::contextMenu {
class ActionScrubbingHandoffGestureRecognizer;
class ContextMenuFlocker;
class ContextMenuPanController;
class MorphingPlatterView;
class SelectionDelayGestureRecognizer;

// The menu edge aligned with the source.
enum class MenuAlignment { Leading, Center, Trailing };

enum class DismissalReason { OutsideTap, Selection, Cancel, Programmatic };

// What a menu grows out of: a glass group, a preview or a point.
struct ContextMenuSource : MorphSource {
    // The horizontal offset of a back button's menu from the group's leading edge; 0 for other items.
    double backButtonOffset = 0;
    // The tapped item's view: the pivot the group morphs into and the menu grows out of.
    std::weak_ptr<View> itemContent;
    MenuAlignment alignment = MenuAlignment::Trailing;
    bool rightToLeft = false;
    std::weak_ptr<Responder> sender;
    bool allowsImmediateSelection = false;
    // Whether the first elements stay closest to the source.
    bool prioritizesFirstElements = false;
    // The menu's attachment point in the window, for a compact menu attached at a location without a
    // preview. The menu then has no source group: groupRect and itemRect are the point, and no group
    // content is morphed or hidden.
    std::optional<lightmorph::Point> attachmentPoint;
    // The menu has an arrow that points to this edge and ends at the attachment point, as those of a Dock.
    std::optional<ScreenEdge> arrowEdge;
    // True for rich long-press presentations (preview + menu, with dimming and platter transition).
    bool isRichPresentation = false;
    // A rich presentation on the collection background has a point target and an empty preview.
    std::optional<std::weak_ptr<View>> preview;
    // Live MorphingPlatterView handed off directly from GravityWellEffect (reused without recreating
    // portals).
    std::shared_ptr<MorphingPlatterView> handedOffPlatter;
    PlatterHandoffState handedOffPlatterState;
    // Live secondary MorphingPlatterViews handed off from GravityWellEffect for multi-selection flocking.
    std::vector<SecondaryPlatterHandoff> secondaryPlatters;
    // Optional custom expanded preview view supplied by ContextMenuConfiguration::previewProvider().
    std::shared_ptr<View> expandedPreview;
    // Invoked when the user taps the preview platter (willPerformPreviewActionForMenu).
    std::function<void()> onPreviewAction;
};

// The frame of a view in its window: as laid out, or as presented now, its flex included.
std::optional<lightmorph::Rect> frameInWindow(const View &view, bool presented = false);

// The source of a menu that a glass grows into through an item in it; empty outside a window.
std::optional<ContextMenuSource>
sourceInGlass(const std::shared_ptr<VisualEffectView> &glass, const std::shared_ptr<View> &item);

// Whether a menu that comes from `source` with that order keeps its first elements closest to it.
bool prioritizesFirstElements(MenuElementOrder order, const View &source);

// Coordinates liquid morph presentation and dismissal between a source group and the menu,
// drives glass contours, stacked submenus, selection, hover, keyboard navigation, and dismissal.
class ContextMenuView final : public View {
    public:
    ContextMenuView(std::shared_ptr<Menu> menu, ContextMenuSource source);

    ~ContextMenuView() override;

    // The receiver must be a subview of the source window, covering its bounds.
    void present(bool animated);

    const std::shared_ptr<Menu> &menu() const {
        return menu_;
    }

    // Updates the displayed root menu in place.
    void replaceMenu(std::shared_ptr<Menu> menu);

    AccessibilityContainerType accessibilityContainerType() const override {
        return AccessibilityContainerType::Menu;
    }

    // The elements of the list on top.
    std::vector<AccessibilityElement> accessibilityElements() const override;

    // Performs alongside the start of the dismissal; didDismiss runs when it completes.
    void dismiss(DismissalReason reason, bool animated, std::function<void()> alongside = {});

    bool isDismissing() const {
        return dismissing_;
    }

    // Presents again during an animated dismissal: adopts the current menu at the root level and reverses
    // the morph from where it is. Returns false once the dismissal has finished.
    bool resumePresentation(std::shared_ptr<Menu> menu = nullptr);

    // The view of the item the menu was presented from.
    std::shared_ptr<View> sourceItem() const {
        return source_.itemContent.lock();
    }

    // Whether the presentation finished and the morph views are gone.
    bool isPresented() const {
        return presented_;
    }

    void setDidDismiss(std::function<void()> handler) {
        didDismiss_ = std::move(handler);
    }

    // Runs each time a dismissal begins.
    void setWillDismiss(std::function<void()> handler) {
        willDismiss_ = std::move(handler);
    }

    // Runs once, as the menu leaves the keyboard to who had it.
    void setReturnsFocus(std::function<void()> handler) {
        returnsFocus_ = std::move(handler);
    }

    // The menu view's continuous selection recognizer and the container's action scrubbing handoff
    // recognizer, for inspection.
    std::shared_ptr<ContinuousSelectionGestureRecognizer> selectionGestureRecognizer() const {
        return selection_;
    }

    std::shared_ptr<ActionScrubbingHandoffGestureRecognizer> actionScrubbingHandoffGestureRecognizer() const {
        return handoff_;
    }

    std::shared_ptr<View> menuView() const {
        return menuView_;
    }

    std::shared_ptr<MorphingPlatterView> previewPlatterView() const {
        return previewPlatter_;
    }

    const std::shared_ptr<ContextMenuPanController> &panController() const {
        return panController_;
    }

    const std::shared_ptr<ContextMenuFlocker> &flocker() const {
        return flocker_;
    }

    const ContextMenuLayoutResult &layoutResult() const {
        return layoutResult_;
    }

    // The menu's resting frame in the receiver.
    lightmorph::Rect menuFrame() const {
        return menuFrame_;
    }

    // The displayed menu glass, for inspection. Hidden while the morph animation runs.
    std::shared_ptr<glass::GlassGroupView> glassView() const {
        return glass_;
    }

    // The morph's glass group, in the context's shared animation container.
    std::shared_ptr<glass::GlassGroupView> morphGlassView() const;

    const std::shared_ptr<LiquidMorphAnimationContext> &morphContext() const {
        return morph_.context();
    }

    void retargetDismissingMenuToPreview();

    std::shared_ptr<ListView> rootListView() const {
        return lists_.empty() ? nullptr : lists_.front().list;
    }

    std::shared_ptr<ListView> currentListView() const {
        return lists_.empty() ? nullptr : lists_.back().list;
    }

    size_t submenuDepth() const {
        return lists_.empty() ? 0 : lists_.size() - 1;
    }

    // Morph progress: 0 collapsed into the source, 1 presented; may overshoot.
    double presentationProgress() const;

    // Selects an element as a completed tap does: performs leaves, pushes submenus.
    void selectElement(const std::shared_ptr<MenuElement> &element);

    // Returns to the parent menu of a pushed submenu.
    void popSubmenu();

    // On a television something always has the focus.
    void highlightFirstElement();

    std::shared_ptr<View> hitTest(lightmorph::Point point) override;

    // A status bar tap while the menu shows is taken and scrolls nothing.
    bool scrollToTopFromTouchAtScreenLocation(lightmorph::Point location) override;

    bool canBecomeFirstResponder() const override {
        return !dismissing_;
    }

    bool handleKeyEvent(const KeyEvent &event) override;

    void touchesBegan(const Touches &touches, const Event &event) override;

    protected:
    void layoutSubviews() override;

    // The menu registers with its window for the status bar's scroll to top.
    void didMoveToWindow() override;

    void traitCollectionDidChange(const TraitCollection &previous) override;

    bool advanceAnimations(double timestamp) override;

    private:
    struct Level {
        std::shared_ptr<ListView> list;
        std::shared_ptr<View> host;
        std::shared_ptr<View> clip;
        std::shared_ptr<glass::GlassGroupView> glass;
        std::shared_ptr<FlexInteraction> flex;
        // Submenu geometry springs: x, y, width and height, in resting window coordinates.
        std::array<SpringState, 4> frame;
        // The parent row's highlight rectangle the submenu expands from, and its resting frame.
        lightmorph::Rect rowRect;
        lightmorph::Rect restRect;
        SpringState opacity;
        // The title's expansion from the parent's row, on its own spring.
        SpringState title;
        // Parent emphasis: scale about the attachment corner.
        SpringState scale;
        bool closing = false;
    };

    struct ContextMenuItemLayout {
        lightmorph::Rect bounds;
        lightmorph::Point center;
        lightmorph::Point anchorPoint{0.5, 0.5};
        lightmorph::Transform3D transform;
        double alpha = 1;
    };

    void buildHierarchy();

    // presentedLayout.menu for the menu view: Morphglass's menu view covers the container, so its layout
    // keeps the container's bounds with the anchor at the menu's attachment point.
    ContextMenuItemLayout presentedMenuLayout() const;

    ContextMenuItemLayout dismissedMenuLayout() const;

    // Installs the menu flex on a level's content; its glass follows the content's transform.
    void installFlex(Level &level);

    // Configures morph items for the source group, expanded menu, and tapped pivot.
    void startMorph(bool expanding);

    // Moves a running dismissal to the source's layout after the selected action changed it (a
    // pop-up item's new title resizes its group).
    void retargetDismissalToSourceLayout();

    bool usesBasicMorph() const {
        return isRichPresentation_ || source_.attachmentPoint.has_value();
    }

    void openUnderSource();

    void handlePreviewTap();

    void dismissFromPan(double verticalVelocity);

    class PanDelegate;
    friend class PanDelegate;

    std::function<void()> relayout();

    void updatePreviewTransition();

    void updateGlass();

    void updateSubmenus();

    // Resolves the menu's glass for its shape.
    void resolveGlass();

    static lightmorph::Rect displayedFrame(const Level &level);

    void updateSubmenuGlass(const Level &level);

    // Shows a new glass tint amount or appearance in the menu, its morph and its submenus as they are now.
    void refreshGlassMaterials();

    void computeMenuFrame();

    void placeBesideArrow(const lightmorph::Rect &content);

    // The menu's width for the traits.
    double actionsViewWidth() const;

    std::shared_ptr<MenuElement> elementAt(lightmorph::Point point) const;

    bool isInsideMenu(lightmorph::Point point) const;

    void highlight(const std::shared_ptr<MenuElement> &element, bool fromTouch);

    void handleSelectionGesture();

    // While the handoff is Began or Changed and its location lies within any active menu list,
    // transfers its touches to the selection recognizer; when that succeeds, toggles the handoff
    // disabled and re-enabled to reset it.
    void handleActionHandoffGesture();

    // When the handoff has an active event, the selection recognizer is Possible, and both share one
    // touches event, transfers the handoff's touches to the selection recognizer and returns whether
    // selection has left Possible.
    bool kickstartActionScrubbingWithGesture(ActionScrubbingHandoffGestureRecognizer &handoff);

    void handleHoverGesture();

    // A list goes on by itself while the pointer is over one of its chevrons.
    void scrollFromChevron(std::optional<lightmorph::Point> location);

    void dismissFromBackground();

    void finishDismissal();

    void collapseSubmenusImmediately();

    void pushSubmenu(const std::shared_ptr<Menu> &menu);

    void continueTouchesIntoMenuViewIfSelecting();

    void moveHighlight(int direction);

    std::shared_ptr<Menu> menu_;
    ContextMenuSource source_;
    std::shared_ptr<glass::GlassGroupView> glass_;
    std::vector<Level> lists_;
    SourceMorph morph_;
    // The resting menu content; shown through the morph while it runs.
    std::shared_ptr<View> contentHost_;
    std::shared_ptr<FlexInteractionDelegate> flexDelegate_;
    std::shared_ptr<View> contentClip_;
    std::shared_ptr<View> dimmingView_;
    std::shared_ptr<View> platterTransition_;
    std::shared_ptr<MorphingPlatterView> previewPlatter_;
    std::shared_ptr<TapGestureRecognizer> previewTap_;
    std::unique_ptr<PanDelegate> panDelegate_;
    std::shared_ptr<ContextMenuPanController> panController_;
    std::shared_ptr<ContextMenuFlocker> flocker_;
    ContextMenuLayoutResult layoutResult_;
    bool isRichPresentation_ = false;
    bool hasPreviewContent_ = false;
    bool expandedPreviewInstalled_ = false;
    SpringState previewTransition_;
    SpringState previewScaleChannel_;
    SpringState previewShadowChannel_;
    SpringState previewRadiusChannel_;
    lightmorph::Rect previewFrame_;
    lightmorph::Point previewCenter_;
    double previewScale_ = 1;
    double pendingDismissVelocity_ = 0;
    std::shared_ptr<View> menuView_;
    std::shared_ptr<ActionScrubbingHandoffGestureRecognizer> handoff_;
    std::shared_ptr<ContinuousSelectionGestureRecognizer> selection_;
    std::shared_ptr<SelectionDelayGestureRecognizer> selectionDelay_;
    std::shared_ptr<HoverGestureRecognizer> hover_;
    // Where the pointer rests since the keys moved the highlight, which it takes back only by moving.
    std::optional<lightmorph::Point> restingPointer_;
    lightmorph::Rect menuFrame_;
    // The menu's glass, resolved for its shape.
    glass::ResolvedGlass menuGlass_;
    Subscription glassTintSubscription_;
    double elapsed_ = 0;
    double timestamp_ = -1;
    double unhighlightAt_ = -1;
    double autoNavigateAt_ = -1;
    std::weak_ptr<Menu> autoNavigateMenu_;
    // Row selected by auto-navigation in the newly shown list; touches ignore it until touch count
    // changes or another row is targeted.
    std::weak_ptr<MenuElement> unselectableElement_;
    // Whether the selection recognizer had active touches on the last highlight request.
    bool hasTrackingTouch_ = false;
    bool presented_ = false;
    bool dismissing_ = false;
    bool dismissed_ = false;
    // The horizontal and vertical attachment fractions of the menu view.
    double anchor_ = 1;
    double verticalAnchor_ = 0;
    // Whether the menu hangs down from its source (vertical anchor 0) rather than rising from it.
    bool hangsDown_ = true;
    std::shared_ptr<detail::PassthroughScrollInteraction> passthrough_;
    bool lastHitTestPassedThrough_ = false;
    std::function<void()> didDismiss_;
    std::function<void()> willDismiss_;
    std::function<void()> returnsFocus_;
};
} // namespace morphglass::detail::contextMenu
