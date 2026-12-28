//
//  Created by ktiays on 2026/9/20.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Morphglass/Views/View/View.h"
#include "Morphglass/Controllers/Transition/TransitionTypes.h"
#include "Morphglass/Controllers/Transition/ZoomTransition.h"
#include "Morphglass/Events/KeyCommand/KeyCommand.h"
#include <functional>

namespace morphglass {
class BarButtonItem;
class ContentConfiguration;
class NavigationItem;
class ScrollView;
class NavigationController;
class SplitViewController;
class TabBarController;

namespace detail {
class ZoomInteraction;
class ZoomTransitionAnimator;
} // namespace detail
class TransitionContext;
class TransitionCoordinator;
class AnimatedTransitioning;
class InteractiveTransitioning;
class TransitioningDelegate;
class PresentationController;
class SheetPresentationController;
class PopoverPresentationController;
class TransitionView;
struct TransitionRequest;

class ViewController : public Responder {
    public:
    // Shortcuts of its own, besides those of keyCommands().
    void addKeyCommand(KeyCommand command);

    void removeAllKeyCommands();

    std::vector<KeyCommand> keyCommands() const override;

    ~ViewController() override;

    std::shared_ptr<View> view();

    void setView(std::shared_ptr<View> view);

    const std::string &title() const {
        return title_;
    }

    void setTitle(std::string title);

    std::shared_ptr<NavigationItem> navigationItem();

    // The items of the navigation controller's toolbar while this controller is its top one.
    const std::vector<std::shared_ptr<BarButtonItem>> &toolbarItems() const {
        return toolbarItems_;
    }

    void setToolbarItems(std::vector<std::shared_ptr<BarButtonItem>> items);

    // What covers the view while it has nothing to show, such as a ContentUnavailableConfiguration; null
    // uncovers it.
    void setContentUnavailableConfiguration(std::shared_ptr<const ContentConfiguration> configuration);

    std::shared_ptr<const ContentConfiguration> contentUnavailableConfiguration() const {
        return contentUnavailable_;
    }

    std::shared_ptr<NavigationController> navigationController() const;

    // The nearest tab bar controller that contains this one.
    std::shared_ptr<TabBarController> tabBarController() const;

    // The nearest split view controller among the controller's ancestors.
    std::shared_ptr<SplitViewController> splitViewController() const;

    ScreenEdge edgesForExtendedLayout() const {
        return extendedEdges_;
    }

    void setEdgesForExtendedLayout(ScreenEdge edges);

    bool extendedLayoutIncludesOpaqueBars() const {
        return includesOpaqueBars_;
    }

    void setExtendedLayoutIncludesOpaqueBars(bool enabled);

    EdgeInsets additionalSafeAreaInsets() const {
        return additionalSafeAreaInsets_;
    }

    void setAdditionalSafeAreaInsets(EdgeInsets insets);

    virtual void viewSafeAreaInsetsDidChange();

    bool isEditing() const {
        return editing_;
    }

    // Override to show the content being edited, and call the base method.
    virtual void setEditing(bool editing, bool animated = false);

    // A bar item that says Edit or Done, and turns editing on and off. The same one every time.
    std::shared_ptr<BarButtonItem> editButtonItem();

    // The smallest margins of the root view: none at the top and bottom, and at the sides 16
    // points when the view is at most 402 points wide or has a safe area on both sides, otherwise
    // 20. A navigation controller's children use the navigation controller's; a controller whose
    // view is placed by hand has none.
    DirectionalEdgeInsets systemMinimumLayoutMargins() const;

    // Whether the root view's margins are at least the system minimum; true by default.
    bool viewRespectsSystemMinimumLayoutMargins() const {
        return respectsSystemMinimumLayoutMargins_;
    }

    void setViewRespectsSystemMinimumLayoutMargins(bool respects);

    // Called when the root view's layout margins change.
    virtual void viewLayoutMarginsDidChange();

    // The status bar style the controller prefers when it determines status bar appearance.
    virtual StatusBarStyle preferredStatusBarStyle() const;

    // On a television, what gets the focus when the page comes to the front: the view, or the first one in it
    // that can have it. By default the one that had it before, or the first one of the page.
    virtual std::shared_ptr<View> preferredFocusedView() {
        return nullptr;
    }

    // A child controller that determines the status bar style instead of this controller.
    virtual std::shared_ptr<ViewController> childForStatusBarStyle() const;

    // Asks the host to re-evaluate the preferred status bar style.
    void setNeedsStatusBarAppearanceUpdate();

    // Whether the status bar follows this controller when it is presented in another way than FullScreen,
    // which always takes it.
    bool modalPresentationCapturesStatusBarAppearance() const {
        return capturesStatusBar_;
    }

