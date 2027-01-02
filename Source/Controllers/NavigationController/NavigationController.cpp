//
//  Created by ktiays on 2026/9/22.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include "Morphglass/Interactions/ScrollEdgeElementContainerInteraction/ScrollEdgeElementContainerInteraction.h"
#include "Morphglass/Controllers/SearchController/SearchController.h"
#include "Morphglass/Controllers/TabBarController/TabBarController.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/SearchBar/SearchBar.h"
#include "Morphglass/Views/Toolbar/Toolbar.h"
#include "Source/Application/Internal/TelevisionMeasures.h"
#include "Source/Controllers/Transition/Internal/DefaultTransitionAnimator.h"
#include "Source/Controllers/NavigationController/Internal/LargeTitleView.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Controllers/Transition/TransitionCoordinator.h"
#include "Source/Controllers/NavigationController/Internal/NavigationInteractionController.h"
#include "Source/Controllers/NavigationController/Internal/NavigationTransitionAnimator.h"
#include "Source/Views/NavigationBar/Internal/LargeTitlePresentation.h"
#include "Morphglass/Controllers/Presentation/PopoverPresentationController.h"
#include "Morphglass/Controllers/Presentation/SheetPresentationController.h"
#include "Source/Controllers/Transition/Internal/TransitionView.h"
#include <algorithm>
#include <numbers>
#include <optional>
#include <stdexcept>
#include <unordered_set>

