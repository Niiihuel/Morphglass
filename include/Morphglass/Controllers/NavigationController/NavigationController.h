//
//  Created by ktiays on 2026/9/22.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Morphglass/Controllers/ViewController.h"
#include "Morphglass/Controllers/Transition/AnimatedTransitioning.h"
#include "Morphglass/Views/NavigationBar/NavigationBar.h"
#include "Morphglass/Gestures/ScreenEdgePanGestureRecognizer/ScreenEdgePanGestureRecognizer.h"

namespace morphglass::detail::navigationController {
class LargeTitleView;
class LargeTitleScrollObserver;
} // namespace morphglass::detail::navigationController

namespace morphglass {
class Button;
class Toolbar;
class ScrollView;
class ScrollEdgeElementContainerInteraction;
class NavigationController;
class NavigationInteractionController;
class SearchController;

class NavigationControllerDelegate {
    public:
    virtual ~NavigationControllerDelegate() = default;

    virtual std::shared_ptr<AnimatedTransitioning> animationController(
        NavigationController &navigation,
        TransitionOperation operation,
        const std::shared_ptr<ViewController> &from,
        const std::shared_ptr<ViewController> &to
    ) {
        return nullptr;
    }

    virtual std::shared_ptr<InteractiveTransitioning> interactionController(
        NavigationController &navigation, const std::shared_ptr<AnimatedTransitioning> &animator
    ) {
        return nullptr;
    }

    virtual void willShow(
        NavigationController &navigation, const std::shared_ptr<ViewController> &controller, bool animated
    ) {}

    virtual void didShow(
        NavigationController &navigation, const std::shared_ptr<ViewController> &controller, bool animated
    ) {}
};

// Owns the navigation stack, navigation bar, content container and interaction driver.
class NavigationController : public ViewController {
    public:
    void setPreferredContentSize(lightmorph::Size size) override;

    lightmorph::Size preferredContentSize() const override;

    std::shared_ptr<NavigationBar> navigationBar();

    bool isNavigationBarHidden() const {
        return navigationBarHidden_;
    }

    void setNavigationBarHidden(bool hidden);

    // The bar at the bottom, with the top controller's toolbarItems. Hidden at first.
    std::shared_ptr<Toolbar> toolbar();

    bool isToolbarHidden() const {
        return toolbarHidden_;
    }

    void setToolbarHidden(bool hidden, bool animated = false);

    std::shared_ptr<ScreenEdgePanGestureRecognizer> interactivePopGestureRecognizer();

    std::shared_ptr<PanGestureRecognizer> interactiveContentPopGestureRecognizer();

    void setDelegate(const std::shared_ptr<NavigationControllerDelegate> &delegate) {
        delegate_ = delegate;
    }

    const std::vector<std::shared_ptr<ViewController>> &viewControllers() const {
        return stack_;
    }

    std::shared_ptr<ViewController> topViewController() const;

    std::shared_ptr<ViewController> visibleViewController() const;

    std::shared_ptr<ViewController> childForHomeIndicatorAutoHidden() const override;

    // The stack stays as it is while a transition runs, as when a row is tapped twice: the completion gets
    // false and nothing is popped.
    void setViewControllers(
        std::vector<std::shared_ptr<ViewController>> controllers,
        bool animated = false,
        Completion completion = {}
    );

    void pushViewController(
        const std::shared_ptr<ViewController> &controller, bool animated = true, Completion completion = {}
    );

    std::shared_ptr<ViewController> popViewController(bool animated = true, Completion completion = {});

    std::vector<std::shared_ptr<ViewController>> popToViewController(
        const std::shared_ptr<ViewController> &controller, bool animated = true, Completion completion = {}
    );

    std::vector<std::shared_ptr<ViewController>>
    popToRootViewController(bool animated = true, Completion completion = {});

    protected:
    void viewDidLoad() override;

    void viewWillAppear(bool animated) override;

    void viewDidAppear(bool animated) override;

    void viewWillDisappear(bool animated) override;

    void viewDidDisappear(bool animated) override;

    std::shared_ptr<View> transitionContainerView() override;

    void viewWillLayoutSubviews() override;

    void viewSafeAreaInsetsDidChange() override;

