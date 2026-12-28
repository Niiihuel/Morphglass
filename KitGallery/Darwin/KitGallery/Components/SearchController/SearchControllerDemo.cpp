//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/SearchController/SearchControllerDemo.h"
#include "Morphglass/Controllers/SearchController/SearchController.h"
#include "Morphglass/Controllers/TableViewController/TableViewController.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Views/BarButtonItem/BarButtonItem.h"
#include "Morphglass/Views/ListContent/ListContentConfiguration.h"
#include "Morphglass/Views/NavigationItem/NavigationItem.h"
#include "Morphglass/Views/SearchBar/SearchBar.h"
#include <algorithm>
#include <cctype>

using namespace morphglass;

namespace {
struct Person {
    std::string name;
    std::string field;
};

const std::vector<Person> people{
    {"Ada Lovelace", "Mathematics"},
    {"Alan Turing", "Mathematics"},
    {"Barbara Liskov", "Languages"},
    {"Dennis Ritchie", "Systems"},
    {"Donald Knuth", "Algorithms"},
    {"Edsger Dijkstra", "Algorithms"},
    {"Frances Allen", "Languages"},
    {"Grace Hopper", "Languages"},
    {"Hedy Lamarr", "Hardware"},
    {"Ivan Sutherland", "Graphics"},
    {"Katherine Johnson", "Mathematics"},
    {"Ken Thompson", "Systems"},
    {"Lynn Conway", "Hardware"},
    {"Margaret Hamilton", "Systems"},
    {"Radia Perlman", "Systems"},
};

std::string lowercased(std::string text) {
    std::ranges::transform(text, text.begin(), [](unsigned char c) { return std::tolower(c); });
    return text;
}

// The fields to filter by, while there are any, then the people that match.
class PeopleTable final : public TableViewController, public SearchResultsUpdating {
    public:
    PeopleTable() : TableViewController(TableViewStyle::InsetGrouped) {
        setTitle("Search Controller");
        filter();
    }

    size_t numberOfSections(TableView &) override {
        return fields_.empty() ? 1 : 2;
    }

    size_t numberOfRowsInSection(TableView &, size_t section) override {
        return showsFields(section) ? fields_.size() : shown_.size();
    }

    std::string titleForHeaderInSection(TableView &, size_t section) override {
        return showsFields(section) ? "Filter by Field" : "People";
    }

    std::shared_ptr<TableViewCell>
    cellForRowAtIndexPath(TableView &table, const IndexPath &indexPath) override {
        const auto cell = table.dequeueReusableCell("person", indexPath);
        auto content = cell->defaultContentConfiguration();
        const bool field = showsFields(indexPath.section);
        content.text = field ? fields_[indexPath.item] : shown_[indexPath.item].name;
        content.secondaryText = field ? "" : shown_[indexPath.item].field;
        content.image = Image::systemNamed(field ? "tag" : "person");
        cell->setContentConfiguration(std::make_shared<ListContentConfiguration>(content));
        return cell;
    }

    void didSelectRowAtIndexPath(TableView &table, const IndexPath &indexPath) override {
        table.deselectRowAtIndexPath(indexPath, true);
        if (!showsFields(indexPath.section)) {
            return;
        }
        const auto &field = search_->searchBar()->searchTextField();
        field->insertToken({Image::systemNamed("tag"), fields_[indexPath.item], {}}, field->tokens().size());
        updateSearchResults(*search_);
    }

    void updateSearchResults(SearchController &) override {
        filter();
        tableView()->reloadData();
    }

