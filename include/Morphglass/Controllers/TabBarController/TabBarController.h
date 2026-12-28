//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Controllers/TabBarController/Tab.h"
#include "Morphglass/Controllers/ViewController.h"
#include "Morphglass/Interactions/DragSession/DragSession.h"
#include "Morphglass/Views/TabBar/TabBar.h"

namespace morphglass {
class TabBarController;
class VisualEffectView;

namespace detail {
class MoreController;
class SidebarMorph;
} // namespace detail
class ScrollView;
class ScrollEdgeElementContainerInteraction;
class ScrollViewDelegate;
class SearchController;
class SearchTab;

// When the bar gives its room to the content.
enum class TabBarMinimizeBehavior {
    // The system's choice, which is not to.
    Automatic,
    Never,
    OnScrollDown,
    // For content that starts at its end.
    OnScrollUp,
    // As OnScrollDown, but it opens again as soon as the person scrolls back, without going all the way to
    // the start of the page. Not one of Apple's.
    WhileScrollingDown
};

enum class TabBarControllerMode {
    TabBar,
    // Where the width is regular, a sidebar with every tab, and the bar at the top while the sidebar is
    // hidden.
    TabSidebar
};

class TabBarControllerDelegate {
    public:
    virtual ~TabBarControllerDelegate() = default;

    // Asked when the person taps a tab, the selected one included.
    virtual bool shouldSelectTab(TabBarController &controller, const std::shared_ptr<Tab> &tab) {
        return true;
    }

    virtual void didSelectTab(
        TabBarController &controller, const std::shared_ptr<Tab> &tab, const std::shared_ptr<Tab> &previous
    ) {}

    // As a drag moves over a tab of the sidebar: what would happen if the user let go. The tab is highlighted
    // if it takes the items.
    virtual DropOperation operationForAcceptingItems(
        [[maybe_unused]] TabBarController &controller,
        [[maybe_unused]] const std::shared_ptr<Tab> &tab,
        [[maybe_unused]] const DragSession &session
    ) {
        return DropOperation::Cancel;
    }

    // On the desktop, what is seen of an item once it has been over the sidebar for a moment, small enough
    // for the tabs to be read. It needs a size. Null leaves it as it is.
    virtual std::shared_ptr<View>
    viewForDraggedItem([[maybe_unused]] TabBarController &controller, [[maybe_unused]] const DragItem &item) {
        return nullptr;
    }

    // The items were dropped on the tab.
    virtual void acceptItems(
        [[maybe_unused]] TabBarController &controller,
        [[maybe_unused]] const std::shared_ptr<Tab> &tab,
        [[maybe_unused]] const DragSession &session
    ) {}

    // The person shows or hides the sidebar.
    virtual void sidebarVisibilityDidChange([[maybe_unused]] TabBarController &controller) {}
};

// A view in a glass capsule above the tab bar, such as a player's controls. The view fills the capsule.
class TabAccessory {
    public:
    explicit TabAccessory(std::shared_ptr<View> contentView) : contentView_(std::move(contentView)) {}

    const std::shared_ptr<View> &contentView() const {
        return contentView_;
    }

    private:
    std::shared_ptr<View> contentView_;
};

// Shows one of several pages, with a floating tab bar to choose it.
// Where the width is compact the bar has five tabs, and with more of them the last one lists the rest.
// Where it is regular a tablet has the bar at the top, with the titles alone, as every idiom has with a
// sidebar. The tabs that do not fit there turn in pages.
// shortcut: the person cannot choose which tabs are in the bar, as with the More page's Edit in UIKit.
class TabBarController : public ViewController, public TabBarDelegate {
    public:
    explicit TabBarController(std::vector<std::shared_ptr<Tab>> tabs = {});

    ~TabBarController() override;

    // The selected tab stays selected if it is still among them; otherwise the first one is.
    void setTabs(std::vector<std::shared_ptr<Tab>> tabs);

    const std::vector<std::shared_ptr<Tab>> &tabs() const {
        return tabs_;
    }

    std::shared_ptr<Tab> tab(std::string_view identifier) const;

    // Null only without a tab that is enabled and visible. Never a group, but a tab in it. While the list of
    // the tabs without room shows, it is the one of the bar that opens it, which is not in `tabs`.
    const std::shared_ptr<Tab> &selectedTab() const {
        return selected_;
    }

    // Does not ask or tell the delegate.
    void setSelectedTab(const std::shared_ptr<Tab> &tab);

    std::shared_ptr<ViewController> selectedViewController() const;

    // Loads the controller's view. Its items and selection belong to the controller.
    std::shared_ptr<TabBar> tabBar();

    bool isTabBarHidden() const {
        return barHidden_;
    }

    void setTabBarHidden(bool hidden, bool animated = false);

    TabBarControllerMode mode() const {
        return mode_;
    }

    void setMode(TabBarControllerMode mode);

    // Until it is set, hidden on a tablet that is taller than it is wide: it covers the page there.
    bool isSidebarHidden() const;

    void setSidebarHidden(bool hidden, bool animated = false);

    TabBarMinimizeBehavior tabBarMinimizeBehavior() const {
        return minimizeBehavior_;
    }

    void setTabBarMinimizeBehavior(TabBarMinimizeBehavior behavior);

    const std::shared_ptr<TabAccessory> &bottomAccessory() const {
        return accessory_;
    }

    void setBottomAccessory(std::shared_ptr<TabAccessory> accessory, bool animated = false);

    void setDelegate(const std::shared_ptr<TabBarControllerDelegate> &delegate) {
        delegate_ = delegate;
    }

