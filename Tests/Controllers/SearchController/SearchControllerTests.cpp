//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Controllers/AlertController/AlertController.h"
#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include "Morphglass/Controllers/Presentation/PopoverPresentationController.h"
#include "Morphglass/Controllers/SearchController/SearchController.h"
#include "Morphglass/Controllers/SplitViewController/SplitViewController.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/BarButtonItem/BarButtonItem.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include "Morphglass/Views/SearchBar/SearchBar.h"
#include "Morphglass/Views/SegmentedControl/SegmentedControl.h"
#include "Scene/SDFLayer.h"
#include <algorithm>
#include <functional>
#include <vector>

using namespace morphglass;
using namespace morphglass::testing;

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
    const std::function<std::shared_ptr<View>(const std::shared_ptr<View> &)> placeholderIn =
        [&](const std::shared_ptr<View> &view) -> std::shared_ptr<View> {
        const auto label = std::dynamic_pointer_cast<Label>(view);
        if (label && label->text() == field->placeholder()) {
            return label;
        }
        for (const auto &subview : view->subviews()) {
            if (const auto found = placeholderIn(subview)) {
                return found;
            }
        }
        return nullptr;
    };
    require(placeholderIn(field)->isHidden(), "The placeholder is beside the tokens");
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

std::shared_ptr<View> segmentedControlIn(const std::shared_ptr<View> &view) {
    if (std::dynamic_pointer_cast<SegmentedControl>(view)) {
        return view;
    }
    for (const auto &subview : view->subviews()) {
        if (const auto found = segmentedControlIn(subview)) {
            return found;
        }
    }
    return nullptr;
}

// On a phone the search floats at the bottom, above the keyboard, unless it is to be below the title.
void floats() {
    ComponentScene f({402, 874});
    auto traits = f.scene->traitCollection();
    traits.userInterfaceIdiom = UserInterfaceIdiom::Phone;
    traits.horizontalSizeClass = UserInterfaceSizeClass::Compact;
    f.scene->setTraitCollection(traits);
    f.scene->setSafeAreaInsets({62, 0, 34, 0});
    auto page = std::make_shared<ViewController>();
    page->setTitle("Mail");
    auto scroll = std::make_shared<ScrollView>();
    scroll->setContentSize({402, 2000});
    page->setView(scroll);
    const auto search = SearchController::create();
    page->navigationItem()->setSearchController(search);
    auto navigation = std::make_shared<NavigationController>();
    navigation->setViewControllers({page});
    f.window->setRootViewController(navigation);
    f.advance(0.5);
    const auto bar = search->searchBar();
    const auto frame = [&] {
        const auto origin = bar->convertPointToView({0, 0}, f.window).value();
        return lightmorph::Rect{origin.x, origin.y, bar->bounds().size.width, bar->bounds().size.height};
    };
    require(frame() == lightmorph::Rect{28, 798, 346, 48}, "It floats above the screen's corner");
    require(scroll->adjustedContentInset().top_ == 116, "The title has nothing below it");
    require(scroll->adjustedContentInset().bottom_ == 86, "The content ends above it");

    f.tap(f.centerOf(bar));
    f.advance(1);
    require(search->isActive() && navigation->navigationBar()->alpha() == 0, "The title leaves");
    require(scroll->adjustedContentInset().top_ == 62, "The content takes the title's place");
    require(bar->searchTextField()->bounds().size.width == 286, "The field makes room for the way out");
    f.scene->setSafeAreaInsets({62, 0, 300, 0});
    f.advance(0.05);
    require(frame() == lightmorph::Rect{8, 518, 386, 48}, "The keyboard pushes it up, and it widens");
    f.advance(1);
    // Its scopes are at the top, where the title was, and stay there while the keyboard comes and goes.
    bar->setScopeButtonTitles({"All", "Mine", "Shared"});
    const auto scopes = [&] {
        const auto view = segmentedControlIn(bar);
        const auto origin = view->convertPointToView({0, 0}, f.window).value();
        return lightmorph::Rect{origin.x, origin.y, view->bounds().size.width, view->bounds().size.height};
    };
    bar->searchTextField()->insertText("a");
    f.advance(1);
    require(scopes() == lightmorph::Rect{16, 62, 370, 36}, "The scopes take the title's place");
    require(scroll->adjustedContentInset().top_ == 98, "The content is not below them");
    require(frame().origin.y == 518, "The field moves for them");
    f.tap({201, 80});
    require(bar->selectedScopeButtonIndex() == 1, "They are not touched where they are");
    f.key(Key::Delete);
    f.advance(1);
    require(bar->showsScopeBar(), "They leave with the text, before the search ends");
    f.scene->setSafeAreaInsets({62, 0, 34, 0});
    f.advance(1);
    require(scopes().origin.y == 62, "The scopes go down with the keyboard");
    f.tap({350, 822});
    f.advance(1);
    require(!bar->showsScopeBar() && scroll->adjustedContentInset().top_ == 116, "The title comes back");
    require(!search->isActive() && frame().size.width == 346, "The way out is beside the field");

    page->navigationItem()->setPreferredSearchBarPlacement(SearchBarPlacement::Stacked);
    f.advance(1);
    require(frame() == lightmorph::Rect{16, 116, 370, 44}, "It goes below the title");
    require(scroll->adjustedContentInset().bottom_ == 34, "The bottom is the content's again");
    f.tap(f.centerOf(bar));
    bar->searchTextField()->insertText("a");
    f.advance(1);
    require(frame().origin.y == 62 && frame().size.height == 44, "It is not in the title's place");
    require(scopes() == lightmorph::Rect{16, 116, 370, 36}, "The scopes are not below it");
    require(scroll->adjustedContentInset().top_ == 152, "Nor the content below them");
}

