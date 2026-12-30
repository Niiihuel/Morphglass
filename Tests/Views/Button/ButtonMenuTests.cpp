//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Glass/GlassGroupView/GlassGroupView.h"
#include "Source/Menus/ContextMenu/Internal/ContextMenuView.h"
#include "Tests/Support/ComponentScene.h"
#include "Tests/Support/ScrollInput.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include <cmath>
#include <string>
#include <vector>

namespace {
using namespace morphglass;
using namespace morphglass::testing;

// Places its only subview by its own margin.
struct Shelf final : View {
    double margin = 20;

    void layoutSubviews() override {
        const auto child = subviews().front();
        const auto size = child->bounds().size;
        child->setFrame({margin, 0, size.width, size.height});
    }
};

// A menu goes back into its button also when what was chosen moves the views the button is in, which
// happens only once these are laid out.
void followsItsButton() {
    ComponentScene f;
    const auto outer = std::make_shared<Shelf>();
    const auto inner = std::make_shared<Shelf>();
    const auto button = std::make_shared<Button>(ButtonType::System);
    auto configuration = ButtonConfiguration::glass();
    configuration.title = "Go";
    button->setConfiguration(configuration);
    outer->setFrame({0, 200, 400, 60});
    inner->setFrame({0, 0, 150, 60});
    button->setFrame({0, 0, 44, 44});
    inner->addSubview(button);
    outer->addSubview(inner);
    f.root->view()->addSubview(outer);
    const auto move = Action::create("Move", [&](Action &) {
        outer->margin = 200;
        inner->margin = 80;
        outer->setNeedsLayout();
        inner->setNeedsLayout();
    });
    button->setMenu(Menu::create({move, Action::create("Stay")}));
    button->setShowsMenuAsPrimaryAction(true);
    f.advance(0.1);
    f.tap(f.centerOf(button));
    f.advance(1);
    const auto menu =
        std::dynamic_pointer_cast<detail::contextMenu::ContextMenuView>(f.window->subviews().back());
    require(menu != nullptr, "The menu does not open");
    menu->selectElement(move);
    f.advance(0.4);
    require(near(f.centerOf(button).x, 302), "The button does not move");
    const auto &shapes = menu->morphGlassView()->shapes();
    require(!shapes.empty(), "The menu has no glass on its way");
    const auto rect = shapes.front().extent();
    require(near(rect.origin.x + rect.size.width / 2, 302, 30), "The menu goes where its button was");
}

// What changes a menu that is open, such as the song that plays, does not close the submenu one is in.
void keepsItsSubmenuOpen() {
    ComponentScene f;
    const auto button = std::make_shared<Button>(ButtonType::System);
    button->setTitle("More");
    button->setFrame({80, 120, 140, 44});
    f.root->view()->addSubview(button);
    const auto menuWith = [](const char *identifier, std::vector<std::shared_ptr<MenuElement>> lists) {
        const auto submenu = Menu::create("Add", nullptr, identifier, MenuOptions::None, std::move(lists));
        return Menu::create(
            {Menu::create({}, nullptr, {}, MenuOptions::DisplayInline, {submenu}), Action::create("Share")}
        );
    };
    button->setMenu(menuWith("add", {Action::create("Kitchen")}));
    button->setShowsMenuAsPrimaryAction(true);
    f.advance(0.1);
    f.tap(f.centerOf(button));
    f.advance(1);
    const auto menu =
        std::dynamic_pointer_cast<detail::contextMenu::ContextMenuView>(f.window->subviews().back());
    require(menu != nullptr, "The menu does not open");
    const auto submenu = [&] {
        return std::static_pointer_cast<Menu>(button->menu()->children().front())->children().front();
    };
    menu->selectElement(submenu());
    f.advance(1);
    require(menu->submenuDepth() == 1, "The submenu does not open");
    const double before = menu->currentListView()->bounds().size.height;
    button->setMenu(menuWith("add", {Action::create("Kitchen"), Action::create("Road Trip")}));
    f.advance(1);
    require(menu->submenuDepth() == 1, "The submenu closes with a new menu");
    require(menu->currentListView()->menu() == submenu(), "The submenu is still the one before");
    require(menu->currentListView()->bounds().size.height > before + 20, "It has no room for what is new");
    menu->selectElement(submenu());
    f.advance(1);
    require(menu->submenuDepth() == 0 && !menu->isDismissing(), "Its title does not lead back");
    menu->selectElement(submenu());
    f.advance(1);
    button->setMenu(Menu::create({Action::create("Share")}));
    f.advance(1);
    require(menu->submenuDepth() == 0, "A submenu that is gone stays");
}

// A submenu's title is as high as the row it comes from and goes back to, also when its heavier letters would
// need a line more.
void keepsTheHeightOfItsRow() {
    // From one line to three, by a narrow letter each time.
    std::string title = "Add to a list";
    for (int length = 0; length < 110; ++length) {
        title += length % 12 == 0 ? ' ' : 'i';
        ComponentScene f;
        auto traits = f.scene->traitCollection();
        traits.userInterfaceIdiom = UserInterfaceIdiom::Pad;
        f.scene->setTraitCollection(traits);
        const auto button = std::make_shared<Button>(ButtonType::System);
        button->setTitle("More");
        button->setFrame({80, 120, 140, 44});
        f.root->view()->addSubview(button);
        button->setMenu(
            Menu::create({Menu::create(title, {Action::create("Kitchen")}), Action::create("Share")})
        );
        const auto submenu = button->menu()->children().front();
        button->setShowsMenuAsPrimaryAction(true);
        f.advance(0.1);
        f.tap(f.centerOf(button));
        f.advance(1);
        const auto menu =
            std::dynamic_pointer_cast<detail::contextMenu::ContextMenuView>(f.window->subviews().back());
        require(menu != nullptr, "The menu does not open");
        const double row = menu->currentListView()->rectForElement(*submenu)->size.height;
        menu->selectElement(submenu);
        f.advance(1);
        require(menu->submenuDepth() == 1, "The submenu does not open");
        require(
            near(menu->currentListView()->rectForElement(*submenu)->size.height, row),
            "A submenu's title has another height than its row"
        );
    }
}

std::shared_ptr<detail::contextMenu::ListView> listIn(const std::shared_ptr<View> &view) {
    if (const auto list = std::dynamic_pointer_cast<detail::contextMenu::ListView>(view)) {
        return list;
    }
    for (const auto &child : view->subviews()) {
        if (const auto list = listIn(child)) {
            return list;
        }
    }
    return nullptr;
}

// A menu that opens upwards has its first elements at the bottom, next to where it comes from.
void ordersItsElements() {
    const auto group = Menu::create(
        {}, nullptr, {}, MenuOptions::DisplayInline, {Action::create("Second"), Action::create("Third")}
    );
    const auto opensDownwards = [&](double y, MenuElementOrder order, bool scrolls) {
        ComponentScene f({400, 800});
        const auto button = std::make_shared<Button>(ButtonType::System);
        button->setTitle("Menu");
        button->setFrame({120, y, 90, 36});
        button->setMenu(Menu::create("Title", {Action::create("First"), group}));
        button->setShowsMenuAsPrimaryAction(true);
        button->setPreferredMenuElementOrder(order);
        if (scrolls) {
            const auto scroll = std::make_shared<ScrollView>();
            scroll->setFrame({0, 0, 400, 800});
            scroll->addSubview(button);
            f.root->view()->addSubview(scroll);
        } else {
            f.root->view()->addSubview(button);
        }
        f.advance(0.1);
        f.tap(f.centerOf(button));
        f.advance(1);
        const auto list = listIn(f.window->subviews().back());
        require(list != nullptr, "The menu does not open");
        // The button shows a copy of its menu.
        const auto &shown = list->menu()->children();
        const auto &shownGroup = std::static_pointer_cast<Menu>(shown.back())->children();
        const auto top = [&](const std::shared_ptr<MenuElement> &element) {
            return list->rectForElement(*element).value().origin.y;
        };
        const double first = top(shown.front());
        const double second = top(shownGroup.front());
        const double third = top(shownGroup.back());
        const bool ordered = second < third;
        require(ordered == (first < second), "The groups and their elements differ in order");
        require(std::min(first, third) > 20, "The title is not at the top");
        return ordered;
    };
    require(opensDownwards(100, MenuElementOrder::Automatic, false), "A menu that hangs is reversed");
    require(!opensDownwards(700, MenuElementOrder::Automatic, false), "A menu that rises is not reversed");
    require(opensDownwards(700, MenuElementOrder::Fixed, false), "A fixed order is reversed");
    require(
        opensDownwards(700, MenuElementOrder::Automatic, true), "A menu within a scroll view is reversed"
    );
    require(!opensDownwards(700, MenuElementOrder::Priority, true), "Priority does not reverse the menu");
}

// The glass of a menu leaves nothing around a button that has none of its own.
void fadesAroundPlainButton() {
    ComponentScene f;
    const auto button = std::make_shared<Button>(ButtonType::System);
    button->setTitle("Plain");
    button->setFrame({120, 200, 90, 36});
    button->setMenu(Menu::create({Action::create("One"), Action::create("Two")}));
    button->setShowsMenuAsPrimaryAction(true);
    f.root->view()->addSubview(button);
    f.advance(0.1);
    f.tap(f.centerOf(button));
    f.advance(1);
    const auto menu =
        std::dynamic_pointer_cast<detail::contextMenu::ContextMenuView>(f.window->subviews().back());
    require(menu != nullptr, "The menu does not open");
    menu->dismiss(detail::contextMenu::DismissalReason::Cancel, true);
    require(near(menu->morphGlassView()->alpha(), 1), "The menu starts without its glass");
    for (int frame = 0; frame < 20; ++frame) {
        f.advance(1.0 / 60);
    }
    require(near(menu->morphGlassView()->alpha(), 0), "Glass stays around the button");
    for (int frame = 0; frame < 30; ++frame) {
        f.advance(1.0 / 60);
    }
    require(!menu->window(), "The menu stays after it is back");
}

// A button that shows its menu's choice has chevrons after it, measured on iOS 27.
void showsTheIndicatorOfAPopup() {
    ComponentScene f({402, 874});
    auto traits = f.scene->traitCollection();
    traits.displayScale = 3;
    f.scene->setTraitCollection(traits);
    const auto button = std::make_shared<Button>();
    f.root->view()->addSubview(button);
    ButtonConfiguration configuration;
    configuration.title = "Medium";
    button->setConfiguration(configuration);
    const double alone = button->sizeThatFits({}).width;
    std::vector<std::shared_ptr<MenuElement>> choices;
    for (const auto *title : {"Small", "Medium", "Large"}) {
        choices.push_back(Action::create(title, [](auto &&...) {}));
    }
    std::static_pointer_cast<Action>(choices[1])->setState(MenuElementState::On);
    button->setChangesSelectionAsPrimaryAction(true);
    require(near(button->sizeThatFits({}).width, alone), "One that toggles has none");
    button->setMenu(Menu::create("", choices));
    button->setShowsMenuAsPrimaryAction(true);
    const auto size = button->sizeThatFits({});
    require(near(size.width - alone, 16.333, 1), "It is as wide as Apple's with it");
    button->setFrame({16, 100, 200, size.height});
    f.advance();
    const auto indicator = [&] {
        const auto view = button->subviews().back();
        const auto start = view->convertPointToView({0, 0}, button)->x;
        return std::pair{start, start + view->bounds().size.width};
    };
    const auto title = [&] {
        const auto view = button->titleLabel();
        const auto start = view->convertPointToView({0, 0}, button)->x;
        return std::pair{start, start + view->bounds().size.width};
    };
    require(near(indicator().second, 200 - 12, 0.5), "It is at the end");
    require(
        near(title().first - 12, indicator().first - 4 - title().second, 1),
        "And the title in the middle of the rest"
    );
    button->setSemanticContentAttribute(SemanticContentAttribute::ForceRightToLeft);
    f.advance();
    require(near(indicator().first, 12, 0.5), "On the other side from right to left");
    configuration.indicator = ButtonConfiguration::Indicator::None;
    button->setConfiguration(configuration);
    require(near(button->sizeThatFits({}).width, alone), "It goes when it is not wanted");
}
} // namespace

