//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "UiUi/Controllers/NavigationController/NavigationController.h"
#include "UiUi/Controllers/SearchController/SearchController.h"
#include "UiUi/Views/ScrollView/ScrollView.h"
#include "UiUi/Views/SearchBar/SearchBar.h"
#include <vector>

using namespace uiui;
using namespace uiui::testing;

namespace {
struct Observer final : SearchResultsUpdating, SearchControllerDelegate {
    std::vector<std::string> updates;
    std::string events;

    void updateSearchResults(SearchController &search) override {
        updates.push_back(search.searchBar()->text());
    }

    void willPresentSearchController(SearchController &) override {
        events += "w";
    }

    void didPresentSearchController(SearchController &) override {
        events += "p";
    }

    void willDismissSearchController(SearchController &) override {
        events += "x";
    }

    void didDismissSearchController(SearchController &) override {
        events += "d";
    }
};

double topOf(const ComponentScene &f, const std::shared_ptr<View> &view) {
    return view->convertPointToView({0, 0}, f.window).value().y;
}

void tokens() {
    ComponentScene f;
    auto field = std::make_shared<SearchTextField>();
    field->setFrame({20, 100, 300, 44});
    f.root->view()->addSubview(field);
    int changes = 0;
    field->addAction([&](const auto &) { ++changes; }, ControlEvent::EditingChanged);
    field->setTokens({{nullptr, "Photos", {}}, {nullptr, "2026", {}}});
    f.advance();
    const double start = field->textRect().origin.x;
    field->becomeFirstResponder();
    field->insertText("sea");
    changes = 0;
    f.key(Key::Delete);
    require(field->text() == "se" && field->tokens().size() == 2, "Deleting takes the text first");
    field->setText("");
    changes = 0;
    f.key(Key::Delete);
    require(field->selectedToken() == 1 && field->tokens().size() == 2, "Then it selects the last token");
    f.key(Key::Left);
    require(!field->selectedToken(), "Another key leaves the token");
    f.key(Key::Delete);
    f.key(Key::Delete);
    require(
        field->tokens().size() == 1 && changes == 1, "Deleting again removes the token and tells the app"
    );
    f.advance();
    require(field->textRect().origin.x < start, "The text takes the token's room");
    field->setSelectedToken(0);
    field->insertText("x");
    require(field->tokens().empty() && field->text() == "x", "Typing replaces the selected token");
    bool refused = false;
    try {
        field->removeToken(0);
    } catch (const std::out_of_range &) {
        refused = true;
    }
    require(refused, "A token that is not there is refused");
}
} // namespace

int main() {
    tokens();
    ComponentScene f;
    auto page = std::make_shared<ViewController>();
    page->setTitle("Mail");
    auto scroll = std::make_shared<ScrollView>();
    page->setView(scroll);
    scroll->setContentSize({400, 2000});
    auto results = std::make_shared<ViewController>();
    const auto search = SearchController::create(results);
    const auto observer = std::make_shared<Observer>();
    search->setSearchResultsUpdater(observer);
    search->setDelegate(observer);
    auto navigation = std::make_shared<NavigationController>();
    navigation->navigationBar()->setPrefersLargeTitles(true);
    navigation->setViewControllers({page});
    f.window->setRootViewController(navigation);
    f.advance(0.1);
    const double plain = scroll->adjustedContentInset().top_;
    page->navigationItem()->setSearchController(search);
    f.advance(0.5);
    const auto bar = search->searchBar();
    require(bar->window() == f.window, "The navigation controller shows the search bar");
    require(scroll->adjustedContentInset().top_ == plain + 54, "The content makes room for it");
    require(near(topOf(f, bar), plain), "It lies below the large title");

    const double resting = topOf(f, bar);
    f.tap(f.centerOf(bar));
    require(search->isActive() && observer->events == "w", "Touching the field begins the search");
    f.advance(1);
    require(observer->events == "wp" && bar->showsCancelButton(), "The bar shows the way out");
    require(topOf(f, bar) < 20 && navigation->navigationBar()->alpha() == 0, "It takes the title's place");
    require(results->view()->isHidden(), "There are no results without a text");
    bar->searchTextField()->insertText("a");
    f.advance(0.1);
    require(!results->view()->isHidden() && observer->updates.back() == "a", "The results cover the content");
    require(f.window->hitTest({200, 400}) == results->view(), "The results take the touches");

    f.tap({400 - 16 - 22, topOf(f, bar) + 22});
    f.advance(1);
    require(!search->isActive() && observer->events == "wpxd", "The way out ends the search");
    require(bar->text().empty() && !bar->searchTextField()->isEditing(), "Ending clears the text");
    require(
        near(topOf(f, bar), resting) && navigation->navigationBar()->alpha() == 1, "The title comes back"
    );
    require(f.window->hitTest({200, 600}) == scroll, "The content takes its touches again");
    f.advance(1.5);
    require(!f.scene->hasPendingUpdates(), "The search rests");

    // Without results of its own, a touch outside ends the search.
    f.tap(f.centerOf(bar));
    f.advance(1);
    f.tap({200, 500});
    f.advance(1);
    require(!search->isActive(), "Touching the dimmed content ends the search");

    // So does Escape, once.
    f.tap(f.centerOf(bar));
    f.advance(1);
    require(f.key(Key::Escape) && !search->isActive(), "Escape does not end the search");
    f.advance(1);
    require(!f.key(Key::Escape), "Escape does something without a search");

    auto second = std::make_shared<ViewController>();
    navigation->pushViewController(second);
    f.advance(1.5);
    require(!bar->window(), "Another screen does not show the search");
    navigation->popViewController();
    f.advance(1.5);
    require(bar->window() == f.window && bar->alpha() == 1, "Coming back shows it again");
    page->navigationItem()->setSearchController(nullptr);
    f.advance(0.5);
    require(
        !bar->window() && scroll->adjustedContentInset().top_ == plain,
        "Without a search its room is given back"
    );
}