// A phone has it at the bottom, unless there is something else there, and opens it where it is.
void beginsAsAButton() {
    ComponentScene f({402, 874});
    auto traits = f.scene->traitCollection();
    traits.userInterfaceIdiom = UserInterfaceIdiom::Phone;
    traits.horizontalSizeClass = UserInterfaceSizeClass::Compact;
    f.scene->setTraitCollection(traits);
    f.scene->setSafeAreaInsets({62, 0, 34, 0});
    const auto page = std::make_shared<ViewController>();
    page->setTitle("Mail");
    const auto item = page->navigationItem();
    const auto next = std::make_shared<BarButtonItem>("Continue");
    item->setRightBarButtonItem(next);
    const auto search = SearchController::create();
    item->setSearchController(search);
    item->setPreferredSearchBarPlacement(SearchBarPlacement::IntegratedButton);
    const auto navigation = std::make_shared<NavigationController>();
    navigation->setViewControllers({page});
    f.window->setRootViewController(navigation);
    f.advance(0.5);
    const auto bar = search->searchBar();
    const auto place = [&](const std::shared_ptr<View> &view) {
        const auto origin = view->convertPointToView({0, 0}, f.window).value();
        return lightmorph::Rect{origin.x, origin.y, view->bounds().size.width, view->bounds().size.height};
    };
    const lightmorph::Rect button{177, 798, 48, 48};
    require(place(bar) == button, "It is not a button in the middle of the bottom");
    // A long press is that of a button, not one for its text.
    f.send(PointerPhase::Began, f.centerOf(bar));
    f.advance(1);
    const auto drawnSide = [&] {
        const auto glass = bar->searchTextField()->superview();
        return glass->convertDrawnPointToView({48, 0}, f.window)->x -
               glass->convertDrawnPointToView({0, 0}, f.window)->x;
    };
    require(drawnSide() > 60, "The glass does not lift while it is held");
    f.send(PointerPhase::Cancelled, f.centerOf(bar));
    f.advance(1);
    require(!search->isActive() && drawnSide() < 49, "A cancelled press opens it");
    f.tap(f.centerOf(bar));
    f.advance(1);
    require(search->isActive() && place(bar) == lightmorph::Rect{28, 798, 346, 48}, "It does not open");
    f.tap({350, 822});
    f.advance(1);
    require(!search->isActive() && place(bar) == button, "It does not close where it was");

    // The last one of the bar.
    item->setSearchBarPlacementAllowsToolbarIntegration(false);
    f.advance(0.5);
    const lightmorph::Point last{402 - 16 - 22, 62 + 22};
    require(bar->alpha() == 0 && place(next->view()).origin.x < last.x - 44, "The items make no room for it");
    f.tap(last);
    f.advance(1);
    require(search->isActive() && bar->alpha() == 1, "The button of the bar does not open it");
    require(place(bar) == lightmorph::Rect{16, 62, 370, 44}, "The field does not take the bar's place");
    require(
        navigation->navigationBar()->alpha() == 0 && navigation->navigationBar()->frame().origin.y == 62,
        "The bar does not fade away where it is"
    );
    f.tap(last);
    f.advance(1);
    require(!search->isActive() && bar->alpha() == 0, "It does not go back to the bar");
    require(navigation->navigationBar()->alpha() == 1, "The bar does not come back");

    // A field that may not be at the bottom has no room in the bar either, unless the phone is on its side.
    item->setPreferredSearchBarPlacement(SearchBarPlacement::Integrated);
    f.advance(0.5);
    require(bar->alpha() == 0 && place(next->view()).origin.x < last.x - 44, "The field is not a button");
    traits.verticalSizeClass = UserInterfaceSizeClass::Compact;
    f.scene->setTraitCollection(traits);
    f.advance(0.5);
    require(bar->alpha() == 1 && place(bar).size.width == 185, "It is not a field in the bar on its side");
}