// On the desktop the menu stays and keeps what is behind it still, as AppKit's; elsewhere it closes and the
// content scrolls.
void scrollingBehindIt(UserInterfaceIdiom idiom) {
    const bool mac = idiom == UserInterfaceIdiom::Mac;
    ComponentScene f;
    auto traits = f.scene->traitCollection();
    traits.userInterfaceIdiom = idiom;
    f.scene->setTraitCollection(traits);
    const auto scroll = std::make_shared<ScrollView>();
    scroll->setFrame({0, 0, 400, 600});
    scroll->setContentSize({400, 2000});
    const auto button = std::make_shared<Button>(ButtonType::System);
    button->setTitle("Menu");
    button->setFrame({20, 40, 100, 44});
    button->setMenu(Menu::create({Action::create("One"), Action::create("Two")}));
    button->setShowsMenuAsPrimaryAction(true);
    scroll->addSubview(button);
    int presses = 0;
    const auto behind = std::make_shared<Button>(ButtonType::System);
    behind->setTitle("Behind");
    behind->setFrame({200, 440, 100, 44});
    behind->setAction([&](auto) { ++presses; });
    scroll->addSubview(behind);
    f.root->view()->addSubview(scroll);
    f.advance(0.1);
    const auto isOpen = [&] {
        const auto views = f.window->subviews();
        return std::any_of(views.begin(), views.end(), [](const auto &view) {
            return std::dynamic_pointer_cast<detail::contextMenu::ContextMenuView>(view) != nullptr;
        });
    };
    const auto wheel = [&] {
        for (const auto phase :
             {InputPhase::Began, InputPhase::Changed, InputPhase::Changed, InputPhase::Ended}) {
            const double distance = phase == InputPhase::Ended ? 0 : -20;
            f.scene->dispatchScroll(trackpadScroll({300, 500}, {0, distance}, f.time, phase));
            f.advance(0.03);
        }
        f.advance(1);
    };
    f.tap(f.centerOf(button));
    f.advance(1);
    require(isOpen(), "The menu does not open");
    wheel();
    require(isOpen() == mac, mac ? "The wheel closes a desktop's menu" : "The menu stays over what scrolls");
    require((scroll->contentOffset().y > 0) == !mac, "What is behind the menu scrolls otherwise");
    if (mac) {
        f.tap(f.centerOf(behind));
        f.advance(1);
        require(!isOpen() && presses == 0, "A press outside only closes the menu");
    }
    wheel();
    require(scroll->contentOffset().y > 0, "The content does not scroll after the menu");
}