    void traitCollectionDidChange(const TraitCollection &previous) override;

    void viewControllerTransitionWillBegin(const TransitionContext &context) override;

    void viewControllerTransitionWillComplete(const TransitionContext &context, bool completed) override;

    std::vector<std::shared_ptr<ViewController>> childrenForAppearanceForwarding() const override;

    private:
    friend class TabBarController;
    friend class NavigationInteractionController;
    friend class detail::ZoomInteraction;
    friend class detail::navigationController::LargeTitleScrollObserver;

    // MARK: Large titles
    // The bar folds its large title row as the top controller's content scroll view scrolls up,
    // updating the top bar frame to match the scroll offset.

    // Whether the controller shows a large title: the bar prefers them, the height is not compact,
    // and its item's display mode (Automatic follows the item below) allows one.
    bool showsLargeTitle(const std::shared_ptr<ViewController> &controller) const;

    void updateLargeTitle();

    // Tells the top controller's content scroll view where the bar covers its top edge.
    void updateTopEdgeBar();

    // A tab bar at the top is where the inline title goes, `width` points in the middle.
    void setInlineTitleCovered(bool covered, double width = 0);

    void largeTitleScrollViewDidScroll(ScrollView &scrollView);

    void largeTitleScrollViewWillEndDragging(ScrollView &scrollView, lightmorph::Point &target);

    // The ranges a release of the tracked scroll view may settle in beyond its content, so short content
    // can fold the large title and bring it back (the scroll observer's answers).
    EdgeInsets revealableContentPaddingForObservedScrollView(
        ScrollView &scrollView, bool includeContentWithCollapsedAffinity
    );

    EdgeInsets collapsableContentPaddingForObservedScrollView(ScrollView &scrollView);

    // Whether the top controller's content scroll view takes the bar into its content inset, so
    // the bar can snap and pad it.
    bool
    insetsOfTopViewControllerScrollViewAutomaticallyAdjustedForLargeTitleView(ScrollView &scrollView) const;

    // The title a controller's large title shows: its item's, else its own.
    std::string largeTitleText(ViewController &controller) const;

    // Sets the large title row's height. When the row appears or folds away during an interactive
    // scroll, the titles animate; `speed` is how fast the content moves then, in points per second.
    // `velocity`: the observed scroll view's vertical velocity in points per second. `hiddenSearch` is how
    // much of the room of a search that hides the content has.
    void applyLargeTitleHeight(double height, double velocity, double hiddenSearch);

    // The large title's height at rest, or none without one.
    double titleRange() const;

    void setLargeTitleInteractiveScroll(ScrollView &scrollView, bool interactive);

    // Sets the top item's scroll edge progress from its observed content scroll view.
    void updateManualScrollEdgeAppearanceProgress(ScrollView &scrollView, NavigationItem &item);

    // Makes the controller the one whose large title shows (null for none). The previous
    // controller's title stays in its content while a transition moves it away.
    void setLargeTitleController(const std::shared_ptr<ViewController> &controller);

    // Returns the bar height proposed by the content scroll view's current offset.
    double possibleTopViewsHeightBasedOnContentOffsetForScrollView(const ScrollView &scrollView);

    // Computes the bar height a push or pop lays out for the incoming controller whose content
    // scroll view is `scrollView`.
    double calculateTopViewFramesFromLayoutHeights(const ScrollView *scrollView);

    // Measures the large title row at rest again for the bar's traits and width.
    void reloadLargeTitleRestingHeight();

    std::shared_ptr<detail::navigationController::LargeTitleScrollObserver> largeTitleObserver_;
    std::shared_ptr<detail::navigationController::LargeTitleView> largeTitleView_;
    std::shared_ptr<detail::navigationController::LargeTitleView> outgoingLargeTitleView_;
    std::weak_ptr<ScrollView> largeTitleScrollView_;
    std::weak_ptr<ViewController> largeTitleController_;
    double largeTitleHeight_ = 0;
    // The controllers of the stack that have not shown a large title since the split view context last
    // changed, or that left with it unfolded (updateLargeTitle).
    std::vector<std::weak_ptr<ViewController>> largeTitleUnfoldingControllers_;
    // The large title row's height at rest the bar lays its item out with (the item layout's cached
    // layout heights), and the bar width it was measured at.
    double largeTitleRestingHeight_ = 0;
    double largeTitleLayoutWidth_ = -1;
    bool updatingLargeTitle_ = false;
    bool largeTitleInteractive_ = false;
    // Set while the bar unfolds its large title during an interactive scroll.
    bool animatesTopEdgeBar_ = false;
    bool inlineTitleCovered_ = false;
    double coveredWidth_ = 0;