// Its bars, whose glass is as high as the navigation bar's, reach out of the safe area.
// A phone with its camera at one side only, on its side: nothing leaves the screen at the other.
void keepsItsItemsOnTheScreen() {
    for (const bool right : {false, true}) {
        ComponentScene f({874, 402});
        auto traits = f.scene->traitCollection();
        traits.userInterfaceIdiom = UserInterfaceIdiom::Phone;
        traits.verticalSizeClass = UserInterfaceSizeClass::Compact;
        f.scene->setTraitCollection(traits);
        f.scene->setSafeAreaInsets({20, right ? 0.0 : 48.0, 20, right ? 48.0 : 0.0});
        const auto page = std::make_shared<ViewController>();
        const auto item = page->navigationItem();
        const auto search = SearchController::create();
        item->setSearchController(search);
        item->setPreferredSearchBarPlacement(SearchBarPlacement::IntegratedButton);
        item->setSearchBarPlacementAllowsToolbarIntegration(false);
        const auto first = std::make_shared<BarButtonItem>("Edit");
        const auto last = std::make_shared<BarButtonItem>("Continue");
        item->setLeftBarButtonItem(first);
        item->setRightBarButtonItem(last);
        const auto navigation = std::make_shared<NavigationController>();
        navigation->setViewControllers({page});
        f.window->setRootViewController(navigation);
        f.advance(0.5);
        const auto edges = [&](const std::shared_ptr<View> &view) {
            const double x = view->convertPointToView({0, 0}, f.window).value().x;
            return std::pair{x, x + view->bounds().size.width};
        };
        const double start = right ? 20 : 24;
        const double end = 874 - (right ? 24 : 20);
        require(
            edges(first->view()).first >= start && edges(first->view()).first < start + 12,
            "The first item is not at its side"
        );
        require(edges(last->view()).second < end - 44, "The last item is under the search's button");
        f.tap({end - 22, 42});
        f.advance(1);
        require(search->isActive(), "The search's button is not at its side");
        const auto [left, over] = edges(search->searchBar());
        require(near(left, start) && near(over, end), "The field does not take the row");
    }
}

void lieOnTheSide() {
    ComponentScene f({874, 402});
    auto traits = f.scene->traitCollection();
    traits.userInterfaceIdiom = UserInterfaceIdiom::Phone;
    f.scene->setTraitCollection(traits);
    f.scene->setSafeAreaInsets({20, 62, 20, 62});
    const auto page = std::make_shared<ViewController>();
    page->setTitle("Mail");
    const auto scroll = std::make_shared<ScrollView>();
    scroll->setContentSize({874, 2000});
    page->setView(scroll);
    const auto item = page->navigationItem();
    const auto search = SearchController::create();
    item->setSearchController(search);
    item->setPreferredSearchBarPlacement(SearchBarPlacement::IntegratedButton);
    const auto next = std::make_shared<BarButtonItem>("Continue");
    item->setRightBarButtonItem(next);
    const auto share = std::make_shared<BarButtonItem>("Share");
    page->setToolbarItems({share});
    const auto navigation = std::make_shared<NavigationController>();
    navigation->setViewControllers({page});
    f.window->setRootViewController(navigation);
    f.advance(0.5);
    // Turning it lays them out again.
    traits.verticalSizeClass = UserInterfaceSizeClass::Compact;
    f.scene->setTraitCollection(traits);
    f.advance(0.5);
    const auto bar = search->searchBar();
    const auto place = [&](const std::shared_ptr<View> &view) {
        const auto origin = view->convertPointToView({0, 0}, f.window).value();
        return lightmorph::Rect{origin.x, origin.y, view->bounds().size.width, view->bounds().size.height};
    };
    require(place(bar) == lightmorph::Rect{415, 334, 44, 44}, "The button is not in the middle");
    f.tap(f.centerOf(bar));
    f.scene->setSafeAreaInsets({20, 62, 224, 62});
    f.advance(1);
    require(place(bar) == lightmorph::Rect{140, 126, 594, 44}, "The field is not over the keyboard");
    require(bar->searchTextField()->bounds().size.width == 538, "The way out has no room");
    f.key(Key::Escape);
    f.scene->setSafeAreaInsets({20, 62, 20, 62});
    f.advance(1);

    // With a toolbar it is in the navigation bar, whose place its field takes.
    navigation->setToolbarHidden(false, false);
    f.advance(0.5);
    const auto tool = place(share->view());
    const auto text = place(next->view());
    require(near(text.origin.x + text.size.width, 836 - 44 - 12 - 4), "The items are not beside the button");
    require(
        near(tool.origin.y + tool.size.height / 2, 356) && tool.origin.x < 62, "The toolbar is not there"
    );
    f.tap({814, 42});
    f.advance(1);
    require(search->isActive() && place(bar).origin.x == 38, "The field does not take the bar's place");
    require(place(bar).size.width == 798 && place(bar).origin.y < 40, "It does not fill the bar's row");
    require(scroll->adjustedContentInset().top_ == 74, "The content is not below it");
    require(scroll->contentOffset().y == -74, "The content goes under it");
}