    std::shared_ptr<TabBarControllerDelegate> delegate() const {
        return delegate_.lock();
    }

    // MARK: TabBarDelegate

    bool shouldSelectItem(TabBar &bar, size_t index) override;

    void didSelectItem(TabBar &bar, size_t index) override;

    void didSelectMinimizedBar(TabBar &bar) override;

    protected:
    void loadView() override;

    void viewDidLoad() override;

    void viewDidAppear(bool animated) override;

    void viewWillLayoutSubviews() override;

    void traitCollectionDidChange(const TraitCollection &previous) override;

    std::vector<std::shared_ptr<ViewController>> childrenForAppearanceForwarding() const override;

    private:
    friend class Tab;
    friend class NavigationController;
    friend class WindowScene;
    class ScrollObserver;

    class Sidebar;

    // Whether there is a sidebar, shown or hidden, instead of the floating bar.
    bool adaptsToSidebar() const;

    // Whether the bar is at the top, with the titles alone: beside a sidebar, and wherever a tablet has room.
    bool showsBarAtTop() const;

    // Whether it covers the page, dimmed, instead of taking its room.
    bool sidebarOverlaps() const;

    bool dimsForSidebar() const;

    void updateSidebar();

    // As the person does.
    void toggleSidebar();

    void chooseFromSidebar(const std::shared_ptr<Tab> &tab);

    // The group that has the tab, or the tab itself.
    std::shared_ptr<Tab> topLevelTab(const std::shared_ptr<Tab> &tab) const;

    // The tabs with an item, in the bar's order.
    std::vector<std::shared_ptr<Tab>> visibleTabs() const;

    // Those with an item in the bar, the last of which may be for the rest of the visible ones.
    std::vector<std::shared_ptr<Tab>> barTabs() const;

    // The tab in the bar that opens another one.
    std::shared_ptr<Tab> barTab(const std::shared_ptr<Tab> &tab) const;

    bool overflows() const;

    void updateMore();

    // The one that an item of the bar selects: that of the rest, the tab that is open among them.
    std::shared_ptr<Tab> tabOfItem(size_t index) const;

    // That of the bar at the bottom, where it is the last one.
    std::shared_ptr<SearchTab> searchTab() const;

    // Whether the selected tab's search takes the place of the bar, and is not under the navigation bar.
    bool hostsSearch(const ViewController &controller) const;

    void updateSearch();

    // In the end of the whole bar.
    void collapseSearchField(View &field);

    void animateSearch(const std::function<void()> &changes, Completion completion = {});

    // Follows the scroll view of the page that shows.
    void updateScrollObserver();

    void pageDidScroll(ScrollView &scrollView);

    void updateMinimized();

    // On a television, where the bar goes away with the content.
    void scrollToTabBar();

    void updateAccessoryEnvironment();

    // The content of the page fades under the bar and what goes with it.
    void updateEdgeElements();

    void layoutSearchResults();

    void choose(const std::shared_ptr<Tab> &tab);

    void tabsChanged();

    void badgeChanged(const Tab &tab);

    std::optional<std::string> shownBadge(const Tab &tab) const;

    void updateItems();

    void updateBarSelection();

    void select(const std::shared_ptr<Tab> &tab);

    // Returns the selected page to its start: a navigation controller's first page, or else the top of its
    // scroll view.
    void returnToStart();

    // Places the bar and the accessory, and insets the page above them.
    void layoutBars();

    void animateBars(const std::function<void()> &changes, Completion completion = {});

    std::vector<std::shared_ptr<Tab>> tabs_;
    std::shared_ptr<Tab> selected_;
    // The one for the tabs without room, while there are, and its controller.
    std::shared_ptr<Tab> moreTab_;
    std::shared_ptr<detail::MoreController> more_;
    // The controller on screen, which belongs to `selected_` once the view is loaded.
    std::shared_ptr<ViewController> shown_;
    std::shared_ptr<View> pageView_;
    std::shared_ptr<TabBar> bar_;
    std::shared_ptr<TabAccessory> accessory_;
    std::shared_ptr<VisualEffectView> accessoryView_;
    std::weak_ptr<TabBarControllerDelegate> delegate_;
    std::shared_ptr<SearchController> search_;
    // The tab that the search came from.
    std::weak_ptr<Tab> tabBeforeSearch_;
    std::shared_ptr<ScrollViewDelegate> scrollObserver_;
    std::weak_ptr<ScrollView> observedScrollView_;
    std::vector<std::shared_ptr<ScrollEdgeElementContainerInteraction>> edgeElements_;
    // The nearest that a scroll has been to the end where the whole bar waits, or the farthest from it while
    // scrolling back would open the bar.
    std::optional<double> scrollTurn_;
    bool scrolledAway_ = false;
    double barScroll_ = 0;
    bool searching_ = false;
    // The accessory joins the row of a bar that a scroll minimized, and not that of a search.
    bool accessoryInline_ = false;
    bool growsForSearch_ = false;
    TabBarControllerMode mode_ = TabBarControllerMode::TabBar;
    std::optional<bool> sidebarHidden_;
    std::shared_ptr<Sidebar> sidebar_;
    std::shared_ptr<View> sidebarDimming_;
    // While the bar becomes the sidebar, or the other way round.
    std::shared_ptr<detail::SidebarMorph> sidebarMorph_;
    TabBarMinimizeBehavior minimizeBehavior_ = TabBarMinimizeBehavior::Automatic;
    bool barHidden_ = false;
    // What the bar's items were made for.
    bool titlesAlone_ = false;
};
} // namespace morphglass