    lightmorph::Rect frameForChild(const std::shared_ptr<ViewController> &controller);

    // Places the toolbar with the top controller's items.
    void layoutToolbar();

    // How much of the bottom the toolbar covers.
    double toolbarCoverage();

    // Hosts the search of the top controller's navigation item.
    void updateSearch();

    // Leaves the search to another host, or its place to the next one.
    void releaseSearch(const std::shared_ptr<SearchController> &next = nullptr);

    bool fadesSearch();

    void layoutSearch();

    // Whether the search floats at the bottom, as an integrated one does on a phone.
    // shortcut: with a tab bar or a toolbar's items there it stays below the title, until a toolbar can have
    // the field among its items.
    bool searchFloats() const;

    // Whether it is a button until it is active, wherever it is.
    bool searchIsButton() const;

    // Whether a phone's is in the bar until it is active, and in the bar's place then.
    bool searchOpensFromBar() const;

    // Whether the search is at the end of the navigation bar's row, as an integrated one is elsewhere.
    bool searchJoinsBar() const;

    // Whether that one is a button, which grows into the field: a tab bar in the middle leaves it no room.
    bool searchCollapses();

    // Whether it is active, and the tab bar at the top makes room for it.
    bool searchTakesTopBar() const;

    void layoutSearchButton(const lightmorph::Rect *frame);

    // Of a floating search, from the bottom of the view.
    double floatingSearchMargin();

    // The height that the search bar takes below the navigation bar, and the one it has there while it is
    // whole.
    double searchCoverage() const;

    double searchRoom() const;

    // Whether the content takes that room as it scrolls.
    bool searchHides() const;

    // How much of the bottom the toolbar or the floating search covers.
    double bottomCoverage();

    // Its search, or the one that the tab bar has for the top controller.
    std::shared_ptr<SearchController> shownSearch() const;

    // Whether that one is at the bottom, and only its scopes at the top.
    bool searchIsAtBottom() const;

    // Where the scopes of the search go, whether it shows them or not.
    lightmorph::Rect scopeRow();

    // The room above the search while it takes the bar's place.
    double searchTop();

    // While the search is active, whether its bar takes the navigation bar's place.
    bool searchReplacesBar() const;

    // The height below the top safe area that the bars cover.
    double topBarsHeight(lightmorph::Size size);

    bool canBeginInteractivePop() const;
    void beginInteractivePop();

    void updateNavigationItems(bool transitioning);

    void changeStack(
        std::vector<std::shared_ptr<ViewController>> controllers,
        bool animated,
        TransitionOperation operation,
        Completion completion,
        bool loadsView = true
    );
    std::vector<std::shared_ptr<ViewController>> stack_;
    std::vector<std::shared_ptr<ViewController>> previousStack_;
    std::weak_ptr<NavigationControllerDelegate> delegate_;
    std::shared_ptr<NavigationBar> navigationBar_;
    std::shared_ptr<Toolbar> toolbar_;
    std::shared_ptr<ScrollEdgeElementContainerInteraction> toolbarElements_;
    std::shared_ptr<ScrollEdgeElementContainerInteraction> searchElements_;
    bool toolbarHidden_ = true;
    std::shared_ptr<SearchController> search_;
    std::shared_ptr<Button> searchButton_;
    std::shared_ptr<View> contentView_;
    std::shared_ptr<NavigationInteractionController> interaction_;
    std::shared_ptr<ViewController> appearanceTop_;
    bool navigationBarHidden_ = false;
    // The layout direction the transitions and pop gestures were last configured for.
    bool shouldReverseLayoutDirection_ = false;
    bool startingInteractivePop_ = false;
    bool changing_ = false;
};
} // namespace morphglass