// Elsewhere it is at the end of the bar's row, where it grows while it is active and the title stays.
void joinsTheBar() {
    ComponentScene f({834, 1210});
    auto traits = f.scene->traitCollection();
    traits.userInterfaceIdiom = UserInterfaceIdiom::Pad;
    traits.horizontalSizeClass = UserInterfaceSizeClass::Regular;
    f.scene->setTraitCollection(traits);
    f.scene->setSafeAreaInsets({32, 0, 20, 0});
    auto page = std::make_shared<ViewController>();
    page->setTitle("Mail");
    auto scroll = std::make_shared<ScrollView>();
    scroll->setContentSize({834, 3000});
    page->setView(scroll);
    const auto search = SearchController::create();
    const auto item = std::make_shared<BarButtonItem>("Edit");
    page->navigationItem()->setRightBarButtonItem(item);
    page->navigationItem()->setSearchController(search);
    auto navigation = std::make_shared<NavigationController>();
    navigation->setViewControllers({page});
    f.window->setRootViewController(navigation);
    f.advance(0.5);
    const auto bar = search->searchBar();
    const auto place = [&](const std::shared_ptr<View> &view) {
        const auto origin = view->convertPointToView({0, 0}, f.window).value();
        return lightmorph::Rect{origin.x, origin.y, view->bounds().size.width, view->bounds().size.height};
    };
    require(place(bar) == lightmorph::Rect{584, 32, 240, 44}, "It is at the end of the row");
    require(scroll->adjustedContentInset().top_ == 86, "It takes no room below the title");
    // In a lower bar all of it is lower.
    navigation->navigationBar()->setItemHeight(36);
    f.advance(0.5);
    require(
        place(bar) == lightmorph::Rect{584, 32, 240, 36}, "The field is not as high as the bar's buttons"
    );
    require(scroll->adjustedContentInset().top_ == 78, "The content does not follow the bar");
    require(
        near(bar->searchTextField()->font().pointSize(), 17 * 36.0 / 44), "Its text is that of another bar"
    );
    require(bar->searchTextField()->superview()->alpha() == 1, "Its text fades as that of one that hides");
    navigation->navigationBar()->setSearchWidth(180);
    f.advance(0.5);
    require(place(bar) == lightmorph::Rect{644, 32, 180, 36}, "It has another width");
    // As in the toolbars of macOS: nothing between those that share a glass, and the same to the sides.
    const double before = place(item->view()).origin.x;
    navigation->navigationBar()->setItemSpacing(7.5);
    f.advance(0.5);
    require(place(item->view()).origin.x != before, "The items stay where they were");
    // Those that are nearer begin to join nearer too, or they would be joined at rest.
    const auto smoothness = [&] {
        double found = 0;
        const std::function<void(const lightmorph::Layer &, bool)> visit = [&](const lightmorph::Layer &layer,
                                                                               bool isGlass) {
            isGlass = isGlass || layer.name() == "NavigationBarPlatterGlass";
            if (const auto *field = dynamic_cast<const lightmorph::SDFLayer *>(&layer); field && isGlass) {
                found = std::max(found, field->smoothness());
            }
            for (const auto &each : layer.sublayers()) {
                visit(*each, isGlass);
            }
        };
        visit(*navigation->navigationBar()->layer(), false);
        return found;
    };
    require(smoothness() == 7.5, "The glass of the items is joined at rest");
    navigation->navigationBar()->setItemSpacing(std::nullopt);
    f.advance(0.5);
    require(smoothness() == 12, "The glass of the items joins as if they were near");
    navigation->navigationBar()->setSearchWidth(240);
    navigation->navigationBar()->setItemHeight(44);
    f.advance(0.5);
    const auto edit = place(item->view());
    require(edit.origin.x + edit.size.width < 584, "The items are before it");
    f.tap(f.centerOf(bar));
    f.advance(1);
    require(search->isActive() && place(bar) == lightmorph::Rect{544, 32, 280, 44}, "It grows");
    require(navigation->navigationBar()->alpha() == 1 && !bar->showsCancelButton(), "The title stays");
    require(near(place(item->view()).origin.x, edit.origin.x - 40), "The items make room for it");
    require(f.key(Key::Escape) && !search->isActive(), "Escape leaves it");
    f.advance(1);
    require(place(bar).size.width == 240, "It is itself again");
    f.tap(f.centerOf(bar));
    f.advance(1);
    bar->setScopeButtonTitles({"All", "Mine"});
    f.advance(0.5);
    require(!bar->showsScopeBar(), "Its scopes wait for a text");
    const auto scopes = segmentedControlIn(bar);
    bar->searchTextField()->insertText("a");
    f.advance(0.05);
    const double shown = scroll->bounds().origin.y;
    require(bar->showsScopeBar(), "They come with it");
    require(scroll->contentOffset().y == -122 && shown < -86 && shown > -122, "The content goes along");
    require(place(scopes).size.width == 390, "They have another width as they come");
    // Down with the content, and straight although the field grows meanwhile.
    search->setActive(false);
    f.advance(1);
    search->setScopeActivation(SearchScopeActivation::OnSearchActivation);
    search->setActive(true);
    for (int frame = 0; frame < 20; ++frame) {
        f.advance(1.0 / 60);
        const auto now = place(scopes);
        require(near(now.origin.x, 222, 0.5) && now.origin.y >= 50 && now.origin.y <= 86, "They do not");
    }
    bar->searchTextField()->insertText("a");
    f.advance(1);
    require(scroll->bounds().origin.y == -122, "To its place");
    require(place(scopes) == lightmorph::Rect{222, 86, 390, 36}, "In a row of their own, in the middle");
    require(place(bar) == lightmorph::Rect{544, 32, 280, 44}, "The field stays where it is");
    require(scroll->adjustedContentInset().top_ == 122, "What is below makes room for them");
    f.tap({520, 104});
    require(bar->selectedScopeButtonIndex() == 1, "They are touched out of the bar");
    f.key(Key::Delete);
    require(bar->showsScopeBar(), "They stay without it");
    f.key(Key::Escape);
    require(!bar->showsScopeBar() && place(scopes).origin.y == 86, "They leave where they are");
    require(scroll->bounds().origin.y < -86, "The content comes back along");
    f.advance(0.05);
    search->setActive(true);
    bar->searchTextField()->insertText("a");
    f.advance(0.05);
    search->setActive(false);
    f.advance(1);
    require(scroll->adjustedContentInset().top_ == 86, "And their room with them");
    require(scroll->bounds().origin.y == -86, "To where it was, however often it turned around");
    require(f.window->hitTest({520, 104}).get() != scopes.get(), "Nothing of them is left to touch");
    search->setActive(true);
    bar->searchTextField()->insertText("a");
    f.advance(1);
    search->setScopeActivation(SearchScopeActivation::Manual);
    bar->setShowsScopeBar(false);
    f.advance(0.5);
    require(scroll->adjustedContentInset().top_ == 86, "An app can say when");
    bar->searchTextField()->resignFirstResponder();
    require(search->isActive(), "A search with a text goes on");
    bar->searchTextField()->becomeFirstResponder();
    bar->setText("");
    bar->searchTextField()->resignFirstResponder();
    require(!search->isActive(), "One without it ends with its editing");
    f.advance(1);
    item->setMenu(Menu::create({Action::create("Copy", nullptr, {}, [](Action &) {})}));
    search->setActive(true);
    f.advance(1);
    const double left = place(item->view()).origin.x;
    f.tap(f.centerOf(item->view()));
    f.advance(1);
    require(!bar->searchTextField()->isFirstResponder(), "A menu has the keyboard");
    require(
        search->isActive() && near(place(item->view()).origin.x, left),
        "The search and the items stay below it"
    );
    require(f.key(Key::Escape) && search->isActive(), "Escape is the menu's");
    require(bar->searchTextField()->isFirstResponder(), "Which gives the keyboard back");
    f.advance(1);
    const auto alert = AlertController::create("Delete?", {}, AlertController::Style::ActionSheet);
    alert->addAction(AlertAction::create("Delete", AlertAction::Style::Destructive));
    alert->popoverPresentationController()->setSourceItem(item);
    page->present(alert);
    f.advance(1);
    require(alert->isFirstResponder() && search->isActive(), "Neither does an alert end it");
    page->dismiss(true);
    f.advance(1);
    require(bar->searchTextField()->isFirstResponder(), "And it gives the keyboard back too");
    f.key(Key::Escape);
    require(!search->isActive(), "Then Escape is the search's");
    page->navigationItem()->setSearchController(nullptr);
    f.advance(1);
    const auto alone = place(item->view());
    require(alone.origin.x + alone.size.width > 800, "The items have the end of the row again");
}