namespace morphglass {
namespace {
// Around the search bar: its sides, the room below it, and the one above it while it takes the bar's place.
constexpr double searchMargin = 16;
constexpr double searchBottomSpacing = 10;
constexpr double searchTopSpacing = 5;
// How much wider it is while it is active.
constexpr double activeSearchGrowth = 40;
// Of the row that the scopes of a search have below it, or below the bar if it is not there.
constexpr double scopeRowHeight = 36;
// How far a television's search goes with the content until it is gone.
constexpr double televisionSearchFade = 60;
// Of what is as high as the buttons of a bar, for its symbol or its text.
constexpr double searchSymbolShare = 17.0 / 44;
// The most that the bottom of a screen keeps for itself; more than that is the keyboard's.
constexpr double homeIndicatorHeight = 34;
// The room below the toolbar's glass on a display without a safe area there.
constexpr double toolbarMargin = 21;
// The one on a display with it, whose corners the glass follows, with what it is further from the sides for
// it.
constexpr double toolbarScreenMargin = 28;
constexpr double toolbarSideMargin = 12;
// On a phone on its side.
constexpr double compactToolbarMargin = 24;
constexpr double compactSearchWidth = 594;
// Between a floating field and the keyboard, and between it and the sides while the keyboard is there.
constexpr double keyboardSpacing = 8;
// Between the toolbar and the content that ends above it.
constexpr double toolbarSpacing = 10;

constexpr double padToolbarMargin = 20;

bool isPad(const View &view) {
    return view.traitCollection().userInterfaceIdiom == UserInterfaceIdiom::Pad;
}

bool isPhoneOnItsSide(const View &view) {
    return view.traitCollection().userInterfaceIdiom == UserInterfaceIdiom::Phone &&
           view.traitCollection().verticalSizeClass == UserInterfaceSizeClass::Compact &&
           std::max(view.safeAreaInsets().left, view.safeAreaInsets().right) > 0;
}

double toolbarBottomMargin(const View &view) {
    if (isPad(view)) {
        return padToolbarMargin;
    }
    if (isPhoneOnItsSide(view)) {
        return compactToolbarMargin;
    }
    return view.safeAreaInsets().bottom > 0 ? toolbarScreenMargin : toolbarMargin;
}
} // namespace

namespace {
// The bar's height without a large title: its 54-point content row, the minimum of the intrinsic height
// range.
double barRowHeight(const ViewController &controller) {
    return detail::isTelevision(controller.traitCollection()) ? detail::television::navigationBarHeight : 54;
}
} // namespace

std::shared_ptr<ViewController> NavigationController::topViewController() const {
    return stack_.empty() ? nullptr : stack_.back();
}

std::shared_ptr<ViewController> NavigationController::visibleViewController() const {
    if (auto presented = presentedViewController()) {
        if (auto navigation = std::dynamic_pointer_cast<NavigationController>(presented)) {
            return navigation->visibleViewController();
        }
        return presented;
    }
    return topViewController();
}

std::shared_ptr<ViewController> NavigationController::childForHomeIndicatorAutoHidden() const {
    return topViewController();
}

std::shared_ptr<NavigationBar> NavigationController::navigationBar() {
    if (!navigationBar_) {
        navigationBar_ = std::make_shared<NavigationBar>();
        navigationBar_->managed_ = true;
        auto weakSelf = std::weak_ptr(std::static_pointer_cast<NavigationController>(shared_from_this()));
        navigationBar_->backAction_ = [weakSelf] {
            if (auto self = weakSelf.lock(); self && !self->changing_ && !self->isTransitioning()) {
                self->popViewController();
            }
        };
        // Back menu selections pop with animation to the controller that owns the chosen item.
        navigationBar_->popToItemAction_ = [weakSelf](const std::shared_ptr<NavigationItem> &item) {
            const auto self = weakSelf.lock();
            if (!self || self->changing_ || self->isTransitioning()) {
                return;
            }
            for (const auto &controller : self->stack_) {
                if (controller->navigationItem() == item) {
                    self->popToViewController(controller, true);
                    return;
                }
            }
        };
        updateNavigationItems(false);
    }
    return navigationBar_;
}

void NavigationController::updateNavigationItems(bool transitioning) {
    if (!navigationBar_) {
        return;
    }
    std::vector<std::shared_ptr<NavigationItem>> items;
    for (const auto &controller : stack_) {
        items.push_back(controller->navigationItem());
    }

    navigationBar_->setManagedItems(std::move(items), transitioning);
}

void NavigationController::viewDidLoad() {
    ViewController::viewDidLoad();

    view()->setClipsToBounds(true);

    auto content = std::make_shared<TransitionView>();

    const auto weakSelf = std::weak_ptr(std::static_pointer_cast<NavigationController>(shared_from_this()));

    content->childFrame_ = [weakSelf](const auto &controller) {
        auto self = weakSelf.lock();
        return self ? self->frameForChild(controller) : lightmorph::Rect{};
    };
    contentView_ = content;
    contentView_->setClipsToBounds(true);

    view()->addSubview(contentView_);

    view()->addSubview(navigationBar());
    view()->addSubview(toolbar());

    if (auto top = topViewController()) {
        contentView_->addSubview(top->view());
    }
    if (!interaction_) {
        interaction_ = std::make_shared<NavigationInteractionController>(
            std::static_pointer_cast<NavigationController>(shared_from_this())
        );
    }
    interaction_->attach(view());
    shouldReverseLayoutDirection_ =
        view()->effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    interaction_->setShouldReverseLayoutDirection(shouldReverseLayoutDirection_);

    viewWillLayoutSubviews();
}

std::shared_ptr<View> NavigationController::transitionContainerView() {
    view();

    return contentView_;
}

std::shared_ptr<ScreenEdgePanGestureRecognizer> NavigationController::interactivePopGestureRecognizer() {
    view();

    return interaction_->gestureRecognizer();
}

std::shared_ptr<PanGestureRecognizer> NavigationController::interactiveContentPopGestureRecognizer() {
    view();
    return interaction_->contentGestureRecognizer();
}

bool NavigationController::canBeginInteractivePop() const {
    if (changing_ || isTransitioning() || presentedViewController() || navigationBarHidden_ ||
        stack_.size() < 2 || appearanceState() != AppearanceState::Appeared) {
        return false;
    }
    // A touch owned by a bar button's menu does not initiate an interactive pop.
    if (navigationBar_ && navigationBar_->barButtonOwnsTouch()) {
        return false;
    }
    const auto item = stack_.back()->navigationItem();

    return !item->hidesBackButton() &&
           (item->leftBarButtonItems().empty() || item->leftItemsSupplementBackButton());
}

void NavigationController::beginInteractivePop() {
    if (!canBeginInteractivePop()) {
        return;
    }
    if (navigationBar_) {
        navigationBar_->cancelPlatterFlexContacts();
    }
    startingInteractivePop_ = true;
    try {
        popViewController(true);
    } catch (...) {
        startingInteractivePop_ = false;
        throw;
    }
    startingInteractivePop_ = false;
}

std::shared_ptr<Toolbar> NavigationController::toolbar() {
    if (!toolbar_) {
        toolbar_ = std::make_shared<Toolbar>();
        toolbar_->belongsToController_ = true;
        toolbar_->setShown(!toolbarHidden_, false);
    }
    return toolbar_;
}

void NavigationController::setToolbarHidden(bool hidden, bool animated) {
    if (hidden == toolbarHidden_) {
        return;
    }
    toolbarHidden_ = hidden;
    if (isViewLoaded()) {
        View::performWithoutAnimation([this] { layoutToolbar(); });
    }
    toolbar()->setShown(!hidden, animated);
    if (!isViewLoaded()) {
        return;
    }
    if (animated) {
        View::animateSpring(0.4, 0, 0, 0, {}, [this] {
            if (const auto top = topViewController(); top && top->isViewLoaded()) {
                frameForChild(top);
            }
        });
    } else {
        view()->setNeedsLayout();
    }
}

double NavigationController::toolbarCoverage() {
    if (toolbarHidden_ || !toolbar_) {
        return 0;
    }
    return toolbar_->sizeThatFits(view()->bounds().size).height + toolbarBottomMargin(*view()) +
           toolbarSpacing;
}

void NavigationController::layoutToolbar() {
    const auto top = topViewController();
    if (top && top->toolbarItems() != toolbar_->items()) {
        toolbar_->setItems(top->toolbarItems(), !toolbarHidden_);
    }
    const auto size = view()->bounds().size;
    const double height = toolbar_->sizeThatFits(size).height;
    const double side = view()->safeAreaInsets().bottom > 0 && !isPad(*view()) ? toolbarSideMargin : 0;
    toolbar_->setFrame(
        {side, size.height - toolbarBottomMargin(*view()) - height, size.width - 2 * side, height}
    );
    if (!toolbarElements_) {
        toolbarElements_ = std::make_shared<ScrollEdgeElementContainerInteraction>();
        toolbar_->addInteraction(toolbarElements_);
    }
    const bool shows = !toolbarHidden_ && !toolbar_->items().empty();
    toolbarElements_->setScrollView(
        shows && top && top->isViewLoaded() ? top->contentOrObservableScrollView(ScreenEdge::Bottom) : nullptr
    );
}

bool NavigationController::searchReplacesBar() const {
    const auto search = shownSearch();
    return search && search->isActive() && search->hidesNavigationBarDuringPresentation() &&
           !searchJoinsBar();
}

std::shared_ptr<SearchController> NavigationController::shownSearch() const {
    if (search_) {
        return search_;
    }
    const auto tabs = tabBarController();
    const auto top = topViewController();
    return tabs && top && tabs->search_ == top->navigationItem()->searchController() ? tabs->search_
                                                                                     : nullptr;
}

bool NavigationController::searchIsAtBottom() const {
    return shownSearch() != search_ || searchFloats();
}

bool NavigationController::searchFloats() const {
    const auto top = topViewController();
    if (!search_ || !top || traitCollection().userInterfaceIdiom != UserInterfaceIdiom::Phone) {
        return false;
    }
    const auto item = top->navigationItem();
    return item->preferredSearchBarPlacement() != SearchBarPlacement::Stacked &&
           item->searchBarPlacementAllowsToolbarIntegration() && toolbarHidden_ && !tabBarController();
}

bool NavigationController::searchIsButton() const {
    const auto top = topViewController();
    return search_ && top &&
           top->navigationItem()->preferredSearchBarPlacement() == SearchBarPlacement::IntegratedButton;
}

bool NavigationController::searchOpensFromBar() const {
    const auto top = topViewController();
    if (!search_ || !top || traitCollection().userInterfaceIdiom != UserInterfaceIdiom::Phone ||
        searchFloats()) {
        return false;
    }
    const auto item = top->navigationItem();
    return searchIsButton() || (item->preferredSearchBarPlacement() != SearchBarPlacement::Stacked &&
                                !item->searchBarPlacementAllowsToolbarIntegration());
}

bool NavigationController::searchJoinsBar() const {
    const auto top = topViewController();
    const auto traits = traitCollection();
    if (!search_ || !top || detail::isTelevision(traits)) {
        return false;
    }
    if (traits.userInterfaceIdiom == UserInterfaceIdiom::Phone) {
        // While it is active it takes the place of the bar.
        return searchOpensFromBar() && !search_->isActive();
    }
    const auto placement = top->navigationItem()->preferredSearchBarPlacement();
    return placement == SearchBarPlacement::Integrated || searchIsButton() ||
           (placement == SearchBarPlacement::Automatic &&
            traits.horizontalSizeClass == UserInterfaceSizeClass::Regular);
}

bool NavigationController::searchCollapses() {
    if (searchIsButton()) {
        return !search_->isActive();
    }
    if (traitCollection().userInterfaceIdiom == UserInterfaceIdiom::Phone) {
        // Only a phone on its side has room for the field.
        return searchJoinsBar() && traitCollection().verticalSizeClass != UserInterfaceSizeClass::Compact;
    }
    const double room =
        (view()->bounds().size.width - coveredWidth_) / 2 - navigationBar_->itemMargins().right;
    return inlineTitleCovered_ && searchJoinsBar() && !search_->isActive() &&
           room < navigationBar_->searchWidth() + searchMargin;
}

bool NavigationController::searchTakesTopBar() const {
    return inlineTitleCovered_ && searchJoinsBar() && search_->isActive();
}

void NavigationController::layoutSearchButton(const lightmorph::Rect *frame) {
    const bool collapsed = frame && searchCollapses();
    if (!frame || (!collapsed && !searchButton_)) {
        if (const auto previous = std::exchange(searchButton_, nullptr)) {
            previous->removeFromSuperview();
        }
        return;
    }
    const double side = frame->size.height;
    const bool rtl =
        view()->effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    View::performWithoutAnimation([&] {
        if (!searchButton_) {
            searchButton_ = std::make_shared<Button>();
            auto configuration = ButtonConfiguration::glass();
            configuration.image = Image::systemNamed(
                "magnifyingglass",
                ImageSymbolConfiguration::withPointSize(
                    side * searchSymbolShare, ImageSymbolWeight::Medium, ImageSymbolScale::Large
                )
            );
            configuration.contentInsets = {};
            configuration.foregroundColor = Color::label();
            searchButton_->setConfiguration(std::move(configuration));
            const auto weakSelf =
                std::weak_ptr(std::static_pointer_cast<NavigationController>(shared_from_this()));
            searchButton_->setAction([weakSelf](const auto &) {
                if (const auto self = weakSelf.lock(); self && self->search_) {
                    self->search_->setActive(true);
                }
            });
            view()->addSubview(searchButton_);
        }
        // The field opens towards the title from here.
        searchButton_->setFrame(
            {rtl ? frame->origin.x : frame->origin.x + frame->size.width - side, frame->origin.y, side, side}
        );
        // One that is new does not grow from its corner.
        searchButton_->layoutIfNeeded();
    });
    searchButton_->setAlpha(collapsed ? 1 : 0);
    searchButton_->setUserInteractionEnabled(collapsed);
}

double NavigationController::floatingSearchMargin() {
    const double safe = view()->safeAreaInsets().bottom;
    const double rest = toolbarBottomMargin(*view());
    // The keyboard takes it along without a jump.
    return safe > homeIndicatorHeight
               ? std::min(rest + 2 * (safe - homeIndicatorHeight), safe + keyboardSpacing)
               : rest;
}

double NavigationController::searchTop() {
    const auto search = shownSearch();
    const bool empty = searchIsAtBottom() && !search->searchBar()->hasScopes();
    return view()->safeAreaInsets().top > 0 || empty ? 0 : searchTopSpacing;
}

double NavigationController::searchCoverage() const {
    const double room = searchRoom();
    return searchHides() ? std::max(0.0, room - search_->hiddenRoom_) : room;
}

double NavigationController::searchRoom() const {
    const auto search = shownSearch();
    if (!search || navigationBarHidden_) {
        return 0;
    }
    const auto &bar = search->searchBar();
    // A television's bar has them itself.
    const double scopes = bar->hasScopes() && !detail::isTelevision(traitCollection()) ? scopeRowHeight : 0;
    return searchIsAtBottom() || searchJoinsBar()
               ? scopes
               : bar->sizeThatFits(contentView_->bounds().size).height + searchBottomSpacing + scopes;
}

bool NavigationController::searchHides() const {
    const auto top = topViewController();
    const auto scrollView = largeTitleScrollView_.lock();
    // On a television it goes with the content instead.
    return top && scrollView && search_ && !detail::isTelevision(traitCollection()) &&
           !navigationBarHidden_ && !searchFloats() && !searchJoinsBar() && !search_->isActive() &&
           top->navigationItem()->hidesSearchBarWhenScrolling() &&
           insetsOfTopViewControllerScrollViewAutomaticallyAdjustedForLargeTitleView(*scrollView);
}

double NavigationController::bottomCoverage() {
    if (!searchFloats()) {
        return toolbarCoverage();
    }
    return floatingSearchMargin() + search_->searchBar()->sizeThatFits({}).height + toolbarSpacing;
}

double NavigationController::topBarsHeight(lightmorph::Size size) {
    if (navigationBarHidden_) {
        return 0;
    }
    return (searchReplacesBar() ? searchTop() : navigationBar_->sizeThatFits(size).height) + searchCoverage();
}

lightmorph::Rect NavigationController::scopeRow() {
    const auto bounds = view()->bounds();
    const auto safe = view()->safeAreaInsets();
    const auto search = shownSearch();
    const double usual = systemMinimumLayoutMargins().leading;
    const auto margins = searchJoinsBar() || (searchReplacesBar() && isPhoneOnItsSide(*view()))
                             ? navigationBar_->itemMargins()
                             : EdgeInsets{0, usual, 0, usual};
    // It follows a large title that stretches past its height.
    const double stretch =
        searchReplacesBar() ? 0 : std::max(0.0, largeTitleHeight_ - largeTitleRestingHeight_);
    const double scopes =
        search && search->searchBar()->hasScopes() && !detail::isTelevision(traitCollection())
            ? scopeRowHeight
            : 0;
    return {
        safe.left + margins.left,
        safe.top + topBarsHeight(bounds.size) + stretch - scopes,
        std::max(0.0, bounds.size.width - safe.left - safe.right - margins.left - margins.right),
        scopeRowHeight
    };
}

void NavigationController::updateSearch() {
    const auto top = topViewController();
    const auto tabs = tabBarController();
    if (tabs) {
        tabs->updateSearch();
        tabs->updateScrollObserver();
    }
    // The search of a search tab is in the tab bar.
    const bool own = top && !navigationBarHidden_ && !(tabs && tabs->hostsSearch(*top));
    const auto next = own ? top->navigationItem()->searchController() : nullptr;
    if (top) {
        // Setting another search lays the controller's view out again.
        top->navigationItem()->observe(view());
    }
    if (next == search_) {
        return;
    }
    releaseSearch(next);
    search_ = next;
    if (!search_) {
        layoutSearchButton(nullptr);
        return;
    }
    top->addChild(search_);
    contentView_->addSubview(search_->view());
    search_->didMoveToParent(top);
    const std::shared_ptr<View> bar = search_->searchBar();
    view()->addSubview(bar);
    const auto weak = std::weak_ptr(std::static_pointer_cast<NavigationController>(shared_from_this()));
    search_->layout_ = [weak] {
        if (const auto navigation = weak.lock()) {
            const auto scrollView = navigation->largeTitleScrollView_.lock();
            if (navigation->search_ && !navigation->search_->isActive() && scrollView) {
                // The content may have scrolled meanwhile.
                const double scrolled =
                    scrollView->contentOffset().y + scrollView->adjustedContentInset().top_;
                navigation->search_->hiddenRoom_ = scrolled > 0 ? navigation->searchRoom() : 0;
            }
            navigation->view()->setNeedsLayout();
            navigation->view()->layoutIfNeeded();
            if (const auto tabs = navigation->tabBarController(); tabs && tabs->isViewLoaded()) {
                tabs->layoutBars();
            }
        }
    };
    const bool fades = fadesSearch();
    View::performWithoutAnimation([&] {
        bar->setAlpha(1);
        layoutSearch();
        bar->setAlpha(fades ? 0 : bar->alpha());
        bar->layoutIfNeeded();
    });
    if (fades) {
        View::animate(0.2, 0, {}, [this, bar] {
            bar->setAlpha(searchJoinsBar() && searchCollapses() ? 0 : 1);
        });
    }
}

bool NavigationController::fadesSearch() {
    // During a push or a pop one bar fades into the other.
    return changing_ && view()->window();
}

void NavigationController::releaseSearch(const std::shared_ptr<SearchController> &next) {
    const auto previous = std::exchange(search_, nullptr);
    if (!previous) {
        return;
    }
    previous->layout_ = nullptr;
    previous->setActive(false, false);
    previous->view()->removeFromSuperview();
    previous->removeFromParent();
    const std::shared_ptr<View> bar = previous->searchBar();
    if (!fadesSearch()) {
        bar->removeFromSuperview();
        return;
    }
    View::animate(
        0.2,
        0,
        {},
        [bar] { bar->setAlpha(0); },
        [bar, next, weak = std::weak_ptr(view())](bool) {
            // Another navigation controller may have taken it meanwhile.
            if (bar->superview() == weak.lock() && (!next || bar != next->searchBar())) {
                bar->removeFromSuperview();
            }
        }
    );
}

void NavigationController::layoutSearch() {
    double reserve = 0;
    if (!search_) {
        navigationBar_->setTrailingReserve(reserve);
        return;
    }
    const auto bounds = view()->bounds();
    const auto safe = view()->safeAreaInsets();
    const bool floats = searchFloats();
    const auto bar = search_->searchBar();
    bar->setFloating(floats);
    if (!searchElements_) {
        searchElements_ = std::make_shared<ScrollEdgeElementContainerInteraction>();
    }
    if (searchElements_->view() != bar) {
        bar->addInteraction(searchElements_);
    }
    const auto top = topViewController();
    searchElements_->setScrollView(
        floats && top->isViewLoaded() ? top->contentOrObservableScrollView(ScreenEdge::Bottom) : nullptr
    );
    if (!top->navigationItem()->hidesSearchBarWhenScrolling()) {
        // It also shows when it begins to hide, until the content scrolls.
        search_->hiddenRoom_ = 0;
    }
    const bool joins = searchJoinsBar();
    search_->joinsBar_ = joins;
    const double height = joins ? navigationBar_->itemHeight() : bar->sizeThatFits(bounds.size).height;
    bar->searchTextField()->setBarPointSize((joins ? height : 44) * searchSymbolShare);
    bar->wholeHeight_ = joins ? std::optional(height) : std::nullopt;
    const auto scopes = scopeRow();
    const double bottom =
        floats ? bounds.size.height - floatingSearchMargin() : scopes.origin.y - searchBottomSpacing;
    double left = scopes.origin.x;
    double room = scopes.size.width;
    if (floats) {
        const double rest = searchMargin + (safe.bottom > 0 ? toolbarSideMargin : 0);
        const double margin =
            std::max(keyboardSpacing, rest - std::max(0.0, safe.bottom - homeIndicatorHeight));
        left = safe.left + margin;
        room = std::max(0.0, bounds.size.width - left - safe.right - margin);
        if (isPhoneOnItsSide(*view()) && room > compactSearchWidth) {
            left += (room - compactSearchWidth) / 2;
            room = compactSearchWidth;
        }
    }
    lightmorph::Rect frame;
    if (joins) {
        const bool collapsed = searchCollapses();
        const double width =
            collapsed
                ? height
                : std::min(
                      navigationBar_->searchWidth() + (search_->isActive() ? activeSearchGrowth : 0), room / 2
                  );
        const bool rtl =
            view()->effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
        frame = {rtl ? left : left + room - width, safe.top, width, height};
        bar->setFrame(frame);
        if (collapsed || searchButton_) {
            bar->setAlpha(collapsed ? 0 : 1);
        }
        layoutSearchButton(&frame);
        reserve = width;
    } else {
        // Its top stays where it is while it hides.
        const double shown = std::max(0.0, height - (searchHides() ? search_->hiddenRoom_ : 0));
        frame = {left, bottom - shown, room, shown};
        if (detail::isTelevision(traitCollection())) {
            const auto scrollView = largeTitleScrollView_.lock();
            const double scrolled =
                scrollView ? scrollView->contentOffset().y + scrollView->adjustedContentInset().top_ : 0;
            frame.origin.y -= std::max(0.0, scrolled);
            // It is gone before it is over the title.
            bar->setAlpha(std::clamp(1 - scrolled / televisionSearchFade, 0.0, 1.0));
        }
        if (floats && searchCollapses()) {
            // The field is the button: it opens to both sides of it.
            frame = {left + (room - height) / 2, bottom - height, height, height};
        }
        bar->setFrame(frame);
        if (searchButton_) {
            bar->setAlpha(1);
        }
        layoutSearchButton(nullptr);
    }
    bar->setCollapsed(floats && searchCollapses());
    // Out of the bar whose row it is in.
    bar->setScopeRow(
        {scopes.origin.x - frame.origin.x,
         scopes.origin.y - frame.origin.y,
         scopes.size.width,
         scopes.size.height},
        joins ? scopeRowHeight : 0
    );
    navigationBar_->setTrailingReserve(reserve);
    if (contentView_->subviews().back() != search_->view()) {
        contentView_->addSubview(search_->view());
    }
    search_->view()->setFrame(contentView_->bounds());
    search_->setContentOverlayInsets(
        {safe.top + topBarsHeight(bounds.size),
         safe.left,
         std::max(safe.bottom, bottomCoverage()),
         safe.right}
    );
}

void NavigationController::setNavigationBarHidden(bool hidden) {
    navigationBarHidden_ = hidden;
    if (isViewLoaded()) {
        view()->setNeedsLayout();
    }
}

std::vector<std::shared_ptr<ViewController>> NavigationController::childrenForAppearanceForwarding() const {
    return {};
}

void NavigationController::viewWillAppear(bool animated) {
    appearanceTop_ = topViewController();

    if (appearanceTop_) {
        appearanceTop_->beginAppearanceTransition(true, animated);
        if (auto delegate = delegate_.lock()) {
            delegate->willShow(*this, appearanceTop_, animated);
        }
    }
}

void NavigationController::viewDidAppear(bool animated) {
    auto appeared = std::move(appearanceTop_);

    if (appeared) {
        appeared->endAppearanceTransition();
        if (auto delegate = delegate_.lock()) {
            delegate->didShow(*this, appeared, animated);
        }
    }
}

void NavigationController::viewWillDisappear(bool animated) {
    appearanceTop_ = topViewController();

    if (appearanceTop_) {
        appearanceTop_->beginAppearanceTransition(false, animated);
    }
}

void NavigationController::viewDidDisappear(bool) {
    auto disappeared = std::move(appearanceTop_);

    if (disappeared) {
        disappeared->endAppearanceTransition();
    }
}

lightmorph::Rect NavigationController::frameForChild(const std::shared_ptr<ViewController> &controller) {
    // A push or pop switches the bar to the new top's large title state before the child is placed.
    if (controller == topViewController()) {
        updateSearch();
        updateLargeTitle();
    }
    auto frame = contentView_->bounds();

    const auto inherited = view()->safeAreaInsets();

    const double height = inherited.top + topBarsHeight(frame.size);
    const bool extendsTop = (static_cast<unsigned>(controller->edgesForExtendedLayout()) & 1) != 0;
    const bool overlays =
        extendsTop && (navigationBar_->isTranslucent() || controller->extendedLayoutIncludesOpaqueBars());
    controller->setContentOverlayInsets(
        {overlays ? height : 0, inherited.left, std::max(inherited.bottom, bottomCoverage()), inherited.right}
    );
    if (!overlays) {
        frame.origin.y += height;
        frame.size.height = std::max(0.0, frame.size.height - height);
    }
    if (controller->isViewLoaded()) {
        controller->updateContentScrollViewsForNavigation(navigationBar_->isTranslucent());
    }
    return frame;
}

void NavigationController::viewWillLayoutSubviews() {
    if (!contentView_) {
        return;
    }
    const auto presentation = activePresentation();
    const bool inSheet = std::dynamic_pointer_cast<SheetPresentationController>(presentation) ||
                         std::dynamic_pointer_cast<PopoverPresentationController>(presentation);
    // The buttons of a sheet are as far from its top as from its sides.
    setMinimumTopInset(inSheet && !navigationBarHidden_ ? navigationBar_->itemMargins().left : 0);
    // Interactive and animated transitions follow the container view's effective layout direction.
    // Layout direction changes trigger a relayout; an in-flight transition keeps its initial direction.
    const bool reverse =
        view()->effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    if (reverse != shouldReverseLayoutDirection_ && !isTransitioning() && !changing_) {
        shouldReverseLayoutDirection_ = reverse;
        interaction_->setShouldReverseLayoutDirection(reverse);
    }
    updateSearch();
    updateLargeTitle();
    const auto bounds = view()->bounds();

    const double height = navigationBarHidden_ ? 0 : navigationBar_->sizeThatFits(bounds.size).height;
    navigationBar_->setHidden(navigationBarHidden_);

    // The large title stretches the bar past its unfolded height on overscroll; the children's safe
    // area keeps the unfolded height, so the content rubber-bands back to rest.
    const double stretch = std::max(0.0, largeTitleHeight_ - largeTitleRestingHeight_);
    // An active search takes the bar's place, and the bar leaves through the top.
    const bool replaced = searchReplacesBar();
    navigationBar_->setAlpha(replaced ? 0 : 1);
    if (largeTitleView_) {
        // It may be in the content, which stays.
        largeTitleView_->setAlpha(replaced || largeTitleHeight_ <= 0 ? 0 : 1);
    }
    navigationBar_->setFrame(
        {bounds.origin.x,
         bounds.origin.y + view()->safeAreaInsets().top - (replaced && !searchOpensFromBar() ? height : 0),
         bounds.size.width,
         height + stretch}
    );
    contentView_->setFrame(bounds);
    layoutToolbar();
    layoutSearch();

    if (auto coordinator = transitionCoordinator()) {
        if (auto context = coordinator->context(); context && !context->isCompleted() && changing_) {
            updateTopEdgeBar();
            return;
        }
    }
    if (auto top = topViewController()) {
        top->view()->setFrame(frameForChild(top));
    }
    // The large title spans its scroll view, which now has its frame, and the bar's edge depends on it.
    updateLargeTitle();
    updateTopEdgeBar();
}

void NavigationController::viewSafeAreaInsetsDidChange() {
    ViewController::viewSafeAreaInsetsDidChange();
    if (searchFloats() && view()->window()) {
        // The keyboard comes and goes below it.
        View::animateSpring(0.4, 0, 0, 0, {}, [this] {
            view()->setNeedsLayout();
            view()->layoutIfNeeded();
        });
    }
}

void NavigationController::viewControllerTransitionWillBegin(const TransitionContext &context) {
    if (context.operation() == TransitionOperation::Present ||
        context.operation() == TransitionOperation::Dismiss) {
        return;
    }
    const auto weakBar = std::weak_ptr(navigationBar_);
    if (navigationBar_) {
        navigationBar_->beginButtonTransition(context.initiallyInteractive(), context.isAnimated());
    }
    context.coordinator()->notifyWhenInteractionChanges([weakBar](const auto &current) {
        if (auto bar = weakBar.lock()) {
            bar->endButtonInteraction(current.transitionWasCancelled());
        }
    });
    context.coordinator()->animateAlongsideTransition([weakBar](const auto &current, double progress) {
        if (auto bar = weakBar.lock()) {
            bar->updateButtonInteraction(current.isInteractive());
            bar->setTransitionProgress(progress);
        }
    });
    if (auto delegate = delegate_.lock()) {
        delegate->willShow(*this, context.viewControllerForKey(TransitionKey::To), context.isAnimated());
    }
}

void NavigationController::viewControllerTransitionWillComplete(
    const TransitionContext &context, bool completed
) {
    if (context.operation() != TransitionOperation::Present &&
        context.operation() != TransitionOperation::Dismiss) {
        if (!completed) {
            changePreferredContentSize([this] { stack_ = previousStack_; });
        }
        if (navigationBar_) {
            navigationBar_->completeTransition(completed);
        }
    }
}

void NavigationController::setViewControllers(
    std::vector<std::shared_ptr<ViewController>> controllers, bool animated, Completion completion
) {
    const auto destination = controllers.empty() ? nullptr : controllers.back();

    const auto operation = std::find(stack_.begin(), stack_.end(), destination) == stack_.end()
                               ? TransitionOperation::Push
                               : TransitionOperation::Pop;
    changeStack(std::move(controllers), animated, operation, std::move(completion), false);
}

void NavigationController::pushViewController(
    const std::shared_ptr<ViewController> &controller, bool animated, Completion completion
) {
    auto controllers = stack_;
    controllers.push_back(controller);

    changeStack(std::move(controllers), animated, TransitionOperation::Push, std::move(completion));
}

std::shared_ptr<ViewController>
NavigationController::popViewController(bool animated, Completion completion) {
    if (stack_.size() < 2 || changing_ || isTransitioning()) {
        if (completion) {
            completion(stack_.size() < 2);
        }
        return nullptr;
    }
    auto removed = stack_.back();

    auto controllers = stack_;
    controllers.pop_back();

    changeStack(std::move(controllers), animated, TransitionOperation::Pop, std::move(completion));

    return removed;
}

std::vector<std::shared_ptr<ViewController>> NavigationController::popToViewController(
    const std::shared_ptr<ViewController> &controller, bool animated, Completion completion
) {
    const auto position = std::find(stack_.begin(), stack_.end(), controller);

    if (position == stack_.end() || changing_ || isTransitioning()) {
        if (completion) {
            completion(false);
        }
        return {};
    }
    if (controller == topViewController()) {
        if (completion) {
            completion(true);
        }
        return {};
    }
    std::vector<std::shared_ptr<ViewController>> removed(position + 1, stack_.end());

    std::vector<std::shared_ptr<ViewController>> retained(stack_.begin(), position + 1);

    changeStack(std::move(retained), animated, TransitionOperation::Pop, std::move(completion));

    return removed;
}

std::vector<std::shared_ptr<ViewController>>
NavigationController::popToRootViewController(bool animated, Completion completion) {
    if (stack_.empty()) {
        if (completion) {
            completion(true);
        }
        return {};
    }
    return popToViewController(stack_.front(), animated, std::move(completion));
}

void NavigationController::changeStack(
    std::vector<std::shared_ptr<ViewController>> controllers,
    bool animated,
    TransitionOperation operation,
    Completion completion,
    bool loadsView
) {
    if (changing_ || isTransitioning()) {
        if (completion) {
            completion(false);
        }
        return;
    }
    std::unordered_set<ViewController *> unique;
    for (const auto &controller : controllers) {
        if (!controller || controller.get() == this || !unique.insert(controller.get()).second ||
            (controller->parentViewController() && controller->parentViewController().get() != this) ||
            controller->presentingViewController() || controller->presentedViewController() ||
            controller->isTransitioning() || (!controller->parentViewController() && controller->window())) {
            throw std::invalid_argument("Navigation stack must contain unique unowned controllers");
        }
        for (auto ancestor = parentViewController(); ancestor; ancestor = ancestor->parentViewController()) {
            if (ancestor == controller) {
                throw std::invalid_argument("Navigation cannot contain its ancestor");
            }
        }
    }
    if (controllers == stack_) {
        if (completion) {
            completion(true);
        }
        return;
    }
    animated =
        animated && window() && !window()->isHidden() && appearanceState() == AppearanceState::Appeared;
    auto oldStack = stack_;
    previousStack_ = oldStack;
    auto from = topViewController();

    auto to = controllers.empty() ? nullptr : controllers.back();

    if (to && from != to && to->isViewLoaded() && to->view()->superview()) {
        throw std::invalid_argument("Navigation destination view must be detached");
    }
    if (loadsView) {
        view();
    }
    const bool updatesView = isViewLoaded();

    const bool changesVisibleController = updatesView && from != to;
    changing_ = true;
    for (const auto &controller : controllers) {
        if (!controller->parentViewController()) {
            addChild(controller);
        }
    }
    for (const auto &controller : oldStack) {
        if (std::find(controllers.begin(), controllers.end(), controller) == controllers.end()) {
            controller->willMoveToParent(nullptr);
        }
    }
    changePreferredContentSize([&] { stack_ = controllers; });
    updateNavigationItems(animated && from && to && from != to);

    auto weakSelf = std::weak_ptr<NavigationController>(
        std::static_pointer_cast<NavigationController>(shared_from_this())
    );
    auto finish = [weakSelf,
                   oldStack,
                   controllers,
                   animated,
                   changesVisibleController,
                   completion = std::move(completion)](bool success) {
        auto self = weakSelf.lock();
        if (!self) {
            return;
        }
        self->stack_ = success ? controllers : oldStack;
        const auto discarded = success ? oldStack : controllers;
        for (const auto &controller : discarded) {
            if (std::find(self->stack_.begin(), self->stack_.end(), controller) == self->stack_.end()) {
                if (!success) {
                    controller->willMoveToParent(nullptr);
                }
                // The navigation controller that takes it now, as in a split view that collapses, takes
                // its search too.
                if (self->search_ && self->search_->parentViewController() == controller) {
                    self->releaseSearch(nullptr);
                }
                controller->removeFromParent();
            }
        }
        for (const auto &controller : self->stack_) {
            const auto &previous = success ? oldStack : controllers;
            if (std::find(previous.begin(), previous.end(), controller) == previous.end()) {
                if (!success) {
                    controller->willMoveToParent(self);
                }
                controller->didMoveToParent(self);
            }
        }
        if (self->navigationBar_) {
            self->navigationBar_->completeTransition(success);
            self->updateNavigationItems(false);
        }
        self->previousStack_.clear();
        self->changing_ = false;
        if (self->isViewLoaded()) {
            self->view()->setNeedsLayout();
        }
        if (changesVisibleController && self->topViewController()) {
            if (auto delegate = self->delegate_.lock()) {
                delegate->didShow(*self, self->topViewController(), animated);
            }
        }
        self->setNeedsUpdateOfHomeIndicatorAutoHidden();
        if (completion) {
            completion(success);
        }
    };
    try {
        auto delegate = delegate_.lock();
        if (!updatesView || !from || !to || from == to) {
            if (delegate && changesVisibleController && to) {
                delegate->willShow(*this, to, animated);
            }
            if (updatesView && !from && to) {
                contentView_->addSubview(to->view());
                to->view()->setFrame(frameForChild(to));
                if (appearanceState() == AppearanceState::Appeared) {
                    to->beginAppearanceTransition(true, false);
                    to->endAppearanceTransition();
                }
            }
            if (updatesView && from && !to) {
                const bool appeared = from->appearanceState() == AppearanceState::Appeared;
                if (appeared) {
                    from->beginAppearanceTransition(false, false);
                }
                from->view()->removeFromSuperview();
                if (appeared) {
                    from->endAppearanceTransition();
                }
            }
            finish(true);
            return;
        }
        auto animator = animated && delegate && !startingInteractivePop_
                            ? delegate->animationController(*this, operation, from, to)
                            : nullptr;
        auto interactor = delegate && animator ? delegate->interactionController(*this, animator) : nullptr;
        const auto &zoomed = operation == TransitionOperation::Push ? to : from;
        if (animated && !animator) {
            animator = zoomed->preferredAnimator(operation == TransitionOperation::Push);
            interactor = animator ? zoomed->preferredInteractor() : nullptr;
        }
        const bool zooms = animator && zoomed->preferredTransition();
        if (!animator && !startingInteractivePop_ &&
            traitCollection().accessibilityPrefersCrossFadeTransitions) {
            animator = std::make_shared<DefaultTransitionAnimator>(true);
        }
        if (!animator) {
            animator = std::make_shared<NavigationTransitionAnimator>(shouldReverseLayoutDirection_);
        }
        if (startingInteractivePop_ && !zooms) {
            interactor = interaction_;
        }
        transition(from, to, animated, animator, interactor, finish, operation);
    } catch (...) {
        if (changing_) {
            finish(false);
        }
        throw;
    }
}

void NavigationController::updateTopEdgeBar() {
    // The bar reports its 54-point row, and the search bar below it, to the top controller's content scroll
    // view while the row shows items, with floating elements while the inline title shows. A large title bar
    // hides its title elements while it is unfolded, so without buttons it reports nothing then.
    const auto top = topViewController();
    if (!top || !top->isViewLoaded()) {
        return;
    }
    const auto scrollView = top->contentOrObservableScrollView(ScreenEdge::Top);
    if (!scrollView) {
        return;
    }
    if (navigationBarHidden_ || !scrollView->isDescendantOfView(view())) {
        scrollView->setTopEdgeBar(std::nullopt);
        return;
    }
    // Where the controller puts it: one that begins under the bar has nothing to blur.
    top->view()->layoutIfNeeded();
    // The bar in the scroll view's viewport coordinates.
    const auto viewportTop = scrollView->convertPointToView({0, scrollView->bounds().origin.y}, view());
    const auto barTop = navigationBar_->convertPointToView({0, 0}, view());
    if (!viewportTop || !barTop) {
        return;
    }
    const auto item = top->navigationItem();
    // A change of the item can change what the bar reports; it lays the controller's view out again.
    item->observe(view());
    const bool hasTitle = !item->title().empty() || !top->title().empty() || item->titleView();
    const bool hasButtons = navigationBar_->containerItem_ || !item->leftBarButtonItems().empty() ||
                            !item->rightBarButtonItems().empty() ||
                            (stack_.size() > 1 && !item->hidesBackButton());
    const bool searching = searchReplacesBar();
    const bool showsInlineTitle = searching || (hasTitle && largeTitleHeight_ <= 0);
    ScrollView::TopEdgeBar bar;
    const double height = navigationBar_->bounds().size.height;
    const double search = showsInlineTitle ? searchCoverage() : 0;
    // Where the bar is at rest: a search that takes its place may not have moved it away yet.
    bar.statusBarInset = (searching ? view()->safeAreaInsets().top : barTop->y) - viewportTop->y;
    bar.barHeight = (searching ? searchTop() : height) + search;
    bar.barBottom =
        bar.statusBarInset + (searching ? searchTop() : std::min(height, barRowHeight(*this))) + search;
    // A large title bar with a button reports its row in every state; a titleless bar with only a
    // button does not.
    bar.reportsRow = showsInlineTitle || (hasButtons && hasTitle);
    bar.hasFloatingElements = showsInlineTitle;
    scrollView->setTopEdgeBar(bar, animatesTopEdgeBar_);
}

void NavigationController::setInlineTitleCovered(bool covered, double width) {
    if (covered != inlineTitleCovered_ || width != coveredWidth_) {
        inlineTitleCovered_ = covered;
        coveredWidth_ = width;
        view()->setNeedsLayout();
    }
}

// MARK: - Large titles

bool NavigationController::showsLargeTitle(const std::shared_ptr<ViewController> &controller) const {
    if (!navigationBar_) {
        return false;
    }
    const bool largeTitlesApply = navigationBar_->prefersLargeTitles() &&
                                  !detail::isTelevision(traitCollection()) &&
                                  traitCollection().verticalSizeClass != UserInterfaceSizeClass::Compact;
    std::vector<std::shared_ptr<NavigationItem>> items;
    std::optional<size_t> index;
    for (const auto &entry : stack_) {
        if (entry == controller) {
            index = items.size();
        }
        items.push_back(entry->navigationItem());
    }
    const bool primaryColumn =
        detail::navigationBar::hasSplitViewControllerContextPrimaryColumn(navigationBar_->traitCollection());
    return index &&
           detail::navigationBar::largeTitlePresentation(items, *index, largeTitlesApply, primaryColumn) ==
               detail::navigationBar::LargeTitlePresentation::Large;
}

void NavigationController::setLargeTitleController(const std::shared_ptr<ViewController> &controller) {
    using namespace detail::navigationController;
    if (const auto tracked = largeTitleScrollView_.lock(); tracked && largeTitleObserver_) {
        tracked->removeScrollObserver(largeTitleObserver_);
    }
    largeTitleScrollView_.reset();
    largeTitleInteractive_ = false;
    if (largeTitleView_) {
        // On push, the outgoing large title slides away with its content and stays opaque.
        const auto host = largeTitleView_->superview();
        if (changing_ && host && host != navigationBar_) {
            if (outgoingLargeTitleView_) {
                outgoingLargeTitleView_->removeFromSuperview();
            }
            outgoingLargeTitleView_ = largeTitleView_;
        } else {
            largeTitleView_->removeFromSuperview();
        }
        largeTitleView_.reset();
    }
    if (const auto outgoing = largeTitleController_.lock(); outgoing && largeTitleHeight_ > 0) {
        std::erase_if(largeTitleUnfoldingControllers_, [&](const auto &entry) {
            const auto kept = entry.lock();
            return !kept || kept == outgoing;
        });
        largeTitleUnfoldingControllers_.push_back(outgoing);
    }
    largeTitleController_ = controller;
    if (!controller) {
        largeTitleHeight_ = 0;
        return;
    }
    // The bar adopts the controller's height immediately from its item layout heights and content
    // scroll view offset.
    largeTitleView_ = std::make_shared<LargeTitleView>();
    largeTitleView_->setTitle(largeTitleText(*controller));
    largeTitleRestingHeight_ = largeTitleView_->restingHeight(navigationBar_->traitCollection());
    largeTitleLayoutWidth_ = navigationBar_->bounds().size.width;
    const auto scrollView =
        controller->isViewLoaded() ? controller->contentOrObservableScrollView(ScreenEdge::Top) : nullptr;
    largeTitleHeight_ = calculateTopViewFramesFromLayoutHeights(scrollView.get()) - barRowHeight(*this);
    largeTitleView_->setAlpha(largeTitleHeight_ > 0 ? 1 : 0);
}

double
NavigationController::possibleTopViewsHeightBasedOnContentOffsetForScrollView(const ScrollView &scrollView) {
    // Computes the bar height left available below the top safe area (clamped to the scroll view's
    // adjusted top inset); scroll views allow no navigation overlap.
    const double topSafe = std::min(view()->safeAreaInsets().top, scrollView.adjustedContentInset().top_);
    return -scrollView.contentOffset().y - topSafe - searchCoverage();
}

double NavigationController::calculateTopViewFramesFromLayoutHeights(const ScrollView *scrollView) {
    const double minimum = barRowHeight(*this);
    const double preferred = barRowHeight(*this) + largeTitleRestingHeight_;
    const auto content = scrollView ? scrollView->contentSize() : lightmorph::Size{};
    double proposed = preferred;
    if (content.width > 0 && content.height > 0) {
        proposed = possibleTopViewsHeightBasedOnContentOffsetForScrollView(*scrollView);
        // It has no place under the bar yet, whatever the search field covers.
        if (proposed == -searchCoverage()) {
            proposed = preferred;
        }
    }
    return preferred - proposed < 0.05 ? preferred : minimum;
}

void NavigationController::reloadLargeTitleRestingHeight() {
    // Re-measures the large title row at rest with the bar's current traits and applies it as a layout at
    // rest would: an unfolded row takes the new height, a folded one stays folded; during an interactive
    // scroll the bar follows the content with the new range.
    if (!largeTitleView_) {
        return;
    }
    largeTitleLayoutWidth_ = navigationBar_->bounds().size.width;
    const double resting = largeTitleView_->restingHeight(navigationBar_->traitCollection());
    if (resting == largeTitleRestingHeight_) {
        return;
    }
    if (largeTitleHeight_ > 0 && !largeTitleInteractive_) {
        largeTitleHeight_ = resting;
    }
    largeTitleRestingHeight_ = resting;
    view()->setNeedsLayout();
}

std::string NavigationController::largeTitleText(ViewController &controller) const {
    const auto &title = controller.navigationItem()->title();
    return title.empty() ? controller.title() : title;
}

void NavigationController::updateLargeTitle() {
    using namespace detail::navigationController;
    if (updatingLargeTitle_ || !navigationBar_) {
        return;
    }
    if (!changing_ && outgoingLargeTitleView_) {
        outgoingLargeTitleView_->removeFromSuperview();
        outgoingLargeTitleView_.reset();
    }
    const auto top = topViewController();
    const bool shows = top && top->isViewLoaded() && !navigationBarHidden_ && showsLargeTitle(top);
    const auto controller = shows ? top : nullptr;
    if (largeTitleController_.lock() != controller) {
        setLargeTitleController(controller);
        // When a split view collapses and lets a controller show its large title while scrolled to the
        // top, unfold the title on first appearance instead of leaving the inline bar's folded height. The
        // same when it left unfolded, and its place changed while another controller covered it.
        const auto changed = std::find_if(
            largeTitleUnfoldingControllers_.begin(),
            largeTitleUnfoldingControllers_.end(),
            [&](const auto &entry) { return controller && entry.lock() == controller; }
        );
        if (changed != largeTitleUnfoldingControllers_.end()) {
            largeTitleUnfoldingControllers_.erase(changed);
            const auto scrollView = controller->contentOrObservableScrollView(ScreenEdge::Top);
            if (largeTitleHeight_ <= 0 && (!scrollView || scrollView->contentOffset().y <=
                                                              scrollView->minimumContentOffset().y + 0.5)) {
                largeTitleHeight_ = largeTitleRestingHeight_;
                largeTitleView_->setAlpha(1);
            }
        }
        // The bar changes its height with the controller.
        view()->setNeedsLayout();
    }
    std::shared_ptr<ScrollView> scrollView;
    if (top && top->isViewLoaded()) {
        top->updateContentScrollViewsForNavigation(navigationBar_->isTranslucent());
        scrollView = top->contentOrObservableScrollView(ScreenEdge::Top);
    }
    if (scrollView) {
        // The observed scroll view's layout collapses its top spacing while the bar's height follows its
        // offset. Leaving the top does not reset it.
        scrollView->setShouldAdjustLayoutToCollapseTopSpacing(controller != nullptr);
    }
    // Observe the content scroll view whenever the navigation bar is visible to coordinate large
    // title transitions and scroll-edge appearance progress.
    auto observed = navigationBarHidden_ ? nullptr : scrollView;
    if (observed && search_ && detail::isTelevision(traitCollection())) {
        // What a television's search goes with.
        const auto results = search_->searchResultsController();
        if (results && results->isViewLoaded() && search_->isActive() && !results->view()->isHidden()) {
            observed = results->contentOrObservableScrollView(ScreenEdge::Top);
        }
    }
    if (auto tracked = largeTitleScrollView_.lock(); observed != tracked) {
        if (!largeTitleObserver_) {
            largeTitleObserver_ = std::make_shared<LargeTitleScrollObserver>(
                std::weak_ptr(std::static_pointer_cast<NavigationController>(shared_from_this()))
            );
        }
        if (tracked) {
            tracked->removeScrollObserver(largeTitleObserver_);
        }
        if (observed) {
            observed->addScrollObserver(largeTitleObserver_);
        }
        largeTitleScrollView_ = observed;
        largeTitleInteractive_ = false;
    }
    if (observed) {
        updateManualScrollEdgeAppearanceProgress(*observed, *top->navigationItem());
    }
    if (!controller) {
        navigationBar_->setLargeTitleHeight(0, inlineTitleCovered_);
        return;
    }
    const auto title = largeTitleText(*top);
    const bool retitled = largeTitleView_->title() != title;
    largeTitleView_->setTitle(title);
    largeTitleView_->setLeadingMargin(view()->layoutMargins().left);
    // The bar caches the resting large-title height until the title text or layout width changes, or an
    // interactive scroll begins. A text size change alone re-measures the title view while keeping the
    // cached bar height until a relayout trigger occurs.
    if (retitled || navigationBar_->bounds().size.width != largeTitleLayoutWidth_) {
        reloadLargeTitleRestingHeight();
    }
    const double resting = largeTitleRestingHeight_;
    // The title sits in the content scroll view just above its content; without one it stays in the
    // bar's large title row.
    const std::shared_ptr<View> host =
        scrollView ? std::static_pointer_cast<View>(scrollView) : navigationBar_;
    if (largeTitleView_->superview() != host) {
        if (const auto previous = std::dynamic_pointer_cast<ScrollView>(largeTitleView_->superview())) {
            previous->setDonatedTitleView(nullptr);
        }
        largeTitleView_->removeFromSuperview();
        host->addSubview(largeTitleView_);
        // The scroll view the title is donated to mirrors it with itself; in the bar it is not mirrored.
        if (scrollView) {
            scrollView->setDonatedTitleView(largeTitleView_);
        } else {
            largeTitleView_->setFlipsHorizontalAxis(false);
        }
    }
    const double width = host->bounds().size.width;
    View::performWithoutAnimation([&] {
        largeTitleView_->setFrame(
            scrollView ? lightmorph::Rect{0, -resting - searchCoverage(), width, resting}
                       : lightmorph::Rect{0, barRowHeight(*this), width, resting}
        );
    });
    navigationBar_->setLargeTitleHeight(
        std::min(largeTitleHeight_, resting), largeTitleHeight_ > 0 || inlineTitleCovered_
    );
}

void NavigationController::traitCollectionDidChange(const TraitCollection &previous) {
    ViewController::traitCollectionDidChange(previous);
    // The large title's label takes the new text size and aligns its baseline in its row again.
    if (largeTitleView_ &&
        previous.preferredContentSizeCategory != traitCollection().preferredContentSizeCategory) {
        largeTitleView_->setNeedsLayout();
    }
    // The bars at the bottom and the search are placed by them.
    if (navigationBar_ && (previous.userInterfaceIdiom != traitCollection().userInterfaceIdiom ||
                           previous.verticalSizeClass != traitCollection().verticalSizeClass)) {
        view()->setNeedsLayout();
    }
    // A split view's primary column shows no automatic large title (showsLargeTitle). The bar reads the
    // context from its own traits, which it receives after this call, in the layout that follows.
    if (navigationBar_ &&
        previous.splitViewControllerContext != traitCollection().splitViewControllerContext) {
        largeTitleUnfoldingControllers_.clear();
        for (const auto &controller : stack_) {
            if (controller != largeTitleController_.lock()) {
                largeTitleUnfoldingControllers_.push_back(controller);
            }
        }
        view()->setNeedsLayout();
        navigationBar_->setNeedsLayout();
    }
}

double NavigationController::titleRange() const {
    return largeTitleController_.expired() ? 0 : largeTitleRestingHeight_;
}

void NavigationController::applyLargeTitleHeight(double height, double velocity, double hiddenSearch) {
    const bool movesSearch =
        searchHides() && std::exchange(search_->hiddenRoom_, hiddenSearch) != hiddenSearch;
    if (height == largeTitleHeight_ && !movesSearch) {
        return;
    }
    // Switch titles when the bar crosses its folded height; during interactive scrolling the large
    // title fades over 0.2 seconds ((0.42, 0, 0.58, 1)) and the inline title springs, otherwise both
    // switch immediately.
    const bool expanded = height > 0;
    std::optional<double> titleVelocity;
    if (expanded != (largeTitleHeight_ > 0)) {
        if (largeTitleView_) {
            const auto view = largeTitleView_;
            if (largeTitleInteractive_) {
                View::animate(
                    0.2,
                    0,
                    AnimationOptions(AnimationCurve::EaseInOut, 1, false, false, false, true),
                    [view, expanded] { view->setAlpha(expanded ? 1 : 0); }
                );
            } else {
                View::performWithoutAnimation([view, expanded] { view->setAlpha(expanded ? 1 : 0); });
            }
        }
        if (largeTitleInteractive_) {
            titleVelocity = velocity;
        }
    }
    // The bar shows its large title inside a 0.2 second animation during an interactive scroll, so
    // the edge effect's switch away from the thin film animates; folding is reported outside it.
    const bool unfolds = expanded && largeTitleHeight_ <= 0;
    largeTitleHeight_ = height;
    updatingLargeTitle_ = true;
    animatesTopEdgeBar_ = unfolds && largeTitleInteractive_;
    const auto scrollView = largeTitleScrollView_.lock();
    const auto restore = [&] {
        animatesTopEdgeBar_ = false;
        updatingLargeTitle_ = false;
        if (scrollView) {
            scrollView->setProgrammaticScrollEnabled(true);
        }
    };
    if (scrollView) {
        scrollView->setProgrammaticScrollEnabled(!largeTitleInteractive_ && !scrollView->isScrollAnimating());
    }
    try {
        navigationBar_->setLargeTitleHeight(
            std::min(height, largeTitleRestingHeight_), expanded || inlineTitleCovered_, titleVelocity
        );
        view()->setNeedsLayout();
        view()->layoutIfNeeded();
    } catch (...) {
        restore();
        throw;
    }
    restore();
    updateLargeTitle();
}

void NavigationController::largeTitleScrollViewDidScroll(ScrollView &scrollView) {
    // Track scroll offset to adjust the large title bar height: during interactive scrolling the bar
    // follows content 1:1 and stretches on overscroll; otherwise intermediate heights snap open.
    // An empty scroll view stays unfolded outside interactive scrolling.
    if (search_ && largeTitleScrollView_.lock().get() == &scrollView &&
        detail::isTelevision(traitCollection())) {
        layoutSearch();
    }
    if (updatingLargeTitle_ || largeTitleScrollView_.lock().get() != &scrollView ||
        (largeTitleController_.expired() && !searchHides())) {
        return;
    }
    const double velocity = scrollView.scrollingVelocity().y;
    const double title = titleRange();
    const auto contentSize = scrollView.contentSize();
    if (!largeTitleInteractive_ && (contentSize.width <= 0 || contentSize.height <= 0)) {
        applyLargeTitleHeight(title, velocity, search_ ? search_->hiddenRoom_ : 0);
        return;
    }
    // The content's inset counts the bar up to its unfolded height, so a stretch is measured again
    // from there. The search that hides is below the title, and leaves before it does.
    const double room = searchHides() ? searchRoom() : 0;
    const double counted = std::min(largeTitleHeight_, title) + (room > 0 ? searchCoverage() : 0);
    const double delta = -scrollView.contentOffset().y - scrollView.adjustedContentInset().top_;
    const double scale = traitCollection().displayScale > 0 ? traitCollection().displayScale : 1;
    const double height = std::max(0.0, std::round((counted + delta) * scale) / scale);
    // It also follows a scroll to the top, where nothing else moves it.
    const double search = largeTitleInteractive_ || scrollView.isScrollAnimating()
                              ? std::clamp(height - title, 0.0, room)
                              : (height > title ? room : 0);
    const double next = largeTitleController_.expired() ? 0
                        : largeTitleInteractive_        ? height - search
                                                        : (counted + delta <= 0 ? 0 : title);
    applyLargeTitleHeight(next, velocity, room - search);
}

void NavigationController::updateManualScrollEdgeAppearanceProgress(
    ScrollView &scrollView, NavigationItem &item
) {
    const double distance = 4;
    const double moved = scrollView.contentOffset().y + scrollView.adjustedContentInset().top_;
    const double progress = moved < 0 ? 0 : (moved < distance ? moved / distance : 1);
    View::performWithoutAnimation([&] {
        if (item.setManualScrollEdgeAppearanceProgress(progress)) {
            navigationBar_->navigationItemUpdatedScrollEdgeProgress(item, largeTitleInteractive_);
        }
    });
}

void NavigationController::setLargeTitleInteractiveScroll(ScrollView &scrollView, bool interactive) {
    // The start of an interactive scroll reloads the cached measurements it follows the content with.
    if (largeTitleScrollView_.lock().get() != &scrollView || largeTitleInteractive_ == interactive) {
        return;
    }
    largeTitleInteractive_ = interactive;
    if (interactive) {
        reloadLargeTitleRestingHeight();
    }
}

bool NavigationController::insetsOfTopViewControllerScrollViewAutomaticallyAdjustedForLargeTitleView(
    ScrollView &scrollView
) const {
    // True when the top controller extends under the top bar and its content scroll view incorporates
    // the top safe area into its content inset, either directly or through safe-area-propagating
    // ancestors.
    const auto top = topViewController();
    if (!top || !top->isViewLoaded() ||
        (static_cast<unsigned>(top->edgesForExtendedLayout()) & static_cast<unsigned>(ScreenEdge::Top)) ==
            0) {
        return false;
    }
    const auto root = top->view();
    if (root.get() == &scrollView) {
        return (static_cast<unsigned>(scrollView.edgesApplyingSafeAreaInsetsToContentInset()) &
                static_cast<unsigned>(ScreenEdge::Top)) != 0;
    }
    for (auto ancestor = scrollView.superview(); ancestor && ancestor != root;
         ancestor = ancestor->superview()) {
        // Views pass every edge on; a scroll view keeps those it applies to its own content inset.
        if (const auto enclosing = std::dynamic_pointer_cast<ScrollView>(ancestor);
            enclosing && (static_cast<unsigned>(enclosing->edgesPropagatingSafeAreaInsetsToSubviews()) &
                          static_cast<unsigned>(ScreenEdge::Top)) == 0) {
            return false;
        }
    }
    return true;
}

EdgeInsets NavigationController::revealableContentPaddingForObservedScrollView(ScrollView &scrollView, bool) {
    // While folded, returns the scroll distance needed to unfold the large title bar.
    if ((largeTitleController_.expired() && !searchHides()) ||
        largeTitleScrollView_.lock().get() != &scrollView ||
        !insetsOfTopViewControllerScrollViewAutomaticallyAdjustedForLargeTitleView(scrollView)) {
        return {};
    }
    const double title = titleRange();
    const double search = searchHides() ? searchRoom() - searchCoverage() : 0;
    return {std::clamp(title - largeTitleHeight_, 0.0, title) + search, 0, 0, 0};
}

EdgeInsets NavigationController::collapsableContentPaddingForObservedScrollView(ScrollView &scrollView) {
    // The bar's height above its minimum, which short content may scroll to fold the large title.
    const bool hides = searchHides();
    if ((largeTitleController_.expired() && !hides) || largeTitleScrollView_.lock().get() != &scrollView ||
        !insetsOfTopViewControllerScrollViewAutomaticallyAdjustedForLargeTitleView(scrollView)) {
        return {};
    }
    return {std::max(0.0, largeTitleHeight_) + (hides ? searchCoverage() : 0), 0, 0, 0};
}

void NavigationController::largeTitleScrollViewWillEndDragging(
    ScrollView &scrollView, lightmorph::Point &target
) {
    const bool hides = searchHides();
    if (largeTitleScrollView_.lock().get() != &scrollView || (largeTitleController_.expired() && !hides) ||
        !insetsOfTopViewControllerScrollViewAutomaticallyAdjustedForLargeTitleView(scrollView)) {
        return;
    }
    const auto inset = scrollView.adjustedContentInset();
    const bool scrolls = scrollView.contentSize().height + inset.top_ + inset.bottom_ +
                             scrollView.revealableContentPadding().top >
                         scrollView.bounds().size.height + 0.0001;
    // Where the bar has only its row, where it also has its title, and where the search shows too.
    const double folded =
        -view()->safeAreaInsets().top - (hides ? 0 : searchCoverage()) - barRowHeight(*this);
    const double titled = folded - titleRange();
    const double expanded = titled - (hides ? searchRoom() : 0);
    if (!scrolls) {
        target.y = std::min(target.y, expanded);
        return;
    }
    if (target.y >= folded || target.y <= expanded) {
        return;
    }
    const double above = target.y < titled ? expanded : titled;
    const double below = target.y < titled ? titled : folded;
    target.y = target.y <= (above + below) * 0.5 ? above : below;
}

void NavigationController::setPreferredContentSize(lightmorph::Size size) {
    if (size.width != 0 || size.height != 0) {
        if (!navigationBarHidden_ && navigationBar_) {
            size.height += navigationBar_->bounds().size.height;
        }
    }
    ViewController::setPreferredContentSize(size);
}

lightmorph::Size NavigationController::preferredContentSize() const {
    auto size = ViewController::preferredContentSize();
    if (size.width != 0 || size.height != 0) {
        return size;
    }
    const auto top = topViewController();
    if (!top) {
        return size;
    }
    const auto child = top->preferredContentSize();
    size.width = std::max(child.width, size.width);
    if (child.height != 0) {
        size.height = child.height +
                      (!navigationBarHidden_ && navigationBar_ ? navigationBar_->bounds().size.height : 0);
    }
    return size;
}
} // namespace morphglass
