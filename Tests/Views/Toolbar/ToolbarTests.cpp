//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/SegmentedControl/SegmentedControl.h"
#include "Morphglass/Views/Toolbar/Toolbar.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include <functional>
#include <iostream>

using namespace morphglass;
using namespace morphglass::testing;

namespace {
std::shared_ptr<BarButtonItem> box(double width) {
    class Box final : public View {
        public:
        double width = 0;

        lightmorph::Size sizeThatFits(lightmorph::Size) const override {
            return {width, 36};
        }
    };

    auto view = std::make_shared<Box>();
    view->width = width;
    auto item = std::make_shared<BarButtonItem>();
    item->setCustomView(view);
    return item;
}

struct Stage : ComponentScene {
    std::shared_ptr<Toolbar> bar = std::make_shared<Toolbar>();

    Stage() {
        root->view()->addSubview(bar);
        bar->setFrame({0, 700, 400, 44});
        advance();
    }

    // The glass capsules, from the left.
    std::vector<lightmorph::Rect> capsules() const {
        std::vector<lightmorph::Rect> result;
        for (const auto &view : bar->subviews()) {
            const auto size = view->bounds().size;
            result.push_back({view->center().x - size.width / 2, 0, size.width, size.height});
        }
        return result;
    }
};

void groupsItems() {
    Stage stage;
    stage.bar->setItems({box(40), box(40), BarButtonItem::flexibleSpace(), box(60)});
    stage.advance();
    auto capsules = stage.capsules();
    require(capsules.size() == 2, "A space separates the glass");
    require(near(capsules[0].origin.x, 16) && near(capsules[0].size.width, 104), "Neighbors share theirs");
    require(near(capsules[1].origin.x + capsules[1].size.width, 384), "A flexible space fills the row");
    stage.bar->setItems({box(40), BarButtonItem::fixedSpace(30), box(40)});
    stage.advance();
    capsules = stage.capsules();
    require(near(capsules[1].origin.x, 16 + 50 + 30 + 12), "A fixed space has its width");
    const auto alone = box(40);
    alone->setProminent(true);
    stage.bar->setItems({box(40), alone, box(40)});
    stage.advance();
    require(stage.capsules().size() == 3, "A prominent item has its own glass");
    stage.bar->setItems({BarButtonItem::flexibleSpace(), box(40), BarButtonItem::flexibleSpace()});
    stage.advance();
    require(near(stage.capsules()[0].origin.x + 25, 200), "Between two flexible spaces an item is centered");
}

void performsActions() {
    Stage stage;
    int performed = 0;
    const auto item = std::make_shared<BarButtonItem>("Edit", [&] { ++performed; });
    stage.bar->setItems({item});
    stage.advance();
    const auto button = stage.capsules()[0];
    const lightmorph::Point point{button.origin.x + button.size.width / 2, 722};
    stage.tap(point);
    require(performed == 1, "A tap performs the action");
    item->setEnabled(false);
    stage.advance();
    stage.tap(point);
    require(performed == 1, "Not a disabled one's");
}

void opensMenus() {
    Stage stage;
    const auto sort = std::make_shared<BarButtonItem>();
    sort->setMenu(Menu::create({Action::create("Name"), Action::create("Date")}));
    sort->setChangesSelectionAsPrimaryAction(true);
    const auto add = std::make_shared<BarButtonItem>("Add");
    stage.bar->setItems({add, BarButtonItem::flexibleSpace(), sort});
    stage.advance();
    const auto first = stage.bar->viewForItem(add);
    const auto last = stage.bar->viewForItem(sort);
    stage.tap(stage.centerOf(last));
    stage.advance(0.6);
    // The menu rises from the bar, so its last element is its uppermost.
    stage.key(Key::Down);
    stage.key(Key::Return);
    stage.advance(0.6);
    require(sort->title() == "Date", "The choice becomes the item's title");
    stage.bar->setSemanticContentAttribute(SemanticContentAttribute::ForceRightToLeft);
    stage.advance();
    require(stage.centerOf(first).x > stage.centerOf(last).x, "Right to left");
    stage.bar->setItems({add});
    stage.advance();
    require(stage.bar->viewForItem(add) && !stage.bar->viewForItem(sort), "Only for its own items");
}

bool holdsClosingMenu(const std::shared_ptr<View> &view) {
    return view->layer()->name() == "ReparentingView" ||
           std::ranges::any_of(view->subviews(), holdsClosingMenu);
}

void closesMenusBeyondTheirCard() {
    Stage stage;
    const auto card = std::make_shared<View>();
    card->setClipsToBounds(true);
    stage.root->view()->addSubview(card);
    card->setFrame({0, 100, 400, 60});
    card->addSubview(stage.bar);
    stage.bar->setFrame({0, 8, 400, 44});
    const auto sort = std::make_shared<BarButtonItem>();
    sort->setMenu(Menu::create({Action::create("Name"), Action::create("Date")}));
    stage.bar->setItems({sort});
    stage.advance();
    stage.tap(stage.centerOf(stage.bar->viewForItem(sort)));
    stage.advance(0.6);
    stage.key(Key::Escape);
    stage.advance(0.05);
    require(holdsClosingMenu(stage.root->view()), "The menu returns to its item");
    require(!holdsClosingMenu(card), "And the card does not cut it");
    stage.advance(3);
    require(!holdsClosingMenu(stage.root->view()), "Until it has closed");
}

void belongsToNavigation() {
    ComponentScene scene;
    const auto navigation = std::make_shared<NavigationController>();
    const auto first = std::make_shared<ViewController>();
    const auto second = std::make_shared<ViewController>();
    first->setToolbarItems({box(40)});
    navigation->setViewControllers({first}, false);
    scene.window->setRootViewController(navigation);
    scene.advance();
    require(near(first->view()->safeAreaInsets().bottom, 0), "Hidden at first");
    navigation->setToolbarHidden(false, true);
    scene.advance(1);
    const double covered = first->view()->safeAreaInsets().bottom;
    require(covered >= 44, "It insets the page");
    require(navigation->toolbar()->items() == first->toolbarItems(), "With the page's items");
    second->setToolbarItems({box(40), box(40)});
    navigation->pushViewController(second, true);
    scene.advance(2);
    require(navigation->toolbar()->items() == second->toolbarItems(), "Then the next page's");
    const auto glass = navigation->toolbar()->subviews().front();
    const auto place = glass->center();
    navigation->setToolbarHidden(true, true);
    scene.advance(0.15);
    require(!glass->isHidden(), "It goes little by little");
    scene.advance(1);
    require(near(second->view()->safeAreaInsets().bottom, 0), "Hidden, it insets nothing");
    require(glass->isHidden() && near(glass->center().y, place.y), "Its glass goes in its place");
    // What changes meanwhile does not bring it back.
    navigation->popViewController(false);
    scene.advance(1);
    require(navigation->toolbar()->subviews().front()->isHidden(), "Nor do other items");
    navigation->setToolbarHidden(false, true);
    scene.advance(1);
    require(!navigation->toolbar()->subviews().front()->isHidden(), "Until it is shown");
}

// A symbol wider than the room beside the padding of a group is not squeezed in its own circle.
void keepsTheShapeOfASymbol() {
    ComponentScene f({402, 874});
    auto toolbar = std::make_shared<Toolbar>();
    f.root->view()->addSubview(toolbar);
    toolbar->setFrame({0, 780, 402, 48});
    auto item = std::make_shared<BarButtonItem>();
    item->setImage(Image::systemNamed("book"));
    toolbar->setItems({item}, false);
    f.advance();
    std::function<std::shared_ptr<ImageView>(const std::shared_ptr<View> &)> find =
        [&](const std::shared_ptr<View> &view) -> std::shared_ptr<ImageView> {
        if (auto image = std::dynamic_pointer_cast<ImageView>(view); image && image->image()) {
            return image;
        }
        for (const auto &child : view->subviews()) {
            if (auto found = find(child)) {
                return found;
            }
        }
        return nullptr;
    };
    const auto image = find(toolbar);
    require(image && near(image->bounds().size.width, image->image()->size().width, 0.5), "It is squeezed");
    require(
        image->image()->size() == item->image()->size(), "A bar of its own leaves the symbol at its size"
    );

    const auto page = std::make_shared<ViewController>();
    page->setToolbarItems({item});
    const auto navigation = std::make_shared<NavigationController>();
    navigation->setViewControllers({page}, false);
    ComponentScene controlled({402, 874});
    controlled.window->setRootViewController(navigation);
    navigation->setToolbarHidden(false, false);
    controlled.advance();
    const auto larger = find(navigation->toolbar());
    require(
        larger && larger->image()->size().width > 1.2 * image->image()->size().width,
        "A controller's does not"
    );
}

void sitsAtTheBottomOfATablet() {
    ComponentScene scene({834, 1210});
    scene.becomePad();
    const auto navigation = std::make_shared<NavigationController>();
    const auto page = std::make_shared<ViewController>();
    page->setToolbarItems({box(40), BarButtonItem::flexibleSpace(), box(40)});
    navigation->setViewControllers({page}, false);
    navigation->setToolbarHidden(false, false);
    scene.window->setRootViewController(navigation);
    scene.advance();
    const auto &bar = navigation->toolbar();
    require(near(bar->center().y + bar->bounds().size.height / 2, 1190), "It is not above the edge");
    const auto items = bar->subviews();
    const auto left = [](const View &view) { return view.center().x - view.bounds().size.width / 2; };
    require(items.size() == 2 && near(items[0]->bounds().size.height, 44), "It is as high as a phone's");
    require(near(left(*items[0]), 10), "Its first item is not beside the edge");
    require(near(left(*items[1]) + items[1]->bounds().size.width, 824), "Nor its last one");
}
} // namespace

void lendsItsGlassToSegments() {
    ComponentScene f;
    const auto toolbar = std::make_shared<Toolbar>();
    f.root->view()->addSubview(toolbar);
    toolbar->setFrame({0, 100, 400, 48});
    const auto segments = std::make_shared<SegmentedControl>();
    segments->setSegments({{"Sea"}, {"Sky"}});
    segments->setSelectedSegmentIndex(1);
    const auto item = std::make_shared<BarButtonItem>();
    item->setCustomView(segments);
    const auto track = [&] { return segments->subviews().front()->backgroundColor(); };
    require(track() != Color::clear(), "On its own it has a track");
    toolbar->setItems({item});
    f.advance(0.1);
    require(track() == Color::clear(), "In a bar the glass is its track");
    require(segments->selectedSegmentIndex() == 1, "It keeps its selection");
    require(segments->bounds().size == segments->superview()->bounds().size, "It takes all of the glass");
}

int main() {
    try {
        lendsItsGlassToSegments();
        groupsItems();
        performsActions();
        opensMenus();
        closesMenusBeyondTheirCard();
        belongsToNavigation();
        keepsTheShapeOfASymbol();
        sitsAtTheBottomOfATablet();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