// The page of a split view takes its search with it when the split view collapses, and back.
void changesItsNavigation() {
    ComponentScene f({1000, 874});
    f.becomePad();
    auto page = std::make_shared<ViewController>();
    const auto search = SearchController::create();
    page->navigationItem()->setSearchController(search);
    auto split = std::make_shared<SplitViewController>();
    split->setViewController(std::make_shared<ViewController>(), SplitViewController::Column::Primary);
    split->setViewController(page, SplitViewController::Column::Secondary);
    f.window->setRootViewController(split);
    f.advance(1);
    const auto isShown = [&] {
        const auto bar = search->searchBar();
        return bar->window() == f.window && search->parentViewController() == page &&
               bar->isDescendantOfView(page->navigationController()->view());
    };
    require(isShown(), "The page does not show its search");
    for (const bool compact : {true, false, true}) {
        auto traits = f.scene->traitCollection();
        traits.horizontalSizeClass =
            compact ? UserInterfaceSizeClass::Compact : UserInterfaceSizeClass::Regular;
        f.scene->setTraitCollection(traits);
        f.window->setFrame({0, 0, compact ? 402.0 : 1000.0, 874});
        f.advance(1);
        require(split->isCollapsed() == compact && isShown(), "The search does not follow its page");
    }
}

// A large title over a search field is unfolded from the start, and when what covered it goes away.
void unfoldsTheTitle() {
    ComponentScene f({1000, 874});
    f.becomePad();
    auto page = std::make_shared<ViewController>();
    page->setTitle("Mail");
    auto scroll = std::make_shared<ScrollView>();
    page->setView(scroll);
    scroll->setContentSize({300, 400});
    page->navigationItem()->setLargeTitleDisplayMode(LargeTitleDisplayMode::Always);
    page->navigationItem()->setSearchController(SearchController::create());
    page->navigationItem()->setPreferredSearchBarPlacement(SearchBarPlacement::Stacked);
    page->navigationItem()->setHidesSearchBarWhenScrolling(false);
    auto navigation = std::make_shared<NavigationController>();
    navigation->navigationBar()->setPrefersLargeTitles(true);
    navigation->setViewControllers({page});
    auto split = std::make_shared<SplitViewController>();
    split->setViewController(navigation, SplitViewController::Column::Primary);
    split->setViewController(std::make_shared<ViewController>(), SplitViewController::Column::Secondary);
    f.window->setRootViewController(split);
    f.advance(1);
    const auto inset = [&] { return scroll->adjustedContentInset().top_; };
    const double unfolded = inset();
    // The safe area, the row of the buttons, the title and the field.
    require(unfolded > 32 + 44 + 40 + 54, "The title is folded at the beginning");

    auto traits = f.scene->traitCollection();
    traits.horizontalSizeClass = UserInterfaceSizeClass::Compact;
    f.scene->setTraitCollection(traits);
    f.window->setFrame({0, 0, 402, 874});
    f.advance(1);
    require(split->isCollapsed() && navigation->viewControllers().size() == 2, "The page does not cover it");
    navigation->popViewController();
    f.advance(1);
    require(
        near(inset(), unfolded) && near(scroll->contentOffset().y, -unfolded), "The title returns folded"
    );

    // One that the finger folded stays as it was.
    scroll->setContentSize({300, 3000});
    scroll->setContentOffset({0, 200});
    f.advance(1);
    const double offset = scroll->contentOffset().y;
    navigation->pushViewController(std::make_shared<ViewController>());
    f.advance(1);
    navigation->popViewController();
    f.advance(1);
    require(
        near(scroll->contentOffset().y, offset) && inset() < unfolded - 40, "The title unfolds by itself"
    );
}

