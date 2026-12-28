//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Scene/ImageContent.h"
#include "Source/Controllers/TabBarController/Internal/TabItemContent.h"
#include "Source/Views/NavigationBar/Internal/PlatformGlassInteractionView.h"
#include "Source/Views/NavigationBar/Internal/PlatterContainerView.h"
#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Application/Application.h"
#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include "Morphglass/Controllers/SearchController/SearchController.h"
#include "Morphglass/Interactions/DragInteraction/DragInteraction.h"
#include "Morphglass/Controllers/TabBarController/TabBarController.h"
#include "Morphglass/Views/CollectionViewListCell/CollectionViewListCell.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/NavigationItem/NavigationItem.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include "Morphglass/Controllers/TableViewController/TableViewController.h"
#include "Morphglass/Views/SearchBar/SearchBar.h"
#include <algorithm>
#include <iostream>
#include <vector>

using namespace morphglass;
using namespace morphglass::testing;

namespace {
class Page final : public ViewController {
    public:
    std::shared_ptr<ScrollView> scrollView;
    int appeared = 0;

    protected:
    void loadView() override {
        scrollView = std::make_shared<ScrollView>();
        scrollView->setContentSize({400, 3000});
        setView(scrollView);
    }

    void viewDidAppear(bool animated) override {
        ViewController::viewDidAppear(animated);
        ++appeared;
    }
};

class Delegate final : public TabBarControllerDelegate {
    public:
    std::string refused;
    std::vector<std::pair<std::string, std::string>> selections;

    bool shouldSelectTab(TabBarController &, const std::shared_ptr<Tab> &tab) override {
        return tab->identifier() != refused;
    }

    void didSelectTab(
        TabBarController &, const std::shared_ptr<Tab> &tab, const std::shared_ptr<Tab> &previous
    ) override {
        selections.emplace_back(tab->identifier(), previous->identifier());
    }

    DropOperation operationForAcceptingItems(
        TabBarController &, const std::shared_ptr<Tab> &tab, const DragSession &
    ) override {
        return tab->identifier() == taking ? DropOperation::Copy : DropOperation::Cancel;
    }

    void
    acceptItems(TabBarController &, const std::shared_ptr<Tab> &tab, const DragSession &session) override {
        taken.push_back(tab->identifier() + " " + session.items().at(0).item.text);
    }

    std::string taking;
    std::vector<std::string> taken;
};

struct Stage : ComponentScene {
    std::shared_ptr<Delegate> delegate = std::make_shared<Delegate>();
    std::vector<std::shared_ptr<Page>> pages;
    std::shared_ptr<NavigationController> navigation;
    std::shared_ptr<TabBarController> tabs;

    Stage() {
        const auto page = [this](Tab &) {
            pages.push_back(std::make_shared<Page>());
            return pages.back();
        };
        const auto stack = [this, page](Tab &tab) {
            navigation = std::make_shared<NavigationController>();
            navigation->setViewControllers({page(tab)}, false);
            return navigation;
        };
        tabs = std::make_shared<TabBarController>(std::vector{
            std::make_shared<Tab>("Home", nullptr, "home", page),
            std::make_shared<Tab>("Library", nullptr, "library", stack),
            std::make_shared<Tab>("Radio", nullptr, "radio", page)
        });
        tabs->setDelegate(delegate);
        window->setRootViewController(tabs);
        advance();
    }