    protected:
    void viewDidLoad() override {
        TableViewController::viewDidLoad();
        tableView()->registerCell("person", [] {
            return std::make_shared<TableViewCell>(TableViewCellStyle::Value1);
        });
        search_ = SearchController::create();
        search_->setSearchResultsUpdater(std::static_pointer_cast<PeopleTable>(shared_from_this()));
        search_->searchBar()->setPlaceholder("Names and fields");
        search_->searchBar()->setScopeButtonTitles({"Names", "Fields"});
        navigationItem()->setSearchController(search_);
        const auto places = std::make_shared<BarButtonItem>("Place", nullptr);
        places->setImage(Image::systemNamed("ellipsis"));
        places->setMenu(
            Menu::create({
                choice(
                    "Below the Title",
                    [](const NavigationItem &item) {
                        return item.preferredSearchBarPlacement() == SearchBarPlacement::Stacked;
                    },
                    [](NavigationItem &item, bool on) {
                        item.setPreferredSearchBarPlacement(
                            on ? SearchBarPlacement::Stacked : SearchBarPlacement::Automatic
                        );
                    }
                ),
                choice(
                    "As a Button",
                    [](const NavigationItem &item) {
                        return item.preferredSearchBarPlacement() == SearchBarPlacement::IntegratedButton;
                    },
                    [](NavigationItem &item, bool on) {
                        item.setPreferredSearchBarPlacement(
                            on ? SearchBarPlacement::IntegratedButton : SearchBarPlacement::Automatic
                        );
                    }
                ),
                choice(
                    "Away from the Bottom",
                    [](const NavigationItem &item) {
                        return !item.searchBarPlacementAllowsToolbarIntegration();
                    },
                    [](NavigationItem &item, bool on) {
                        item.setSearchBarPlacementAllowsToolbarIntegration(!on);
                    }
                ),
                choice(
                    "Hides While Scrolling",
                    [](const NavigationItem &item) { return item.hidesSearchBarWhenScrolling(); },
                    [](NavigationItem &item, bool on) { item.setHidesSearchBarWhenScrolling(on); }
                ),
            })
        );
        navigationItem()->setRightBarButtonItem(places);
    }

    private:
    // A setting of the page's item that the menu turns on and off.
    std::shared_ptr<Action>
    choice(std::string title, bool (*isOn)(const NavigationItem &), void (*set)(NavigationItem &, bool)) {
        const auto item = navigationItem();
        const auto action =
            Action::create(std::move(title), [this, weak = std::weak_ptr(item), isOn, set](Action &) {
                // The item has the menu.
                if (const auto item = weak.lock()) {
                    set(*item, !isOn(*item));
                    updateChoices();
                }
            });
        choices_.emplace_back(action, isOn);
        action->setState(isOn(*item) ? MenuElementState::On : MenuElementState::Off);
        return action;
    }

    // One may turn another off.
    void updateChoices() {
        for (const auto &[action, isOn] : choices_) {
            action->setState(isOn(*navigationItem()) ? MenuElementState::On : MenuElementState::Off);
        }
    }

    bool showsFields(size_t section) const {
        return section == 0 && !fields_.empty();
    }

    void filter() {
        fields_.clear();
        std::string text;
        std::vector<SearchToken> tokens;
        if (search_) {
            text = lowercased(search_->searchBar()->text());
            tokens = search_->searchBar()->searchTextField()->tokens();
            if (search_->isActive() && tokens.empty()) {
                fields_ = {"Algorithms", "Hardware", "Languages", "Mathematics", "Systems"};
            }
        }
        const bool byField = search_ && search_->searchBar()->selectedScopeButtonIndex() == 1;
        shown_.clear();
        std::ranges::copy_if(people, std::back_inserter(shown_), [&](const Person &person) {
            return lowercased(byField ? person.field : person.name).find(text) != std::string::npos &&
                   std::ranges::all_of(tokens, [&](const auto &token) { return token.text == person.field; });
        });
    }

    std::shared_ptr<SearchController> search_;
    std::vector<std::pair<std::shared_ptr<Action>, bool (*)(const NavigationItem &)>> choices_;
    std::vector<std::string> fields_;
    std::vector<Person> shown_;
};
} // namespace

std::shared_ptr<ViewController> makeSearchControllerDemo() {
    return std::make_shared<PeopleTable>();
}