// Below a title the bar gives its room to the content as it scrolls, before a large title gives its own.
void hidesWhileScrolling(bool large) {
    ComponentScene f({400, 800});
    auto page = std::make_shared<ViewController>();
    page->setTitle("Mail");
    auto scroll = std::make_shared<ScrollView>();
    page->setView(scroll);
    scroll->setContentSize({400, 3000});
    const auto search = SearchController::create();
    page->navigationItem()->setSearchController(search);
    page->navigationItem()->setPreferredSearchBarPlacement(SearchBarPlacement::Stacked);
    auto navigation = std::make_shared<NavigationController>();
    navigation->navigationBar()->setPrefersLargeTitles(large);
    navigation->setViewControllers({page});
    f.window->setRootViewController(navigation);
    f.advance(0.5);
    const auto bar = search->searchBar();
    const auto inset = [&] { return scroll->adjustedContentInset().top_; };
    const auto shown = [&] { return bar->bounds().size.height; };
    const double hidden = inset();
    require(shown() == 0 && near(scroll->contentOffset().y, -hidden), "It begins hidden");

    // The finger moves the content 1:1, and the bar's bottom with it.
    const auto drag = [&](double distance, auto &&check) {
        const double start = scroll->contentOffset().y;
        f.send(PointerPhase::Began, {200, 500});
        for (int step = 1; step <= 40; ++step) {
            f.send(PointerPhase::Moved, {200, 500 + distance * step / 40});
            check(scroll->contentOffset().y - start);
        }
        // Held, so that nothing throws it.
        for (int step = 0; step < 12; ++step) {
            f.send(PointerPhase::Moved, {200, 500 + distance});
        }
        f.send(PointerPhase::Ended, {200, 500 + distance});
        f.advance(1.5);
    };
    // As far as Apple's goes with the same drags: the first ten points are the finger's.
    drag(-150, [](double) {});
    require(near(scroll->contentOffset().y, 140 - hidden, 1), "The content does not go with the finger");
    double held = 0;
    drag(190, [&](double) { held = shown(); });
    require(near(held, 28.33, 2), "It does not come with the finger, but to " + std::to_string(held));
    require(shown() == 44, "More than half does not bring it");
    drag(-28, [&](double) { held = shown(); });
    require(near(held, 26, 1) && shown() == 44, "Less than half hides it");
    drag(-44, [&](double) { held = shown(); });
    require(near(held, 10, 1) && shown() == 0, "More than half does not hide it");
    drag(70, [](double) {});
    const double whole = inset();
    const double top = topOf(f, bar);
    require(shown() == 44 && near(whole - top, 54), "It shows at the top of the content");
    require(near(whole - hidden, 54), "It does not have its room");

    double previous = 44;
    drag(-140, [&](double moved) {
        const double left = std::clamp(44 - moved, 0.0, 44.0);
        require(near(shown(), left, 0.51), "Its height is what the content leaves");
        require(shown() <= previous && previous - shown() < 6, "It jumps");
        require(shown() <= 0 || near(topOf(f, bar), top, 0.51), "Its top stays");
        require(
            moved > 52 || near(navigation->navigationBar()->bounds().size.height + 54, whole, 0.51),
            "The title waits for it"
        );
        previous = shown();
    });
    require(shown() == 0 && near(inset(), 54, 0.51), "Its room is the content's");
    require(!f.window->hitTest({200, top + 20})->isDescendantOfView(bar), "It takes touches while hidden");

    scroll->setContentOffset({0, -whole}, true);
    previous = 0;
    for (int step = 0; step < 60; ++step) {
        f.advance();
        require(shown() >= previous, "It goes back on its way");
        previous = shown();
    }
    require(shown() == 44 && near(inset(), whole), "Going to the top brings it back");
    require(near(scroll->contentOffset().y, -whole), "The content is below it");

    drag(-30, [](double) {});
    require(shown() == 44 && near(scroll->contentOffset().y, -whole), "Less than half brings it back");
    drag(-46, [](double) {});
    require(shown() == 0 && near(scroll->contentOffset().y, 54 - whole), "More than half hides it");
    require(near(inset(), whole - 54), "The title stays");

    navigation->pushViewController(std::make_shared<ViewController>());
    f.advance(1.5);
    navigation->popViewController();
    f.advance(1.5);
    require(shown() == 0 && near(scroll->contentOffset().y, 54 - whole), "Coming back shows it");

    search->setActive(true);
    f.advance(1);
    require(shown() == 44, "An active search is whole");
    scroll->setContentOffset({0, 300});
    f.advance(0.5);
    require(shown() == 44, "Its results do not hide it");
    search->setActive(false);
    f.advance(1);
    require(shown() == 0, "It leaves with the search when the content is away from its top");

    page->navigationItem()->setHidesSearchBarWhenScrolling(false);
    f.advance(0.5);
    require(shown() == 44, "One that does not hide is there again");
    page->navigationItem()->setHidesSearchBarWhenScrolling(true);
    f.advance(0.5);
    require(shown() == 44, "It hides before the content scrolls");
    page->navigationItem()->setHidesSearchBarWhenScrolling(false);
    scroll->setContentOffset({0, 600});
    f.advance(0.5);
    require(shown() == 44, "It stays");
    f.advance(1.5);
    require(!f.scene->hasPendingUpdates(), "It does not rest");
}

