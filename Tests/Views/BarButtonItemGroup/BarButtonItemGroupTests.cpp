//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Views/NavigationBar/Internal/ItemButton.h"
#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include "Morphglass/Menus/DeferredMenuElement/DeferredMenuElement.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Views/BarButtonItem/BarButtonItemGroup.h"
#include "Morphglass/Views/NavigationItem/NavigationItem.h"
#include <iostream>

namespace {
using namespace morphglass;
using namespace morphglass::testing;

struct Stage : ComponentScene {
    std::shared_ptr<ViewController> page = std::make_shared<ViewController>();
    std::vector<std::shared_ptr<BarButtonItem>> items;
    int performed = 0;

    explicit Stage(double width) : ComponentScene({width, 600}) {
        page->navigationItem()->setTitle("Document");
        const auto navigation = std::make_shared<NavigationController>();
        navigation->pushViewController(page, false);
        window->setRootViewController(navigation);
        for (const char *symbol : {"star", "heart", "tag", "flag", "pin"}) {
            auto item = std::make_shared<BarButtonItem>(symbol, [this] { ++performed; });
            item->setImage(Image::systemNamed(symbol));
            items.push_back(std::move(item));
        }
    }

    std::shared_ptr<View>
    find(const std::shared_ptr<View> &view, const std::shared_ptr<BarButtonItem> &item) const {
        const auto button = std::dynamic_pointer_cast<detail::navigationBar::ItemButton>(view);
        if (button && button->itemImage() == item->image() && button->currentTitle().value_or("").empty()) {
            return view;
        }
        for (const auto &child : view->subviews()) {
            if (auto found = find(child, item)) {
                return found;
            }
        }
        return nullptr;
    }

