//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "UiUi/Controllers/NavigationController/NavigationController.h"
#include "UiUi/Controllers/SearchController/SearchController.h"
#include "UiUi/Controllers/TabBarController/TabBarController.h"
#include "UiUi/Views/NavigationItem/NavigationItem.h"
#include "UiUi/Views/ScrollView/ScrollView.h"
#include "UiUi/Views/SearchBar/SearchBar.h"
#include <iostream>
#include <vector>

using namespace uiui;
using namespace uiui::testing;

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
    stage.tabs->setTabBarHidden(true, true);
    stage.advance(1);
    require(top() >= 800, "A hidden bar leaves the screen");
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
    scroll(4);
    require(!bar->isMinimized(), "A small scroll is no scroll");
    const double inset = page->adjustedContentInset().bottom_;
    scroll(300);
    const auto platter = [&] { return bar->itemPlatterView()->bounds().size; };
    require(bar->isMinimized() && near(platter().width, 44) && near(platter().height, 44), "It is a circle");
    require(near(accessory->bounds().size.height, 44), "The accessory joins its row");
    require(
        accessory->traitCollection().tabAccessoryEnvironment == TabAccessoryEnvironment::Inline, "And knows"
    );
    require(near(page->adjustedContentInset().bottom_, inset), "The page keeps its insets");
    scroll(280);
    require(!bar->isMinimized() && near(platter().height, 62), "Scrolling back brings it back");
    require(near(accessory->bounds().size.height, 48), "And the accessory above it");
    scroll(600);
    stage.tap(stage.centerOf(bar->itemPlatterView()));
    stage.advance(1);
    require(!bar->isMinimized(), "So does a tap");
    require(stage.tabs->selectedTab()->identifier() == "home", "Which selects nothing");
    scroll(900);
    stage.tabs->setSelectedTab(stage.tabs->tab("radio"));
    stage.advance(1);
    require(!bar->isMinimized(), "Another page starts with the whole bar");
}

void searchesFromItsOwnTab() {
    Stage stage;
    const auto search = SearchController::create();
    const auto root = std::make_shared<Page>();
    root->navigationItem()->setSearchController(search);
    const auto navigation = std::make_shared<NavigationController>();
    navigation->setViewControllers({root}, false);
    const auto tab = std::make_shared<SearchTab>([navigation](Tab &) { return navigation; });
    auto tabs = stage.tabs->tabs();
    tabs.push_back(tab);
    stage.tabs->setTabs(tabs);
    stage.advance();
    const auto bar = stage.tabs->tabBar();
    require(bar->items().size() == 3, "The search stands apart from the bar");
    const auto frame = [&](const std::shared_ptr<View> &view) {
        const auto origin = *view->convertPointToView({0, 0}, stage.window);
        return ipr::Rect{origin.x, origin.y, view->bounds().size.width, view->bounds().size.height};
    };
    const auto platter = frame(bar->itemPlatterView());
    // The search is at the end of a row 420 points wide, or as wide as the margins leave.
    const double row = std::min(420.0, stage.window->bounds().size.width - 42);
    stage.tap({platter.origin.x + row - 31, platter.origin.y + 31});
    stage.advance(1);
    require(stage.tabs->selectedTab() == tab, "Its button selects it");
    const std::shared_ptr<View> field = search->searchBar();
    require(field->window() != nullptr, "Its search is in the bar");
    require(bar->isMinimized(), "The others make room for it");
    require(
        near(frame(field).origin.y, frame(bar->itemPlatterView()).origin.y) &&
            near(frame(field).origin.x, frame(bar->itemPlatterView()).origin.x + 52),
        "Beside them"
    );
    search->setActive(true);
    stage.advance(1);
    require(near(frame(field).origin.x, frame(bar->itemPlatterView()).origin.x), "Editing takes the row");
    search->setActive(false);
    stage.advance(1);
    stage.tap(stage.centerOf(bar->itemPlatterView()));
    stage.advance(1);
    require(stage.tabs->selectedTab()->identifier() == "home", "The bar goes back to the tab before");
    require(!bar->isMinimized() && field->window() == nullptr, "And the search closes");
}
} // namespace

int main() {
    try {
        selectsTabs();
        insetsPagesAboveTheBar();
        returnsToTheStart();
        changesTabs();
        minimizesAsThePageScrolls();
        searchesFromItsOwnTab();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