// Content that fits once the bar above it gave its room folds it, and can bring it back.
void foldsOverShortContent(bool large) {
    ComponentScene f({400, 800});
    auto page = std::make_shared<ViewController>();
    page->setTitle("Mail");
    auto scroll = std::make_shared<ScrollView>();
    page->setView(scroll);
    scroll->setContentSize({400, 720});
    const auto search = SearchController::create();
    page->navigationItem()->setSearchController(large ? nullptr : search);
    page->navigationItem()->setPreferredSearchBarPlacement(SearchBarPlacement::Stacked);
    auto navigation = std::make_shared<NavigationController>();
    navigation->navigationBar()->setPrefersLargeTitles(large);
    navigation->setViewControllers({page});
    f.window->setRootViewController(navigation);
    f.advance(0.5);
    f.drag({200, 400}, {200, 500});
    f.advance(1);
    const double whole = scroll->adjustedContentInset().top_;
    require(whole > 100, "The bar does not unfold");
    for (const bool away : {true, false, true}) {
        f.drag({200, 400}, {200, away ? 300.0 : 500.0});
        f.advance(1);
        const double rest = away ? 54 : whole;
        require(near(scroll->contentOffset().y, -rest), "Short content does not rest below the bar");
        require(near(scroll->adjustedContentInset().top_, rest), "Short content does not fold the bar");
        require(large || search->searchBar()->bounds().size.height == (away ? 0 : 44), "Nor its search");
    }
}