    void setModalPresentationCapturesStatusBarAppearance(bool captures) {
        capturesStatusBar_ = captures;
    }

    virtual bool prefersHomeIndicatorAutoHidden() const;

    virtual std::shared_ptr<ViewController> childForHomeIndicatorAutoHidden() const;

    // Walks the child chain until a controller answers leaf ownership.
    std::shared_ptr<const ViewController> effectiveHomeIndicatorAutoHiddenViewController() const;

    // Notifies the hosting scene to re-evaluate prefersHomeIndicatorAutoHidden.
    void setNeedsUpdateOfHomeIndicatorAutoHidden();

    // The scroll view whose content the navigation bar tracks at an edge (top or bottom). Null
    // unless set with setContentScrollView; the navigation controller then falls back to its
    // default heuristic: the view itself, or its first scroll view.
    std::shared_ptr<ScrollView> contentScrollView(ScreenEdge edge) const;

    // Sets the content scroll view for the top edge, the bottom edge, or both.
    void setContentScrollView(const std::shared_ptr<ScrollView> &scrollView, ScreenEdge edges);

    // The traits of the controller: those its view inherits, with the controller's overrides
    // applied. Before the view loads, they come from the parent or presenting controller.
    TraitCollection traitCollection() const;

    // Traits that replace the inherited ones for the controller, its view hierarchy, and its
    // children. Unspecified traits are inherited.
    const TraitCollection &traitOverrides() const {
        return traitOverrides_;
    }

    void setTraitOverrides(TraitCollection overrides);

    UserInterfaceStyle overrideUserInterfaceStyle() const {
        return traitOverrides_.userInterfaceStyle;
    }

    void setOverrideUserInterfaceStyle(UserInterfaceStyle style);

    // Traits a container gives one of its children. They apply over the traits the child inherits
    // and under the child's own overrides. `child` must be a child of this controller; the
    // overrides end when it leaves.
    void setOverrideTraitCollection(TraitCollection overrides, const std::shared_ptr<ViewController> &child);

    TraitCollection overrideTraitCollection(const std::shared_ptr<ViewController> &child) const;

    bool isViewLoaded() const {
        return bool(view_);
    }

    std::shared_ptr<Responder> nextResponder() const override;

    std::shared_ptr<Window> window() const override;

    using Completion = std::function<void(bool)>;

    std::shared_ptr<ViewController> parentViewController() const {
        return parent_.lock();
    }

    std::vector<std::shared_ptr<ViewController>> children() const {
        return children_;
    }

    void addChild(const std::shared_ptr<ViewController> &child);

    void removeFromParent();

    virtual void willMoveToParent(const std::shared_ptr<ViewController> &parent);

    virtual void didMoveToParent(const std::shared_ptr<ViewController> &parent);

    void beginAppearanceTransition(bool appearing, bool animated);

    void endAppearanceTransition();

    AppearanceState appearanceState() const {
        return appearance_;
    }

    bool isMovingToParent() const {
        return movingToParent_;
    }

    bool isMovingFromParent() const {
        return movingFromParent_;
    }

    bool isBeingPresented() const {
        return beingPresented_;
    }

    bool isBeingDismissed() const {
        return beingDismissed_;
    }

    bool isTransitioning() const;

    std::shared_ptr<ViewController> presentedViewController() const {
        return presented_;
    }

    std::shared_ptr<ViewController> presentingViewController() const {
        return presenting_.lock();
    }

    // The presentation controller managing this controller, or the one a sheet style will present
    // it with: created on first access and kept until the presentation.
    std::shared_ptr<PresentationController> presentationController();

    // Returns the sheet presentation controller when the resolved style is a page or form sheet,
    // otherwise null.
    std::shared_ptr<SheetPresentationController> sheetPresentationController();

    // The popover presentation controller when the style is Popover, otherwise null: set its source before
    // presenting.
    std::shared_ptr<PopoverPresentationController> popoverPresentationController();

    // The preferred content size a form sheet and a popover take (zero for the default). A navigation
    // controller adds its bar height.
    virtual lightmorph::Size preferredContentSize() const {
        return preferredContentSize_;
    }

    // What presents it goes to the new size, with an animation in a popover and a sheet.
    virtual void setPreferredContentSize(lightmorph::Size size);

    // Whether a drag or a tap outside is prevented from dismissing this controller.
    bool isModalInPresentation() const {
        return modalInPresentation_;
    }

    void setModalInPresentation(bool modal) {
        modalInPresentation_ = modal;
    }