    void tapTab(size_t index) {
        tap(centerOf(tabs->tabBar()->itemViews().at(index)));
        advance(1);
    }
};

void selectsTabs() {
    Stage stage;
    require(stage.pages.size() == 1, "Only the first page is made");
    require(stage.pages[0]->appearanceState() == AppearanceState::Appeared, "It appears");
    stage.tapTab(1);
    require(stage.tabs->selectedTab()->identifier() == "library", "A tap selects a tab");
    require(stage.tabs->selectedViewController() == stage.navigation, "Its controller shows");
    require(stage.pages[1]->tabBarController() == stage.tabs, "A page finds its tab bar controller");
    require(stage.pages[0]->appearanceState() == AppearanceState::Disappeared, "The first one disappeared");
    require(stage.pages[1]->appeared == 1, "The second one appeared once");
    require(
        stage.delegate->selections == std::vector<std::pair<std::string, std::string>>{{"library", "home"}},
        "The delegate hears it"
    );
    stage.delegate->refused = "radio";
    stage.tapTab(2);
    require(stage.tabs->selectedTab()->identifier() == "library", "The delegate can refuse");
    require(stage.pages.size() == 2, "A refused tab makes no controller");
    stage.tabs->setSelectedTab(stage.tabs->tab("home"));
    stage.advance();
    require(stage.tabs->tabBar()->selectedIndex() == 0u, "The bar follows the selection");
    require(stage.pages[0]->appeared == 2 && stage.delegate->selections.size() == 1, "By code");
}

void listsTheTabsWithoutRoom() {
    Stage stage;
    TraitCollection traits = stage.scene->traitCollection();
    traits.userInterfaceIdiom = UserInterfaceIdiom::Phone;
    traits.horizontalSizeClass = UserInterfaceSizeClass::Compact;
    stage.scene->setTraitCollection(traits);
    auto tabs = stage.tabs->tabs();
    std::shared_ptr<NavigationController> stack;
    std::vector<std::shared_ptr<Page>> pages;
    for (const std::string name : {"four", "five", "six"}) {
        tabs.push_back(std::make_shared<Tab>(name, nullptr, name, [&, name](Tab &) {
            pages.push_back(std::make_shared<Page>());
            std::shared_ptr<ViewController> controller = pages.back();
            if (name == "six") {
                stack = std::make_shared<NavigationController>();
                stack->setViewControllers({pages.back()}, false);
                controller = stack;
            }
            return controller;
        }));
    }
    stage.tabs->setTabs(tabs);
    stage.advance();
    const auto items = [&] { return stage.tabs->tabBar()->items(); };
    require(items().size() == 5 && items().back().title == "More", "The last one is for the rest");
    stage.tapTab(4);
    const auto more =
        std::dynamic_pointer_cast<NavigationController>(stage.tabs->selectedTab()->viewController());
    require(more && more->viewControllers().size() == 1, "It lists them");
    const auto list = std::dynamic_pointer_cast<TableViewController>(more->topViewController());
    const auto row = [&](size_t index) {
        stage.tap(stage.centerOf(list->tableView()->cellForRowAtIndexPath({0, index})));
        stage.advance(1);
    };
    require(list->numberOfRowsInSection(*list->tableView(), 0) == 2, "Those without room");
    row(1);
    require(stage.tabs->selectedTab()->identifier() == "six", "A row opens its tab");
    require(more->topViewController() == pages.back() && pages.back()->appeared == 1, "In the same stack");
    require(stage.tabs->tabBar()->selectedIndex() == 4u, "Under the same item");
    more->pushViewController(std::make_shared<Page>(), false);
    // Another tab, and back to where it was.
    stage.tapTab(0);
    stage.tapTab(4);
    require(
        stage.tabs->selectedTab()->identifier() == "six" && more->viewControllers().size() == 3, "It keeps it"
    );
    stage.tapTab(4);
    require(more->viewControllers().size() == 1, "Tapping it again returns to the list");
    require(stage.tabs->selectedTab()->title() == "More", "Which is what shows");
    require(
        stack->viewControllers() == std::vector<std::shared_ptr<ViewController>>{pages.back()},
        "It has its pages back"
    );
    row(0);
    require(stage.tabs->selectedTab()->identifier() == "five", "One without a stack of its own opens too");
    // With more room there is no list.
    traits.horizontalSizeClass = UserInterfaceSizeClass::Regular;
    stage.scene->setTraitCollection(traits);
    stage.advance(1);
    require(
        items().size() == 6 && stage.tabs->selectedTab()->identifier() == "five", "Every tab is in the bar"
    );
    require(
        stage.tabs->selectedViewController()->parentViewController() == stage.tabs, "With its own controller"
    );
    traits.horizontalSizeClass = UserInterfaceSizeClass::Compact;
    stage.scene->setTraitCollection(traits);
    stage.advance(1);
    require(items().size() == 5 && stage.tabs->tabBar()->selectedIndex() == 4u, "And back");
    stage.tabs->setSelectedTab(tabs[5]);
    stage.advance(1);
    require(stage.tabs->selectedTab()->identifier() == "six", "By code");
    stage.tabs->setTabs({tabs[5], tabs[0]});
    stage.advance(1);
    require(
        stage.tabs->selectedViewController() == stack && stack->viewControllers().size() == 1, "Fewer tabs"
    );
}

void insetsPagesAboveTheBar() {
    Stage stage;
    const auto &page = stage.pages[0];
    const auto bar = stage.tabs->tabBar();
    const auto top = [&] { return bar->convertPointToView({0, 0}, stage.window)->y; };
    const double covered = 800 - top();
    require(covered > 62, "The bar floats above the bottom");
    require(near(page->view()->bounds().size.height, 800), "Pages reach below the bar");
    require(near(page->view()->safeAreaInsets().bottom, covered), "The bar insets the page");
    require(near(page->scrollView->adjustedContentInset().bottom_, covered), "And its scroll view");
    stage.tabs->setBottomAccessory(std::make_shared<TabAccessory>(std::make_shared<View>()));
    stage.advance();
    require(near(page->view()->safeAreaInsets().bottom, covered + 56), "So does the accessory");
    stage.tabs->setBottomAccessory(nullptr, true);
    stage.advance(1);
    const double shown = top();
    stage.tabs->setTabBarHidden(true, true);
    stage.advance(0.1);
    require(near(top(), shown) && bar->alpha() > 0 && bar->alpha() < 1, "A hidden bar fades in its place");
    stage.advance(1);
    require(near(bar->alpha(), 0) && !bar->hitTest({200, 30}), "And takes no touches");
    require(near(page->view()->safeAreaInsets().bottom, 0), "And insets nothing");
}

void returnsToTheStart() {
    Stage stage;
    stage.pages[0]->scrollView->setContentOffset({0, 900});
    stage.tapTab(0);
    stage.advance(1);
    require(
        stage.pages[0]->scrollView->contentOffset().y <= 0, "Tapping the selected tab scrolls to the top"
    );
    stage.tapTab(1);
    stage.navigation->pushViewController(std::make_shared<Page>(), false);
    stage.advance();
    require(stage.navigation->viewControllers().size() == 2, "Pushed");
    stage.tapTab(1);
    stage.advance(1);
    require(stage.navigation->viewControllers().size() == 1, "Or returns to the first page of its stack");
}

void changesTabs() {
    Stage stage;
    stage.tabs->tab("home")->setHidden(true);
    stage.advance();
    require(stage.tabs->tabBar()->items().size() == 2, "A hidden tab has no item");
    require(stage.tabs->selectedTab()->identifier() == "library", "Another tab takes the selection");
    stage.tabs->tab("library")->setEnabled(false);
    stage.advance();
    require(stage.tabs->selectedTab()->identifier() == "radio", "A disabled one loses it");
    const auto radio = stage.tabs->tab("radio");
    stage.tabs->setTabs({radio});
    stage.advance();
    require(stage.tabs->tabBar()->items().size() == 1 && stage.tabs->selectedTab() == radio, "Fewer tabs");
    bool rejected = false;
    try {
        stage.tabs->setTabs({radio, radio});
    } catch (const std::invalid_argument &) {
        rejected = true;
    }
    require(rejected, "Identifiers are unique");
}

void showsBadges() {
    Stage stage;
    const auto bar = stage.tabs->tabBar();
    const auto &tab = stage.tabs->tabs()[1];
    tab->setBadgeValue("3");
    require(bar->items()[1].badgeValue == "3", "The item of the tab has its badge");
    stage.tabs->tab("home")->setHidden(true);
    require(bar->items()[0].badgeValue == "3", "It stays with its tab");
    tab->setBadgeValue(std::nullopt);
    require(!bar->items()[0].badgeValue, "Without a value there is no badge");
}

void minimizesAsThePageScrolls() {
    Stage stage;
    const auto bar = stage.tabs->tabBar();
    const auto accessory = std::make_shared<View>();
    stage.tabs->setBottomAccessory(std::make_shared<TabAccessory>(accessory));
    stage.advance();
    const auto &page = stage.pages[0]->scrollView;
    const auto scroll = [&](double offset) {
        page->setContentOffset({0, offset});
        stage.advance(1);
    };
    scroll(300);
    require(!bar->isMinimized(), "Bars stay unless they are told to minimize");
    scroll(0);
    stage.tabs->setTabBarMinimizeBehavior(TabBarMinimizeBehavior::OnScrollDown);
    scroll(300);
    require(!bar->isMinimized(), "Only the person's scrolls minimize it");
    const lightmorph::Point middle{200, 400};
    // Up from there, which scrolls down.
    const auto drag = [&](double distance) {
        stage.drag(middle, {middle.x, middle.y - distance});
        stage.advance(2);
    };
    const double inset = page->adjustedContentInset().bottom_;
    drag(200);
    const auto platter = [&] { return bar->itemPlatterView()->bounds().size; };
    require(bar->isMinimized() && near(platter().width, 48) && near(platter().height, 48), "It is a circle");
    require(near(accessory->bounds().size.height, 48), "The accessory joins its row");
    require(
        near(stage.centerOf(accessory).y, stage.centerOf(bar->itemPlatterView()).y, 0.5), "On the same line"
    );
    require(
        accessory->traitCollection().tabAccessoryEnvironment == TabAccessoryEnvironment::Inline, "And knows"
    );
    require(near(page->adjustedContentInset().bottom_, inset - 56), "The page gets the accessory's room");
    drag(-100);
    require(bar->isMinimized(), "Scrolling back does not open it");
    stage.tap(stage.centerOf(bar->itemPlatterView()));
    stage.advance(1);
    require(!bar->isMinimized() && near(platter().height, 62), "A tap does");
    require(stage.tabs->selectedTab()->identifier() == "home", "Which selects nothing");
    drag(200);
    require(bar->isMinimized(), "Until the next scroll");
    scroll(0);
    require(!bar->isMinimized(), "The start of the page opens it too");
    drag(200);
    stage.tabs->setSelectedTab(stage.tabs->tab("radio"));
    stage.advance(1);
    require(!bar->isMinimized(), "Another page starts with the whole bar");

    stage.tabs->setSelectedTab(stage.tabs->tab("home"));
    stage.tabs->setTabBarMinimizeBehavior(TabBarMinimizeBehavior::WhileScrollingDown);
    stage.advance(1);
    drag(200);
    require(bar->isMinimized(), "It minimizes as the other");
    drag(-30);
    require(bar->isMinimized(), "A little back does not open it");
    drag(-100);
    require(
        !bar->isMinimized() && page->contentOffset().y > 100, "Scrolling back opens it where the page is"
    );
    drag(100);
    require(bar->isMinimized(), "And on again takes it");
    // To the end, and beyond it.
    for (int i = 0; i < 12; ++i) {
        drag(350);
    }
    require(bar->isMinimized(), "What springs back from beyond the end opens it");
}

// Whoever keeps the views may use them when nobody has the controller.
void leavesItsViewsWithoutIt() {
    Stage stage;
    const auto view = stage.tabs->view();
    const auto bar = stage.tabs->tabBar();
    const auto controller = std::weak_ptr(stage.tabs);
    stage.window->setRootViewController(std::make_shared<ViewController>());
    stage.tabs = nullptr;
    stage.advance(1);
    require(controller.expired(), "Something keeps the controller");
    stage.window->addSubview(view);
    bar->setMinimized(true, true);
    stage.advance(1);
    require(bar->isMinimized(), "The bar still works");
}

void searchesFromItsOwnTab() {
    Stage stage;
    TraitCollection traits = stage.window->traitCollection();
    traits.userInterfaceIdiom = UserInterfaceIdiom::Phone;
    stage.window->setTraitOverrides(traits);
    const auto search = SearchController::create();
    const auto root = std::make_shared<Page>();
    root->navigationItem()->setSearchController(search);
    const auto navigation = std::make_shared<NavigationController>();
    navigation->setViewControllers({root}, false);
    const auto tab = std::make_shared<SearchTab>([navigation](Tab &) { return navigation; });
    auto tabs = stage.tabs->tabs();
    tabs.insert(tabs.begin(), tab);
    stage.tabs->setTabs(tabs);
    stage.advance();
    const auto bar = stage.tabs->tabBar();
    require(bar->items().size() == 4 && bar->items().back().pinned, "The search is the last one of the bar");
    const auto frame = [&](const std::shared_ptr<View> &view) {
        const auto origin = *view->convertPointToView({0, 0}, stage.window);
        return lightmorph::Rect{origin.x, origin.y, view->bounds().size.width, view->bounds().size.height};
    };
    const auto platter = frame(bar->itemPlatterView());
    const std::shared_ptr<View> field = search->searchBar();
    stage.tapTab(3);
    require(stage.tabs->selectedTab() == tab, "Its item selects it");
    require(!bar->isMinimized(), "And the bar stays");
    require(field->window() && frame(field).origin.y < 200, "The search is under the navigation bar");

    // A minimized bar leaves it in its own circle.
    stage.tabs->setTabBarMinimizeBehavior(TabBarMinimizeBehavior::OnScrollDown);
    stage.tapTab(0);
    const auto minimize = [&] {
        stage.drag({200, 400}, {200, 200});
        stage.advance(2);
        require(bar->isMinimized(), "The bar is not minimized");
    };
    minimize();
    const auto circle = frame(bar->itemPlatterView());
    const lightmorph::Point trailing{platter.origin.x + platter.size.width - 31, platter.origin.y + 31};
    require(bar->pointInside(*stage.window->convertPointToView(trailing, bar)), "The circle takes touches");
    stage.tap(trailing);
    stage.advance(1);
    require(stage.tabs->selectedTab() == tab && !bar->isMinimized(), "And selects the search");

    stage.tapTab(0);
    tab->setAutomaticallyActivatesSearch(true);
    stage.advance(1);
    require(
        near(bar->itemPlatterView()->bounds().size.width, platter.size.width - 70) &&
            near(frame(bar->itemPlatterView()).origin.x, platter.origin.x),
        "A search that starts by itself has a circle beside the others"
    );
    stage.tap(trailing);
    stage.advance(1);
    require(search->isActive() && bar->isMinimized(), "The search takes the place of the bar");
    require(near(frame(field).origin.x, circle.origin.x), "Editing takes the row");
    require(navigation->navigationBar()->alpha() == 0, "The title stays over the search");
    const double beside = root->view()->safeAreaInsets().top;
    search->searchBar()->setScopeButtonTitles({"All", "Mine"});
    search->searchBar()->searchTextField()->insertText("a");
    stage.advance(1);
    // With a margin over them on a screen that keeps nothing for itself there.
    require(near(root->view()->safeAreaInsets().top, beside + 5 + 36), "Its scopes have no room at the top");
    search->searchBar()->setText({});
    search->searchBar()->setScopeButtonTitles({});
    search->setActive(false);
    stage.advance(1);
    require(
        near(frame(field).origin.y, circle.origin.y) && near(frame(field).origin.x, circle.origin.x + 60),
        "It stays beside the tab before"
    );
    const auto accessory = std::make_shared<View>();
    stage.tabs->setBottomAccessory(std::make_shared<TabAccessory>(accessory));
    stage.advance(1);
    require(
        near(frame(accessory).origin.x, circle.origin.x) &&
            near(frame(accessory).origin.y, circle.origin.y - 56),
        "The accessory is above both"
    );
    stage.tap(stage.centerOf(bar->itemPlatterView()));
    stage.advance(1);
    require(stage.tabs->selectedTab()->identifier() == "home", "The bar goes back to the tab before");
    require(bar->selectedIndex() == 0, "Which it selects");
    require(!bar->isMinimized() && field->window() == nullptr, "And the search closes");
    require(near(accessory->bounds().size.width, platter.size.width, 1), "The row is itself again");
}

std::shared_ptr<Tab> tabNamed(const std::string &name) {
    return std::make_shared<Tab>(name, nullptr, name, [](Tab &) { return std::make_shared<Page>(); });
}

// The gallery in a window as narrow as a phone, which has nothing below its bar.
void keepsItsMarginOnAPhone() {
    Stage stage;
    TraitCollection traits = stage.window->traitCollection();
    traits.userInterfaceIdiom = UserInterfaceIdiom::Phone;
    stage.window->setTraitOverrides(traits);
    stage.advance();
    const auto platter = stage.tabs->tabBar()->itemPlatterView();
    const double bottom = stage.centerOf(platter).y + platter->bounds().size.height / 2;
    require(near(bottom, stage.window->bounds().size.height - 21), "The bar is cut at the bottom");
}

void groupsTabs() {
    ComponentScene scene({1000, 700});
    const auto songs = tabNamed("songs");
    const auto library = std::make_shared<TabGroup>(
        "library", nullptr, "library", std::vector<std::shared_ptr<Tab>>{tabNamed("albums"), songs}
    );
    const auto tabs = std::make_shared<TabBarController>(
        std::vector<std::shared_ptr<Tab>>{tabNamed("home"), library, tabNamed("radio")}
    );
    scene.window->setRootViewController(tabs);
    scene.advance(0.1);
    require(tabs->tabBar()->items().size() == 3, "A group is not one tab of the bar");
    tabs->setSelectedTab(library);
    require(tabs->selectedTab()->identifier() == "albums", "A group does not open its first tab");
    tabs->setSelectedTab(songs);
    require(tabs->tabBar()->selectedIndex() == 1, "The bar does not show the group of the tab");
    tabs->setSelectedTab(tabs->tab("home"));
    tabs->setSelectedTab(library);
    require(tabs->selectedTab() == songs, "The group forgot its last tab");
    songs->setHidden(true);
    require(tabs->selectedTab()->identifier() != "songs", "A hidden tab stays selected");
    bool threw = false;
    try {
        tabs->setTabs({tabNamed("songs"), library});
    } catch (const std::invalid_argument &) {
        threw = true;
    }
    require(threw, "Two tabs have the same identifier");
}

void showsASidebar() {
    ComponentScene scene({1000, 700});
    const auto library = std::make_shared<TabGroup>(
        "library",
        nullptr,
        "library",
        std::vector<std::shared_ptr<Tab>>{tabNamed("albums"), tabNamed("songs")}
    );
    const auto tabs =
        std::make_shared<TabBarController>(std::vector<std::shared_ptr<Tab>>{tabNamed("home"), library});
    const auto delegate = std::make_shared<Delegate>();
    tabs->setDelegate(delegate);
    tabs->setMode(TabBarControllerMode::TabSidebar);
    tabs->setModalPresentationStyle(PresentationStyle::FullScreen);
    auto traits = scene.scene->traitCollection();
    traits.horizontalSizeClass = UserInterfaceSizeClass::Regular;
    scene.scene->setTraitCollection(traits);
    // As a platform's host does. The view takes them as it loads, before it has its parts.
    Application::setBaseFallbackTraitCollection(traits);
    scene.root->present(tabs, false);
    scene.advance(0.5);
    const auto page = tabs->selectedViewController()->view();
    const double left = page->safeAreaInsets().left;
    require(left > 200, "The page is under the sidebar");
    require(tabs->tabBar()->isHidden(), "The bar shows along with the sidebar");

    // The rows are the home, the group's title and its tabs.
    std::vector<lightmorph::Point> rows;
    const auto collect = [&](const auto &self, const std::shared_ptr<View> &view) -> void {
        for (const auto &subview : view->subviews()) {
            if (std::dynamic_pointer_cast<CollectionViewListCell>(subview) && !subview->isHidden()) {
                rows.push_back(scene.centerOf(subview));
            }
            self(self, subview);
        }
    };
    collect(collect, tabs->view());
    std::ranges::sort(rows, {}, &lightmorph::Point::y);
    require(rows.size() == 4, "The sidebar has " + std::to_string(rows.size()) + " rows");
    scene.tap(rows[3]);
    scene.advance(0.5);
    require(tabs->selectedTab()->identifier() == "songs", "The sidebar does not select its tab");
    require(delegate->selections.size() == 1, "The delegate was not told");
    require(tabs->tabBar()->selectedIndex() == 1, "The bar keeps the previous tab");
    delegate->refused = "home";
    scene.tap(rows[0]);
    scene.advance(0.5);
    require(tabs->selectedTab()->identifier() == "songs", "A refused tab was selected");

    tabs->setSidebarHidden(true, true);
    scene.advance(2);
    const auto songs = tabs->selectedViewController()->view();
    require(songs->safeAreaInsets().left < 1, "The page keeps the room of the sidebar");
    require(songs->safeAreaInsets().top >= 44, "The page is under the bar at the top");
    require(!tabs->tabBar()->isHidden() && tabs->tabBar()->center().y < 60, "The bar is not at the top");

    traits.horizontalSizeClass = UserInterfaceSizeClass::Compact;
    scene.scene->setTraitCollection(traits);
    scene.advance(0.5);
    require(tabs->tabBar()->center().y > 600, "A compact width has no bar at the bottom");
    require(songs->safeAreaInsets().top < 1, "The room of the bar at the top stayed");
}

template <class Kind> std::shared_ptr<Kind> firstIn(const std::shared_ptr<View> &view) {
    if (const auto found = std::dynamic_pointer_cast<Kind>(view)) {
        return found;
    }
    for (const auto &subview : view->subviews()) {
        if (const auto found = firstIn<Kind>(subview)) {
            return found;
        }
    }
    return nullptr;
}

class InsetPage final : public ViewController {
    public:
    std::shared_ptr<View> content = std::make_shared<View>();