    // The horizontal position of the item in the window, or nothing if it is not shown.
    std::optional<double> position(const std::shared_ptr<BarButtonItem> &item) const {
        const auto view = find(window, item);
        return view ? std::optional(centerOf(view).x) : std::nullopt;
    }
};

using Groups = std::vector<std::shared_ptr<BarButtonItemGroup>>;

void separating() {
    Stage stage(800);
    const auto &items = stage.items;
    stage.page->navigationItem()->setTrailingItemGroups(
        {std::make_shared<BarButtonItemGroup>(std::vector(items.begin(), items.begin() + 4))}
    );
    stage.advance(0.2);
    const double together = stage.position(items[2]).value() - stage.position(items[1]).value();
    stage.page->navigationItem()->setTrailingItemGroups(
        {std::make_shared<BarButtonItemGroup>(std::vector{items[0], items[1]}),
         std::make_shared<BarButtonItemGroup>(std::vector{items[2], items[3]})}
    );
    stage.advance(0.2);
    std::vector<double> x;
    for (size_t index = 0; index < 4; ++index) {
        x.push_back(stage.position(items[index]).value());
    }
    require(x[0] < x[1] && x[1] < x[2] && x[2] < x[3], "The groups are not in reading order");
    require(near(x[2] - x[1], together + 4), "The groups are not apart");

    // The same with a space between items that are listed from the edge.
    stage.page->navigationItem()->setRightBarButtonItems(
        {items[3], items[2], BarButtonItem::fixedSpace(0), items[1], items[0]}
    );
    stage.advance(0.5);
    require(near(stage.position(items[0]).value(), x[0]), "A space does not separate the glass");
    require(stage.page->navigationItem()->trailingItemGroups().empty(), "The groups stayed");
}

void collapsing() {
    Stage stage(800);
    const auto &items = stage.items;
    const auto more = std::make_shared<BarButtonItemGroup>(std::vector{items[0], items[1], items[2]});
    const auto last = std::make_shared<BarButtonItemGroup>(std::vector{items[3], items[4]});
    stage.page->navigationItem()->setTrailingItemGroups({more, last});
    stage.advance(0.2);
    require(!more->isDisplayingRepresentativeItem() && stage.position(items[0]), "The items fit");

    const auto resize = [&](double width) {
        stage.scene->setBounds({0, 0, width, 600});
        stage.window->setFrame({0, 0, width, 600});
        stage.advance(0.2);
    };
    resize(320);
    require(
        more->isDisplayingRepresentativeItem() && !last->isDisplayingRepresentativeItem(),
        "The first group stays"
    );
    require(!stage.position(items[0]) && stage.position(items[4]), "The wrong items are shown");
    require(stage.position(more->representativeItem()).has_value(), "Nothing stands for the items");

    const auto deferred = std::dynamic_pointer_cast<DeferredMenuElement>(
        more->representativeItem()->menu()->children().front()
    );
    items[1]->setEnabled(false);
    deferred->fulfill([](DeferredMenuElement &) {});
    const auto &elements = deferred->fulfilledElements();
    require(elements.size() == 3 && elements.front()->title() == "star", "The menu does not have the items");
    std::dynamic_pointer_cast<morphglass::Action>(elements.front())->performWithSender(nullptr);
    require(stage.performed == 1, "The menu does not do what the item does");

    resize(800);
    require(
        stage.position(items[0]) && !stage.position(more->representativeItem()), "The items did not come back"
    );

    // One item alone, with and without another that stands for it.
    const auto own = std::make_shared<BarButtonItemGroup>(
        std::vector{items[0]}, std::make_shared<BarButtonItem>("Own", [] {})
    );
    const auto alone = std::make_shared<BarButtonItemGroup>(std::vector{items[1]});
    stage.page->navigationItem()->setTrailingItemGroups({own, alone, more, last});
    resize(200);
    require(
        own->isDisplayingRepresentativeItem() && !alone->isDisplayingRepresentativeItem(),
        "The wrong item alone gives way"
    );
}

void systemItems() {
    for (int index = 0; index <= static_cast<int>(BarButtonSystemItem::Close); ++index) {
        const auto system = static_cast<BarButtonSystemItem>(index);
        const auto item = BarButtonItem::systemItem(system);
        const bool written = system == BarButtonSystemItem::Edit || system == BarButtonSystemItem::Save;
        require(!item->title().empty(), "A system item has no name");
        require((item->image() == nullptr) == written, "A system item does not have its image");
        require(
            item->isProminent() ==
                (system == BarButtonSystemItem::Done || system == BarButtonSystemItem::Save),
            "The wrong items are prominent"
        );
    }
    int times = 0;
    BarButtonItem::systemItem(BarButtonSystemItem::Add, [&] { ++times; })->performAction();
    require(times == 1, "A system item does not perform its action");
}

// An item without glass comes to be where one that had it was, and is seen as before.
void withoutBackground() {
    Stage stage(800);
    const auto &items = stage.items;
    items[2]->setHidesSharedBackground(true);
    Groups groups;
    for (size_t index = 0; index < 3; ++index) {
        groups.push_back(std::make_shared<BarButtonItemGroup>(std::vector{items[index]}));
    }
    const auto isSeen = [&] {
        for (auto view = stage.find(stage.window, items[2]); view; view = view->superview()) {
            if (view->alpha() < 0.99) {
                return false;
            }
        }
        return stage.position(items[2]).has_value();
    };
    stage.page->navigationItem()->setLeadingItemGroups(groups);
    stage.advance(1);
    const double before = stage.position(items[2]).value();
    const double second = stage.position(items[1]).value();
    require(isSeen(), "The item without glass is not seen");
    stage.page->navigationItem()->setLeadingItemGroups({groups[1], groups[2]});
    stage.advance(1);
    require(isSeen(), "The item went with the glass that was there");
    require(
        near(before - stage.position(items[2]).value(), second - stage.position(items[1]).value()),
        "The item is not beside the others"
    );
    stage.page->navigationItem()->setLeadingItemGroups(groups);
    stage.advance(1);
    require(isSeen() && near(stage.position(items[2]).value(), before), "The item does not go back");
}
} // namespace

int main() {
    try {
        withoutBackground();
        systemItems();
        separating();
        collapsing();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