    std::shared_ptr<TransitionCoordinator> transitionCoordinator() const;

    // The resolved style: Automatic is FormSheet.
    PresentationStyle modalPresentationStyle() const {
        return style_ == PresentationStyle::Automatic ? PresentationStyle::FormSheet : style_;
    }

    void setModalPresentationStyle(PresentationStyle style);

    void setTransitioningDelegate(const std::shared_ptr<TransitioningDelegate> &delegate);

    // How the controller comes and goes when it is pushed in a navigation controller or presented in the full
    // screen, unless a delegate has another transition. Throws std::invalid_argument without a way to find a
    // source.
    void setPreferredTransition(std::optional<ZoomTransition> transition);

    const std::optional<ZoomTransition> &preferredTransition() const {
        return preferredTransition_;
    }

    std::shared_ptr<TransitioningDelegate> transitioningDelegate() const {
        return delegate_.lock();
    }

    // Whether what it and its children present covers its view only, and not the whole window (false by
    // default).
    bool definesPresentationContext() const {
        return definesPresentationContext_;
    }

    void setDefinesPresentationContext(bool defines) {
        definesPresentationContext_ = defines;
    }

    // Nothing happens while another transition runs or another controller is presented, as when a button is
    // tapped twice: the completion gets false.
    void present(
        const std::shared_ptr<ViewController> &controller, bool animated = true, Completion completion = {}
    );

    // Nothing happens either while a transition runs.
    void dismiss(bool animated = true, Completion completion = {});

    // Both controllers must already be children. The caller commits containment
    // changes in completion; the framework restores views on cancellation.
    void transition(
        const std::shared_ptr<ViewController> &from,
        const std::shared_ptr<ViewController> &to,
        bool animated = true,
        std::shared_ptr<AnimatedTransitioning> animator = {},
        std::shared_ptr<InteractiveTransitioning> interactor = {},
        Completion completion = {},
        TransitionOperation operation = TransitionOperation::Replace
    );

    protected:
    // The system minimum margins a child's root view takes: the container's own by default.
    virtual DirectionalEdgeInsets systemMinimumLayoutMarginsForChild(const ViewController &child) const;

    // Computes the side margins for a root view `width` points wide: 16 points when the width is
    // at most 402 points or there is a safe area inset on both sides, otherwise 20.
    static DirectionalEdgeInsets horizontalContentMarginForViewWidth(double width, EdgeInsets safeArea);

    virtual std::shared_ptr<View> transitionContainerView();

    virtual void viewControllerTransitionWillBegin(const TransitionContext &context);

    virtual void viewControllerTransitionWillComplete(const TransitionContext &context, bool completed);

    virtual void viewWillAppear(bool animated);

    // Gives the sheet that will present the controller, also in place of a popover, its own defaults, such as
    // detents. Whoever presents it may change them.
    virtual void prepareSheet(SheetPresentationController &) {}

    virtual void viewIsAppearing(bool animated);

    virtual void viewDidAppear(bool animated);

    virtual void viewWillDisappear(bool animated);

    virtual void viewDidDisappear(bool animated);

    virtual void viewWillLayoutSubviews();

    virtual void viewDidLayoutSubviews();

    virtual std::vector<std::shared_ptr<ViewController>> childrenForAppearanceForwarding() const;

    virtual void loadView();

    virtual void viewDidLoad();

    // Called when the controller's trait collection changes, before its view's subtree receives
    // the change.
    virtual void traitCollectionDidChange(const TraitCollection &previous);

    private:
    friend class Window;
    friend class NavigationController;
    friend class SplitViewController;
    friend class TabBarController;
    friend class View;
    friend class detail::ZoomTransitionAnimator;

    void updateHierarchyAppearance(bool visible);

    // Its title and look for whether the controller edits.
    void updateEditButtonItem();

    // Makes a change that may alter the preferred content size, along with what presents this controller or
    // the one it is in.
    void changePreferredContentSize(const std::function<void()> &change);

    // The transition the controller prefers, or null without a source.
    std::shared_ptr<AnimatedTransitioning> preferredAnimator(bool opens);

    // The drag that starts that transition, if it does.
    std::shared_ptr<InteractiveTransitioning> preferredInteractor() const;

    // The root view reads its insets and margins again (a container changed what it gives the child).
    void setEnvironmentNeedsUpdate();

    // Returns the explicit content scroll view for `edge`, or falls back to the heuristic.
    std::shared_ptr<ScrollView> contentOrObservableScrollView(ScreenEdge edge) const;

    // As a navigation controller child, marks the content scroll views so an automatic adjustment
    // adds the top and bottom safe area even to content that does not scroll vertically.
    void updateContentScrollViewsForNavigation(bool translucentBar);