// A few rows leave the search hidden until a drag, either way, and a touch does not move them.
void waitsOverFewRows(bool large) {
    ComponentScene f({400, 800});
    auto page = std::make_shared<ViewController>();
    page->setTitle("Mail");
    auto scroll = std::make_shared<ScrollView>();
    page->setView(scroll);
    scroll->setContentSize({400, 156});
    scroll->setAlwaysBounceVertical(true);
    const auto search = SearchController::create();
    page->navigationItem()->setSearchController(search);
    page->navigationItem()->setPreferredSearchBarPlacement(SearchBarPlacement::Stacked);
    auto navigation = std::make_shared<NavigationController>();
    navigation->navigationBar()->setPrefersLargeTitles(large);
    navigation->setViewControllers({page});
    f.window->setRootViewController(navigation);
    f.advance(0.5);
    const double hidden = scroll->contentOffset().y;
    const auto shown = [&] { return search->searchBar()->bounds().size.height; };
    f.tap({200, 200});
    f.advance(0.2);
    require(shown() == 0 && scroll->contentOffset().y == hidden, "A touch does not open it");
    f.drag({200, 600}, {200, 540});
    f.advance(1);
    require(shown() == 44 && near(scroll->contentOffset().y, hidden - 54), "A drag does");

    // Below the title the scopes make the bar taller, and the field stays as it is all the way.
    const auto field = search->searchBar()->searchTextField();
    search->searchBar()->setScopeButtonTitles({"All", "Mine"});
    search->setActive(true);
    f.advance(1);
    field->insertText("a");
    for (int frame = 0; frame < 30; ++frame) {
        f.advance(1.0 / 60);
        require(field->bounds().size.height == 44, "The field gives its height to the scopes");
    }
    require(near(scroll->adjustedContentInset().top_, 5 + 54 + 36, 0.1), "The bar has no room for them");
    search->setScopeActivation(SearchScopeActivation::OnSearchActivation);
    for (const bool active : {false, true, false}) {
        search->setActive(active);
        for (int frame = 0; frame < 30; ++frame) {
            f.advance(1.0 / 60);
            require(field->bounds().size.height == 44, "Nor as the search begins or ends");
        }
    }
}
} // namespace

int main() {
    hidesWhileScrolling(false);
    hidesWhileScrolling(true);
    foldsOverShortContent(false);
    foldsOverShortContent(true);
    waitsOverFewRows(false);
    waitsOverFewRows(true);
    unfoldsTheTitle();
    changesItsNavigation();
    tokens();
    floats();
    beginsAsAButton();
    lieOnTheSide();
    keepsItsItemsOnTheScreen();
    joinsTheBar();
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
    page->navigationItem()->setHidesSearchBarWhenScrolling(false);
    f.advance(0.5);
    const auto bar = search->searchBar();
    require(bar->window() == f.window, "The navigation controller shows the search bar");
    require(scroll->adjustedContentInset().top_ == plain + 54, "The content makes room for it");
    require(near(topOf(f, bar), plain), "It lies below the large title");
    const auto largeTitle = [&] {
        const auto &views = scroll->subviews();
        const auto found = std::ranges::find_if(views, [](const auto &view) {
            return std::ranges::any_of(view->subviews(), [](const auto &child) {
                const auto label = std::dynamic_pointer_cast<Label>(child);
                return label && label->text() == "Mail";
            });
        });
        require(found != views.end(), "The large title is in the content");
        return *found;
    }();
    require(largeTitle->alpha() == 1, "The large title shows");

    const double resting = topOf(f, bar);
    f.tap(f.centerOf(bar));
    require(search->isActive() && observer->events == "w", "Touching the field begins the search");
    f.advance(1);
    require(observer->events == "wp" && bar->showsCancelButton(), "The bar shows the way out");
    require(topOf(f, bar) < 20 && navigation->navigationBar()->alpha() == 0, "It takes the title's place");
    require(largeTitle->alpha() == 0, "The large title leaves with its bar");
    require(results->view()->isHidden(), "There are no results without a text");
    bar->searchTextField()->insertText("a");
    f.advance(0.1);
    require(!results->view()->isHidden() && observer->updates.back() == "a", "The results cover the content");
    require(f.window->hitTest({200, 400}) == results->view(), "The results take the touches");

    f.tap({400 - 16 - 22, topOf(f, bar) + 22});
    f.advance(1);
    require(!search->isActive() && observer->events == "wpxd", "The way out ends the search");
    require(bar->text().empty() && !bar->searchTextField()->isEditing(), "Ending clears the text");
    require(largeTitle->alpha() == 1, "The large title comes back");
    require(
        near(topOf(f, bar), resting) && navigation->navigationBar()->alpha() == 1, "The title comes back"
    );
    require(f.window->hitTest({200, 600}) == scroll, "The content takes its touches again");
    f.advance(1.5);
    require(!f.scene->hasPendingUpdates(), "The search rests");

    // Without results of its own, a touch outside ends the search where it dims the content.
    search->setObscuresBackgroundDuringPresentation(true);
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