// A menu that does not fit scrolls. The Mac's goes by whole rows, takes all the height there is and has a
// chevron where there are more; the others are cut at the edge.
void longerThanTheWindow(UserInterfaceIdiom idiom) {
    const bool mac = idiom == UserInterfaceIdiom::Mac;
    ComponentScene f;
    auto traits = f.scene->traitCollection();
    traits.userInterfaceIdiom = idiom;
    f.scene->setTraitCollection(traits);
    std::vector<std::shared_ptr<MenuElement>> elements;
    // Its rows are lower.
    const int count = mac ? 60 : 40;
    for (int index = 1; index <= count; ++index) {
        elements.push_back(Action::create("Item " + std::to_string(index)));
    }
    const auto button = std::make_shared<Button>(ButtonType::System);
    button->setTitle("Menu");
    button->setFrame({20, 40, 100, 44});
    button->setMenu(Menu::create(elements));
    button->setShowsMenuAsPrimaryAction(true);
    f.root->view()->addSubview(button);
    f.advance(0.1);
    f.tap(f.centerOf(button));
    f.advance(1);
    const auto list = listIn(f.window->subviews().back());
    require(list && list->scrollsContent(), "A long menu does not scroll");
    const auto size = list->bounds().size;
    require(mac == (size.height > 520.5), "A long menu has another height");
    std::vector<std::shared_ptr<View>> chevrons;
    for (const auto &view : list->subviews()) {
        if (!std::dynamic_pointer_cast<ScrollView>(view)) {
            chevrons.push_back(view);
        }
    }
    const auto first = list->elements().front();
    const auto last = list->elements().back();
    const auto rowAt = [&](double y) { return list->elementAtPoint({size.width / 2, y}); };
    const auto wheel = [&](double distance) {
        const auto point = f.centerOf(list);
        for (const auto phase : {InputPhase::Began, InputPhase::Changed, InputPhase::Ended}) {
            const double step = phase == InputPhase::Ended ? 0 : distance / 2;
            f.scene->dispatchScroll(trackpadScroll(point, {0, step}, f.time, phase));
            f.advance(0.03);
        }
        f.advance(1);
    };
    if (!mac) {
        require(chevrons.empty() && rowAt(size.height - 2), "Only the Mac's menus have chevrons");
        wheel(-30);
        require(list->rectForElement(*first)->origin.y < 0, "It does not scroll by the point");
        return;
    }
    require(chevrons.size() == 1 && !rowAt(size.height - 12), "It does not tell that there is more below");
    require(rowAt(12) == first, "It does not begin with its first row");
    require(rowAt(size.height - 18) && !rowAt(size.height - 16), "Its height is not that of whole rows");
    const double height = list->rectForElement(*first)->size.height;
    const auto isWhole = [&] {
        // The rows lie where they did, one or some further.
        const double band = list->rectForElement(*rowAt(size.height / 2))->origin.y;
        for (const auto &element : list->elements()) {
            const auto rect = *list->rectForElement(*element);
            const double middle = rect.origin.y + height / 2;
            const bool shows = middle > 0 && middle < size.height && rowAt(middle) == element;
            if (shows && (rect.origin.y < -0.01 || rect.origin.y + height > size.height + 0.01)) {
                return false;
            }
        }
        return band > 0;
    };
    // Less than half a row moves nothing, and more goes on to the next.
    const double start = list->rectForElement(*first)->origin.y;
    wheel(-6);
    require(near(list->rectForElement(*first)->origin.y, start), "It stops between two rows");
    wheel(-2 * height);
    require(!rowAt(12) && isWhole(), "There is no place for what tells that there is more above");
    for (const auto &view : list->subviews()) {
        if (!std::dynamic_pointer_cast<ScrollView>(view) && view != chevrons.front()) {
            chevrons.push_back(view);
        }
    }
    require(
        chevrons.size() == 2 && !chevrons[0]->isHidden() && !chevrons[1]->isHidden(), "A chevron is missing"
    );
    // A pointer that waits over a chevron goes on, until the end.
    const auto origin = f.centerOf(list);
    const lightmorph::Point below{origin.x, origin.y + size.height / 2 - 12};
    const double before = list->rectForElement(*first)->origin.y;
    f.scene->dispatchHover({below, false, 0, f.time});
    f.advance(0.5);
    const double after = list->rectForElement(*first)->origin.y;
    require(after < before - 3 * height && isWhole(), "It does not go on under the pointer");
    f.scene->dispatchHover({origin, false, 0, f.time});
    f.advance(0.1);
    const double rests = list->rectForElement(*first)->origin.y;
    const auto highlighted = list->highlightedElement();
    require(highlighted == rowAt(size.height / 2), "The row under the pointer is not the one highlighted");
    f.advance(0.5);
    require(near(list->rectForElement(*first)->origin.y, rests), "It goes on without the pointer");
    wheel(3 * height);
    require(
        list->highlightedElement() != highlighted && list->highlightedElement() == rowAt(size.height / 2),
        "What comes under a pointer is not highlighted"
    );
    f.scene->dispatchHover({below, false, 0, f.time});
    f.advance(4);
    require(
        rowAt(size.height - 12) == last && chevrons[0]->isHidden() && !chevrons[1]->isHidden(),
        "It does not reach the end"
    );
    // The keys show whole rows too, and the pointer does not take the highlight back.
    for (int press = 0; press < 25; ++press) {
        f.key(Key::Up);
    }
    f.advance(0.2);
    const auto chosen = list->highlightedElement();
    require(chosen == list->elements()[count - 26], "The keys go elsewhere");
    const auto rect = *list->rectForElement(*chosen);
    require(
        rowAt(rect.origin.y + height / 2) == chosen && isWhole(), "The keys leave their row out of sight"
    );
}