    protected:
    void viewDidLoad() override {
        ViewController::viewDidLoad();
        view()->addSubview(content);
    }

    void viewDidLayoutSubviews() override {
        ViewController::viewDidLayoutSubviews();
        content->setFrame({view()->safeAreaInsets().left, 100, 50, 50});
    }
};

void movesThePageAlongWithTheSidebar() {
    using namespace detail::navigationBar;
    ComponentScene scene({1000, 700});
    auto traits = scene.scene->traitCollection();
    traits.horizontalSizeClass = UserInterfaceSizeClass::Regular;
    scene.scene->setTraitCollection(traits);
    Application::setBaseFallbackTraitCollection(traits);
    const auto page = std::make_shared<InsetPage>();
    const auto navigation = std::make_shared<NavigationController>();
    navigation->setViewControllers({std::make_shared<ViewController>(), page}, false);
    const auto tabs = std::make_shared<TabBarController>(std::vector<std::shared_ptr<Tab>>{
        std::make_shared<Tab>("home", nullptr, "home", [&](Tab &) { return navigation; })
    });
    tabs->setMode(TabBarControllerMode::TabSidebar);
    tabs->setModalPresentationStyle(PresentationStyle::FullScreen);
    scene.root->present(tabs, false);
    scene.advance(1);

    const auto button = firstIn<PlatformGlassInteractionView>(tabs->view());
    const auto glass = firstIn<PlatterContainerView>(tabs->view());
    require(button && glass && glass->platterShapes().size() == 1, "The page has no button to go back");
    const auto place = [&](const std::shared_ptr<View> &view) {
        return view->convertDrawnPointToView({0, 0}, tabs->view())->x;
    };
    for (const bool hidden : {true, false}) {
        const double start = place(page->content);
        const double buttonStart = place(button);
        tabs->setSidebarHidden(hidden, true);
        require(near(place(page->content), start, 1), "The page does not wait for the animation");
        bool between = false;
        for (int frame = 0; frame < 120; ++frame) {
            scene.advance();
            const double left = glass->platterShapes().at(0).rect.origin.x;
            require(
                near(glass->convertDrawnPointToView({left, 0}, tabs->view())->x, place(button), 0.01),
                "The glass of a button does not follow it"
            );
            between |= std::abs(place(page->content) - start) > 50 &&
                       std::abs(place(button) - buttonStart) > 50 &&
                       std::abs(place(page->content) - page->view()->safeAreaInsets().left) > 50;
        }
        require(between, "The page does not move along with the sidebar");
        require(near(place(page->content), page->view()->safeAreaInsets().left), "The page ends elsewhere");
    }
}

std::vector<std::shared_ptr<CollectionViewListCell>> rowsIn(const std::shared_ptr<View> &view) {
    std::vector<std::shared_ptr<CollectionViewListCell>> rows;
    for (const auto &subview : view->subviews()) {
        if (const auto row = std::dynamic_pointer_cast<CollectionViewListCell>(subview);
            row && !row->isHidden()) {
            rows.push_back(row);
        }
        std::ranges::copy(rowsIn(subview), std::back_inserter(rows));
    }
    return rows;
}

// The host of macOS shows the controller before the window has a size.
void laysOutWithoutRoom() {
    for (const lightmorph::Size size : {lightmorph::Size{0, 0}, {1, 1}, {0, 760}}) {
        ComponentScene scene(size);
        const auto tabs = std::make_shared<TabBarController>(
            std::vector<std::shared_ptr<Tab>>{tabNamed("home"), tabNamed("songs")}
        );
        tabs->setMode(TabBarControllerMode::TabSidebar);
        tabs->setBottomAccessory(std::make_shared<TabAccessory>(std::make_shared<View>()));
        auto traits = scene.scene->traitCollection();
        traits.userInterfaceIdiom = UserInterfaceIdiom::Mac;
        traits.horizontalSizeClass = UserInterfaceSizeClass::Regular;
        scene.scene->setTraitCollection(traits);
        scene.window->setRootViewController(tabs);
        scene.advance();
    }
}

class Song final : public DragInteractionDelegate {
    public:
    std::vector<DragItem> itemsForBeginningDrag(DragInteraction &, lightmorph::Point) override {
        return {DragItem{SharedItem{"a song"}}};
    }
};

// The tabs say which of them take something, and only those get it.
void takesWhatIsDroppedOnATab() {
    ComponentScene scene({1000, 700});
    const auto library = std::make_shared<TabGroup>(
        "library",
        nullptr,
        "library",
        std::vector<std::shared_ptr<Tab>>{tabNamed("albums"), tabNamed("songs")}
    );
    const auto tabs =
        std::make_shared<TabBarController>(std::vector<std::shared_ptr<Tab>>{tabNamed("home"), library});
    const auto delegate = std::make_shared<Delegate>();
    delegate->taking = "songs";
    tabs->setDelegate(delegate);
    tabs->setMode(TabBarControllerMode::TabSidebar);
    auto traits = scene.scene->traitCollection();
    traits.horizontalSizeClass = UserInterfaceSizeClass::Regular;
    scene.scene->setTraitCollection(traits);
    scene.window->setRootViewController(tabs);
    scene.advance(0.5);
    const auto chip = std::make_shared<View>();
    chip->setFrame({600, 300, 100, 60});
    const auto song = std::make_shared<Song>();
    chip->addInteraction(std::make_shared<DragInteraction>(song));
    tabs->selectedViewController()->view()->addSubview(chip);
    scene.advance(0.1);
    auto rows = rowsIn(tabs->view());
    std::ranges::sort(rows, {}, [&](const auto &row) { return scene.centerOf(row).y; });
    require(rows.size() == 4, "The sidebar has " + std::to_string(rows.size()) + " rows");

    const auto dropOn = [&](size_t row, CellDropState expected) {
        const auto from = scene.centerOf(chip);
        const auto to = scene.centerOf(rows[row]);
        scene.send(PointerPhase::Began, from);
        scene.advance(0.6);
        for (int step = 1; step <= 10; ++step) {
            scene.send(
                PointerPhase::Moved,
                {from.x + (to.x - from.x) * step / 10, from.y + (to.y - from.y) * step / 10}
            );
            scene.advance(0.03);
        }
        scene.advance(0.3);
        require(
            rows[row]->configurationState().cellDropState == expected,
            "The row " + std::to_string(row) + " does not show whether it takes it"
        );
        scene.send(PointerPhase::Ended, to);
        scene.advance(1);
    };
    dropOn(2, CellDropState::NotTargeted);
    require(delegate->taken.empty(), "A tab that takes nothing got something");
    dropOn(3, CellDropState::Targeted);
    require(delegate->taken == std::vector<std::string>{"songs a song"}, "The tab did not get it");
    require(tabs->selectedTab()->identifier() == "home", "The drop selected the tab");
}

// Taller than wide, a tablet has it over the page, which darkens, and only until a tab is chosen.
void opensTheSidebarOverThePageOfATablet() {
    ComponentScene scene({834, 1210});
    scene.becomePad();
    const auto library = std::make_shared<TabGroup>(
        "library",
        nullptr,
        "library",
        std::vector<std::shared_ptr<Tab>>{tabNamed("albums"), tabNamed("songs")}
    );
    const auto tabs = std::make_shared<TabBarController>(std::vector<std::shared_ptr<Tab>>{
        tabNamed("home"), library, std::make_shared<SearchTab>([](Tab &) { return std::make_shared<Page>(); })
    });
    tabs->setMode(TabBarControllerMode::TabSidebar);
    scene.window->setRootViewController(tabs);
    scene.advance();
    const auto bar = tabs->tabBar();
    require(tabs->isSidebarHidden() && !bar->isHidden(), "The sidebar covers the page by itself");
    const auto page = tabs->selectedViewController()->view();
    const double before = page->safeAreaInsets().left;
    const size_t views = tabs->view()->subviews().size();

    // The button before the first tab.
    const auto first = scene.centerOf(bar->itemViews().front());
    const lightmorph::Point button{bar->center().x - bar->bounds().size.width / 2 + 32, first.y};
    require(button.x < first.x - bar->itemViews().front()->bounds().size.width / 2, "It has no room");
    scene.tap(button);
    scene.advance(0.05);
    require(!tabs->isSidebarHidden(), "The button does not open it");
    require(tabs->view()->subviews().size() == views + 1, "The bar does not become the sidebar");
    scene.advance(1.5);
    require(tabs->view()->subviews().size() == views, "What it moved with stays");
    require(near(page->safeAreaInsets().left, before), "The page moved, although it is covered");
    const auto rows = rowsIn(tabs->view());
    require(rows.size() == 5, "The rows are the tabs, the group and those in it");
    require(rows.front()->isSelected(), "The selected tab is not marked");
    std::vector<lightmorph::Point> places;
    for (const auto &row : rows) {
        places.push_back(scene.centerOf(row));
    }
    std::ranges::sort(places, {}, &lightmorph::Point::y);
    require(near(places[0].y, 32 + 54 + 9 + 22), "The first row is not below the bar of the sidebar");
    require(
        near(places[2].y - places[1].y, 54) && near(places[3].y - places[2].y, 44),
        "The group is not a section after the search"
    );

    scene.tap(places[4]);
    scene.advance(1.5);
    require(tabs->selectedTab()->identifier() == "songs", "The row does not select its tab");
    require(tabs->isSidebarHidden() && !bar->isHidden(), "The sidebar stays over the tab that was chosen");
    require(bar->selectedIndex() == 1, "The bar does not have its group selected");

    tabs->setSidebarHidden(false, true);
    scene.advance(1.5);
    scene.tap({600, 800});
    scene.advance(0.1);
    // Again before it is over.
    tabs->setSidebarHidden(false, true);
    scene.advance(1.5);
    require(!tabs->isSidebarHidden() && bar->isHidden(), "It does not turn back halfway");
    scene.tap({600, 800});
    scene.advance(1.5);
    require(tabs->isSidebarHidden() && !bar->isHidden(), "The darkened page does not close it");
    require(tabs->view()->subviews().size() == views, "What it moved with stays");
}

// Beside the tabs there is room for a button alone, and the field takes the whole row.
void searchesInTheRowOfTheTabs() {
    ComponentScene scene({834, 1210});
    scene.becomePad();
    const auto search = SearchController::create();
    const auto tabs = std::make_shared<TabBarController>(std::vector<std::shared_ptr<Tab>>{
        tabNamed("home"), tabNamed("favorites"), tabNamed("library"), std::make_shared<SearchTab>([&](Tab &) {
            const auto page = std::make_shared<Page>();
            page->navigationItem()->setSearchController(search);
            const auto navigation = std::make_shared<NavigationController>();
            navigation->setViewControllers({page}, false);
            return navigation;
        })
    });
    scene.window->setRootViewController(tabs);
    scene.advance();
    tabs->setSelectedTab(tabs->tabs().back());
    scene.advance(1);
    const auto field = search->searchBar();
    const auto bar = tabs->tabBar();
    const auto trailing = [&] { return scene.centerOf(field).x + field->bounds().size.width / 2; };
    require(near(field->alpha(), 0) && near(field->bounds().size.width, 44), "The field covers the tabs");
    require(near(trailing(), 824), "The button is not at the end of the row");
    scene.tap({802, 54});
    scene.advance(1);
    require(search->isActive() && near(field->alpha(), 1), "The button does not open the search");
    require(near(field->bounds().size.width, 280) && near(trailing(), 824), "The field has another place");
    require(near(bar->alpha(), 0) && bar->center().y < 0, "The tabs stay beside the field");
    search->setActive(false);
    scene.advance(1);
    require(near(field->alpha(), 0) && near(bar->alpha(), 1), "The tabs do not come back");
    require(near(bar->center().y, 54), "The tabs come back somewhere else");
    // With room for it the field is there all the time.
    tabs->setTabBarHidden(true);
    scene.advance(1);
    require(near(field->alpha(), 1) && near(field->bounds().size.width, 240), "It stays a button");
}

void drawsTitlesAtAnyDensity() {
    for (const double scale : {1.0, 1.25, 1.5, 2.0, 2.625, 3.0, 3.5}) {
        for (const char *title : {"Home", "New", "Radio", "Library", "Recently Added"}) {
            for (const auto &content :
                 {detail::topTabItemContent(nullptr, title, false, scale),
                  detail::tabItemContent(nullptr, title, true, scale)}) {
                const auto size = content->source()->pixelSize();
                std::vector<uint8_t> pixels;
                require(
                    content->copyPixels(
                        static_cast<size_t>(size.width), static_cast<size_t>(size.height), pixels
                    ) && std::ranges::any_of(pixels, [](uint8_t value) { return value > 128; }),
                    std::string("The title of a tab is not drawn: ") + title + " at " + std::to_string(scale)
                );
            }
        }
    }
}

void showsTitlesAtTheTopOfATablet() {
    ComponentScene scene({834, 1210});
    scene.becomePad();
    const auto stack = [](Tab &) {
        const auto navigation = std::make_shared<NavigationController>();
        const auto page = std::make_shared<Page>();
        page->setTitle("Title");
        navigation->setViewControllers({page}, false);
        return navigation;
    };
    const auto tabs = std::make_shared<TabBarController>(std::vector{
        std::make_shared<Tab>("Home", nullptr, "home", stack),
        std::make_shared<Tab>("Recently Added", nullptr, "recent", stack),
        std::make_shared<Tab>("Radio", nullptr, "radio", stack)
    });
    tabs->tab("home")->setBadgeValue("");
    tabs->tab("recent")->setBadgeValue("3");
    scene.window->setRootViewController(tabs);
    scene.advance();
    const auto bar = tabs->tabBar();
    require(near(bar->center().x, 417) && near(bar->center().y, 32 + 22), "The bar is not at the top");
    const auto items = bar->itemViews();
    double width = 8;
    for (const auto &item : items) {
        width += item->bounds().size.width;
    }
    require(near(width, bar->bounds().size.width), "The items do not take the bar");
    require(
        items[1]->bounds().size.width > items[2]->bounds().size.width + 40, "A longer title has no more room"
    );
    require(!bar->items()[0].badgeValue && bar->items()[1].badgeValue, "A badge without a text shows");
    require(near(bar->selectionRect().size.width, items[0]->bounds().size.width), "The selection's width");
    scene.tap(scene.centerOf(items[1]));
    scene.advance(3);
    require(tabs->selectedTab()->identifier() == "recent", "A tap selects no tab");
    require(near(bar->selectionRect().size.width, items[1]->bounds().size.width), "It keeps its first width");
    // It does not make room for the scroll, which ends at the bottom of the window.
    tabs->setTabBarMinimizeBehavior(TabBarMinimizeBehavior::OnScrollDown);
    const auto page = tabs->selectedViewController()->view();
    require(near(page->safeAreaInsets().bottom, 20), "The page has a bar below");
    tabs->setTabBarHidden(true, true);
    scene.advance(1);
    require(bar->alpha() < 0.01 && bar->center().y < 32, "The bar does not leave through the top");
    tabs->setTabBarHidden(false, true);
    scene.advance(1);
    require(bar->alpha() > 0.99 && near(bar->center().y, 54), "The bar does not come back");

    const auto content = std::make_shared<Label>();
    content->setText("Now Playing");
    tabs->setBottomAccessory(std::make_shared<TabAccessory>(content));
    scene.advance();
    const double fitting = content->sizeThatFits({800, 48}).width;
    require(near(content->bounds().size.width, fitting, 1), "The accessory is not as wide as its view");
    require(near(scene.centerOf(content).y, 1190 - 24), "Nor at the bottom");

    auto traits = scene.scene->traitCollection();
    traits.horizontalSizeClass = UserInterfaceSizeClass::Compact;
    scene.scene->setTraitCollection(traits);
    scene.advance();
    require(bar->center().y > 1000 && bar->items()[0].badgeValue, "A compact width has no bar at the bottom");
}

// One that is taller than its place is drawn smaller, and not left out.
void namesTheSearchOfAComputer() {
    const auto width = [](UserInterfaceIdiom idiom) {
        ComponentScene scene({1000, 700});
        scene.becomePad();
        auto traits = scene.scene->traitCollection();
        traits.userInterfaceIdiom = idiom;
        scene.scene->setTraitCollection(traits);
        const auto tabs = std::make_shared<TabBarController>(std::vector<std::shared_ptr<Tab>>{
            tabNamed("home"), std::make_shared<SearchTab>([](Tab &) { return std::make_shared<Page>(); })
        });
        scene.window->setRootViewController(tabs);
        scene.advance();
        return tabs->tabBar()->itemViews().back()->bounds().size.width;
    };
    require(
        width(UserInterfaceIdiom::Mac) > width(UserInterfaceIdiom::Pad) + 10,
        "Its symbol passes for a search field"
    );
}

void showsATallSymbol() {
    const auto symbol = Image::systemNamed("sparkles");
    if (!symbol) {
        return;
    }
    const auto content = detail::tabItemContent(symbol, {}, false, 2);
    std::vector<uint8_t> pixels;
    require(content->copyPixels(94 * 3, 54 * 3, pixels), "The item has no pixels");
    require(std::ranges::any_of(pixels, [](uint8_t value) { return value > 0; }), "The symbol is not drawn");
}

std::shared_ptr<TabBarController> controllerWithStacks() {
    const auto tab = [](const char *title) {
        return std::make_shared<Tab>(title, Image::systemNamed("star"), title, [title](Tab &) {
            const auto page = std::make_shared<ViewController>();
            page->setTitle(title);
            const auto navigation = std::make_shared<NavigationController>();
            navigation->navigationBar()->setPrefersLargeTitles(true);
            navigation->setViewControllers({page});
            return navigation;
        });
    };
    return std::make_shared<TabBarController>(std::vector<std::shared_ptr<Tab>>{tab("One"), tab("Two")});
}

// A person does not wait for a push to end.
void opensAnotherTabDuringAPush() {
    ComponentScene f;
    const auto controller = controllerWithStacks();
    f.window->setRootViewController(controller);
    f.advance();
    const auto first = std::static_pointer_cast<NavigationController>(controller->selectedViewController());
    first->pushViewController(std::make_shared<ViewController>());
    f.advance(0.05);
    controller->setSelectedTab(controller->tabs()[1]);
    f.advance(1);
    require(
        controller->selectedViewController()->view()->window() == f.window, "The other tab does not show"
    );
    controller->setSelectedTab(controller->tabs()[0]);
    f.advance(1);
    require(first->viewControllers().size() == 2 && !first->isTransitioning(), "The push did not end");
}

// Nor for something to open or close over the tabs.
void opensAnotherTabDuringAPresentation() {
    for (const auto style : {PresentationStyle::PageSheet, PresentationStyle::FullScreen}) {
        for (const bool dismissing : {false, true}) {
            ComponentScene f;
            std::vector<std::shared_ptr<Page>> pages;
            const auto tab = [&](const char *title) {
                return std::make_shared<Tab>(title, Image::systemNamed("star"), title, [&pages](Tab &) {
                    return pages.emplace_back(std::make_shared<Page>());
                });
            };
            const auto controller = std::make_shared<TabBarController>(
                std::vector<std::shared_ptr<Tab>>{tab("One"), tab("Two"), tab("Three")}
            );
            f.window->setRootViewController(controller);
            f.advance();
            const auto over = std::make_shared<ViewController>();
            over->setModalPresentationStyle(style);
            controller->present(over, true);
            if (dismissing) {
                f.advance(2);
                controller->dismiss(true);
            }
            f.advance(0.05);
            require(controller->isTransitioning(), "Nothing opens nor closes");
            controller->setSelectedTab(controller->tabs()[1]);
            f.advance(2);
            if (!dismissing) {
                controller->dismiss(true);
                f.advance(2);
            }
            require(
                pages.size() == 2 && pages[1]->view()->window() == f.window, "The other tab does not show"
            );
            require(
                pages[1]->appearanceState() == AppearanceState::Appeared &&
                    pages[0]->appearanceState() == AppearanceState::Disappeared,
                "The tabs do not know which one is seen"
            );
            controller->setSelectedTab(controller->tabs()[0]);
            f.advance(1);
            require(
                pages[0]->appearanceState() == AppearanceState::Appeared &&
                    pages[1]->appearanceState() == AppearanceState::Disappeared,
                "The first tab does not come back"
            );
        }
    }
}

// As a window does when it is stretched, in an animation of its own.
void adaptsWhileItAnimates() {
    ComponentScene f;
    const auto controller = controllerWithStacks();
    controller->setMode(TabBarControllerMode::TabSidebar);
    controller->setSidebarHidden(true);
    f.window->setRootViewController(controller);
    const auto adapt = [&](bool regular) {
        TraitCollection traits;
        traits.userInterfaceIdiom = regular ? UserInterfaceIdiom::Pad : UserInterfaceIdiom::Phone;
        traits.horizontalSizeClass =
            regular ? UserInterfaceSizeClass::Regular : UserInterfaceSizeClass::Compact;
        controller->setTraitOverrides(traits);
        controller->view()->layoutIfNeeded();
    };
    adapt(false);
    f.advance(1);
    for (const bool regular : {true, false}) {
        View::animate(0.3, [&] { adapt(regular); });
        for (int frame = 0; frame < 30; ++frame) {
            f.advance(1.0 / 60);
        }
    }
    require(controller->tabBar()->alpha() == 1, "The bar does not come back");
}

// Beside a sidebar the accessory is in the middle of the page, and goes with it as the sidebar leaves.
void centersTheAccessoryBesideTheSidebar() {
    for (const bool rtl : {false, true}) {
        ComponentScene f({1200, 800});
        auto traits = f.scene->traitCollection();
        traits.horizontalSizeClass = UserInterfaceSizeClass::Regular;
        f.scene->setTraitCollection(traits);
        const auto tabs =
            std::make_shared<TabBarController>(std::vector<std::shared_ptr<Tab>>{tabNamed("home")});
        tabs->setMode(TabBarControllerMode::TabSidebar);
        const auto content = std::make_shared<View>();
        tabs->setBottomAccessory(std::make_shared<TabAccessory>(content));
        if (rtl) {
            tabs->view()->setSemanticContentAttribute(SemanticContentAttribute::ForceRightToLeft);
        }
        f.window->setRootViewController(tabs);
        f.advance(0.5);
        const auto middle = [&] {
            const auto safe = tabs->selectedViewController()->view()->safeAreaInsets();
            return (safe.left + 1200 - safe.right) / 2;
        };
        require(std::abs(middle() - 600) > 100 && (middle() < 600) == rtl, "There is no sidebar");
        require(near(f.centerOf(content).x, middle()), "It is not in the middle of the page");
        require(near(content->bounds().size.width, 360), "It is not as wide as it is alone");
        tabs->setSidebarHidden(true, true);
        double previous = f.centerOf(content).x;
        for (int frame = 0; frame < 60; ++frame) {
            f.advance();
            require(std::abs(f.centerOf(content).x - previous) < 40, "It jumps as the sidebar leaves");
            previous = f.centerOf(content).x;
        }
        require(near(previous, 600), "It is not in the middle without the sidebar");
    }
}
} // namespace

int main() {
    centersTheAccessoryBesideTheSidebar();
    try {
        selectsTabs();
        keepsItsMarginOnAPhone();
        groupsTabs();
        showsASidebar();
        movesThePageAlongWithTheSidebar();
        laysOutWithoutRoom();
        takesWhatIsDroppedOnATab();
        opensTheSidebarOverThePageOfATablet();
        showsTitlesAtTheTopOfATablet();
        drawsTitlesAtAnyDensity();
        searchesInTheRowOfTheTabs();
        listsTheTabsWithoutRoom();
        insetsPagesAboveTheBar();
        returnsToTheStart();
        changesTabs();
        minimizesAsThePageScrolls();
        leavesItsViewsWithoutIt();
        showsBadges();
        showsATallSymbol();
        opensAnotherTabDuringAPush();
        opensAnotherTabDuringAPresentation();
        adaptsWhileItAnimates();
        searchesFromItsOwnTab();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