    TraitCollection inheritedTraitCollection() const;

    void updateTraitCollection(const TraitCollection &traits);

    // A view that is no longer this controller's view, from setView or when the controller is destroyed,
    // stops reading its insets and margins. The caller updates its traits, which runs callbacks.
    static void detachView(View &view);

    // Sets the insets a container's bars overlay on the view; the view's safe area replaces its
    // inherited insets with them.
    void setContentOverlayInsets(EdgeInsets insets);

    // The least that the view's safe area leaves at its top.
    void setMinimumTopInset(double inset);

    // The presentation that this controller, or one that contains it, is shown with. Null outside of one.
    std::shared_ptr<PresentationController> activePresentation() const;

    // The view takes the safe area of where it is again.
    void clearContentOverlayInsets();

    void presentFrom(
        const std::shared_ptr<ViewController> &controller,
        bool animated,
        Completion completion,
        const std::shared_ptr<ViewController> &source
    );

    std::shared_ptr<TransitionContext> prepareTransition(
        const std::shared_ptr<ViewController> &from,
        const std::shared_ptr<ViewController> &to,
        const std::shared_ptr<TransitionView> &container,
        const std::shared_ptr<View> &fromView,
        const std::shared_ptr<View> &toView,
        bool animated,
        TransitionOperation operation,
        std::shared_ptr<AnimatedTransitioning> animator,
        std::shared_ptr<InteractiveTransitioning> interactor
    );

    void runTransition(
        const std::shared_ptr<TransitionContext> &context,
        bool fromAppearance,
        bool toAppearance,
        Completion hierarchyCompletion,
        Completion completion,
        std::function<void()> willBegin = {}
    );
    std::optional<ZoomTransition> preferredTransition_;
    std::shared_ptr<detail::ZoomInteraction> zoomInteraction_;
    ScreenEdge extendedEdges_ = ScreenEdge::All;
    bool includesOpaqueBars_ = false;
    EdgeInsets additionalSafeAreaInsets_;
    EdgeInsets contentOverlayInsets_;
    bool usesContentOverlayInsets_ = false;
    double minimumTopInset_ = 0;
    std::string title_;
    TraitCollection traitOverrides_;
    // The overrides the parent gives this controller (setOverrideTraitCollection).
    TraitCollection parentTraitOverrides_;
    TraitCollection traitCollection_;
    std::shared_ptr<NavigationItem> navigationItem_;
    std::vector<std::shared_ptr<BarButtonItem>> toolbarItems_;
    std::vector<KeyCommand> keyCommands_;
    // Keeps the cover over the view, after the view laid out its subviews.
    void layoutContentUnavailableView();

    std::shared_ptr<const ContentConfiguration> contentUnavailable_;
    std::shared_ptr<View> contentUnavailableView_;
    std::shared_ptr<View> view_;
    std::weak_ptr<ViewController> parent_;
    std::vector<std::shared_ptr<ViewController>> children_;
    std::vector<std::shared_ptr<ViewController>> appearanceChildren_;
    std::shared_ptr<ViewController> presented_;
    std::weak_ptr<ViewController> presenting_;
    std::weak_ptr<TransitioningDelegate> delegate_;
    std::shared_ptr<PresentationController> presentation_;
    std::shared_ptr<TransitionRequest> transitionRequest_;
    std::weak_ptr<TransitionCoordinator> coordinator_;
    AppearanceState appearance_ = AppearanceState::Disappeared;
    PresentationStyle style_ = PresentationStyle::Automatic;
    bool capturesStatusBar_ = false;
    bool definesPresentationContext_ = false;
    std::shared_ptr<PresentationController> temporaryPresentation_;
    lightmorph::Size preferredContentSize_;
    bool editing_ = false;
    std::shared_ptr<BarButtonItem> editButtonItem_;
    bool modalInPresentation_ = false;
    unsigned appearanceDepth_ = 0;
    uint64_t appearanceRevision_ = 0;
    bool appearanceAnimated_ = false;
    bool beingPresented_ = false;
    bool beingDismissed_ = false;
    bool changingContainment_ = false;
    bool movingToParent_ = false;
    bool movingFromParent_ = false;
    bool appearanceNotified_ = false;
    bool transitionBusy_ = false;
    std::weak_ptr<Window> rootWindow_;
    std::weak_ptr<ScrollView> topContentScrollView_;
    std::weak_ptr<ScrollView> bottomContentScrollView_;
    bool translucentNavigationBar_ = false;
    bool respectsSystemMinimumLayoutMargins_ = true;
};
} // namespace morphglass