// A Mac's menu is as wide as its longest title and as high as its rows of 24 points. The others have their
// own width whatever it says.
void takesTheMeasuresOfItsDevice() {
    const auto sizeOf = [](UserInterfaceIdiom idiom, const std::string &title) {
        ComponentScene f;
        auto traits = f.scene->traitCollection();
        traits.userInterfaceIdiom = idiom;
        f.scene->setTraitCollection(traits);
        const auto button = std::make_shared<Button>(ButtonType::System);
        button->setTitle("Menu");
        button->setFrame({20, 40, 100, 44});
        const auto last = Menu::create({}, nullptr, {}, MenuOptions::DisplayInline, {Action::create(title)});
        button->setMenu(Menu::create({Action::create("Cut"), Action::create("Copy"), last}));
        button->setShowsMenuAsPrimaryAction(true);
        f.root->view()->addSubview(button);
        f.advance(0.1);
        f.tap(f.centerOf(button));
        f.advance(1);
        return listIn(f.window->subviews().back())->bounds().size;
    };
    const std::string longer = "Remove from Control Center";
    const auto mac = sizeOf(UserInterfaceIdiom::Mac, longer);
    require(near(mac.height, 93), "The rows of a Mac's menu have another height");
    require(mac.width > 150 && mac.width < 230, "A Mac's menu does not fit its titles");
    require(sizeOf(UserInterfaceIdiom::Mac, "Paste").width < 90, "A Mac's menu of short titles is wide");
    require(sizeOf(UserInterfaceIdiom::Pad, longer).width == 236, "The width of a tablet's menu changes");
    Menu::tabletSizeOnComputers = true;
    require(
        sizeOf(UserInterfaceIdiom::Mac, longer).width == 236, "A computer's menu is not a tablet's when asked"
    );
    Menu::tabletSizeOnComputers = false;
}

// A Mac's rows have the phone's highlight, which is seen through and glides from one to the next.
void glidesOnTheDesktop() {
    ComponentScene f;
    auto traits = f.scene->traitCollection();
    traits.userInterfaceIdiom = UserInterfaceIdiom::Mac;
    f.scene->setTraitCollection(traits);
    const auto button = std::make_shared<Button>(ButtonType::System);
    button->setTitle("Menu");
    button->setFrame({20, 40, 100, 44});
    button->setMenu(Menu::create({Action::create("Cut"), Action::create("Copy"), Action::create("Paste")}));
    button->setShowsMenuAsPrimaryAction(true);
    f.root->view()->addSubview(button);
    f.advance(0.1);
    f.tap(f.centerOf(button));
    f.advance(1);
    const auto list = listIn(f.window->subviews().back());
    const auto elements = list->highlightableElements();
    list->setHighlightedElement(elements.front());
    f.advance(1);
    const std::function<std::shared_ptr<View>(const std::shared_ptr<View> &)> find =
        [&](const std::shared_ptr<View> &view) -> std::shared_ptr<View> {
        if (view->layer()->name() == "ContextMenuSelection") {
            return view;
        }
        for (const auto &child : view->subviews()) {
            if (const auto found = find(child)) {
                return found;
            }
        }
        return nullptr;
    };
    const auto highlight = find(list);
    require(highlight && near(highlight->alpha(), 1), "A row of a desktop's menu has no highlight");
    const auto top = [&] { return highlight->layer()->position().y; };
    const double from = top();
    list->setHighlightedElement(elements.back());
    f.advance(0.04);
    const double between = top();
    f.advance(1);
    require(from < between && between < top(), "The highlight of a desktop's menu jumps to its row");
}

int main() {
    takesTheMeasuresOfItsDevice();
    glidesOnTheDesktop();
    for (const auto idiom : {UserInterfaceIdiom::Phone, UserInterfaceIdiom::Pad, UserInterfaceIdiom::Mac}) {
        longerThanTheWindow(idiom);
    }
    fadesAroundPlainButton();
    followsItsButton();
    keepsItsSubmenuOpen();
    keepsTheHeightOfItsRow();
    showsTheIndicatorOfAPopup();
    ordersItsElements();
    for (const auto idiom : {UserInterfaceIdiom::Phone, UserInterfaceIdiom::Pad, UserInterfaceIdiom::Mac}) {
        scrollingBehindIt(idiom);
    }
    ComponentScene f;
    auto button = std::make_shared<Button>(ButtonType::System);
    button->setTitle("Sort");
    button->setFrame({80, 120, 140, 44});
    int taps = 0;
    int actions = 0;
    button->setAction([&](auto) { ++taps; });
    const auto choose = [&](Action &action) {
        require(action.sender() == button, "The button is the menu sender");
        ++actions;
    };
    const auto options = Menu::create({Action::create("Name", choose), Action::create("Size", choose)});
    button->setMenu(options);
    button->setShowsMenuAsPrimaryAction(true);
    button->setChangesSelectionAsPrimaryAction(true);
    f.root->view()->addSubview(button);
    f.advance();
    require(
        button->currentTitle() == "Name" && options->selectedElements().empty(),
        "A pop-up selects the first action in its own copy"
    );
    const auto point = f.centerOf(button);
    f.tap(point);
    f.advance(0.7);
    require(
        taps == 0 && !button->isSelected() && f.window->firstResponder(), "The primary action opens a menu"
    );
    f.key(Key::Down);
    f.key(Key::Down);
    f.key(Key::Return);
    f.advance(0.8);
    require(actions == 1 && taps == 0, "Menu selection delivers exactly one action");
    require(
        button->currentTitle() == "Size" && button->menu()->selectedElements().size() == 1,
        "A pop-up tracks its selected leaf"
    );
    button->setChangesSelectionAsPrimaryAction(false);
    require(button->currentTitle() == "Sort", "A pull-down retains the button title");
    f.tap(point);
    f.advance(0.6);
    button->setMenu(Menu::create({Action::create("New", choose)}));
    f.key(Key::Down);
    f.key(Key::Return);
    f.advance(0.8);
    require(
        actions == 2 && taps == 0 && button->currentTitle() == "Sort", "The visible menu updates in place"
    );
    button->setShowsMenuAsPrimaryAction(false);
    f.tap(point);
    require(taps == 1, "A secondary menu leaves a short tap alone");
    f.send(PointerPhase::Began, point);
    f.advance(0.8);
    f.send(PointerPhase::Ended, point);
    f.advance(0.3);
    require(taps == 1 && f.key(Key::Escape), "A long press presents the secondary menu without a tap");
    f.advance(0.7);
    button->setEnabled(false);
    require(!button->showMenu(), "A disabled button cannot present a menu");
    button->setEnabled(true);
    button->setMenu(nullptr);
    button->setChangesSelectionAsPrimaryAction(true);
    f.tap(point);
    require(taps == 2 && button->isSelected(), "Removing the menu restores toggle behavior");

    // A glass style keeps the button's behavior and its content, and gives both back when it leaves.
    auto glass = std::make_shared<Button>(ButtonType::System);
    auto configuration = ButtonConfiguration::glass(ButtonConfiguration::Style::ProminentGlass);
    configuration.title = "Go";
    glass->setConfiguration(configuration);
    glass->setFrame({80, 240, 140, 44});
    int presses = 0;
    glass->setAction([&](auto) { ++presses; });
    f.root->view()->addSubview(glass);
    f.advance(0.1);
    require(glass->layer()->cornerRadius() == 22, "A capsule rounds the button to half its height");
    require(glass->titleLabel()->superview() != glass, "The content lies on the glass");
    f.tap(f.centerOf(glass));
    f.advance(0.6);
    require(presses == 1, "A glass button takes its touch");
    glass->setMenu(Menu::create({Action::create("One"), Action::create("Two")}));
    glass->setShowsMenuAsPrimaryAction(true);
    f.tap(f.centerOf(glass));
    f.advance(0.8);
    require(f.key(Key::Escape), "A glass button opens its menu");
    f.advance(0.8);
    configuration.style = ButtonConfiguration::Style::Filled;
    glass->setConfiguration(configuration);
    f.advance(0.3);
    require(
        glass->titleLabel()->superview() == glass && glass->layer()->cornerRadius() == 0,
        "Another style takes the content off the glass"
    );
}
