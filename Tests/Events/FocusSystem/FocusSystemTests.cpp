//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Scene/ShapeLayer.h"
#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include "Morphglass/Controllers/AlertController/AlertController.h"
#include "Morphglass/Controllers/SearchController/SearchController.h"
#include "Morphglass/Controllers/SplitViewController/SplitViewController.h"
#include "Morphglass/Controllers/TabBarController/TabBarController.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Views/BarButtonItem/BarButtonItem.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/CollectionView/CollectionView.h"
#include "Morphglass/Views/CollectionViewCompositionalLayout/CollectionViewCompositionalLayout.h"
#include "Morphglass/Views/Form/Form.h"
#include "Morphglass/Views/LabeledContent/LabeledContent.h"
#include "Morphglass/Views/NavigationItem/NavigationItem.h"
#include "Morphglass/Views/SearchBar/SearchBar.h"
#include "Morphglass/Views/SegmentedControl/SegmentedControl.h"
#include "Morphglass/Views/Slider/Slider.h"
#include "Morphglass/Views/Stepper/Stepper.h"
#include "Morphglass/Views/Switch/Switch.h"
#include "Morphglass/Views/TableView/TableView.h"
#include "Morphglass/Views/StackView/StackView.h"
#include "Morphglass/Views/TextField/TextField.h"
#include "Morphglass/Views/TextView/TextView.h"
#include <cmath>
#include <iostream>

namespace {
using namespace morphglass;
using namespace morphglass::testing;

struct Form : ComponentScene {
    std::shared_ptr<Button> second = std::make_shared<Button>(ButtonType::System);
    std::shared_ptr<Button> first = std::make_shared<Button>(ButtonType::System);
    std::shared_ptr<TextField> field = std::make_shared<TextField>();
    std::shared_ptr<Switch> toggle = std::make_shared<Switch>();

    // Two buttons in a row, added from the last to the first, a field, and a switch.
    Form() {
        const auto place = [this](const std::shared_ptr<View> &view, lightmorph::Rect frame) {
            root->view()->addSubview(view);
            view->setFrame(frame);
        };
        place(toggle, {20, 200, 63, 28});
        place(second, {200, 40, 100, 40});
        place(first, {20, 44, 100, 40});
        place(field, {20, 120, 200, 34});
        advance(0.1);
    }

    std::shared_ptr<View> focused() {
        return window->focusSystem().focusedView();
    }
};

void tabbing() {
    Form form;
    int presses = 0;
    form.first->setAction([&](const auto &) { ++presses; });
    require(!form.key(Key::Space) && presses == 0, "A key acts on a control without focus");
    require(
        form.key(Key::Tab) && form.focused() == form.first, "Tab does not begin at the top and leading edge"
    );
    form.key(Key::Space);
    form.key(Key::Return);
    require(presses == 2, "Space and Return do not press the button");
    form.key(Key::Tab);
    require(form.focused() == form.second, "Tab does not go along the row");
    form.key(Key::Tab);
    require(form.focused() == form.field && form.field->isFirstResponder(), "Tab does not edit the field");
    form.key(Key::Tab);
    require(form.focused() == form.toggle && !form.field->isFirstResponder(), "Tab does not leave the field");
    int changes = 0;
    form.toggle->addAction([&](const auto &) { ++changes; }, ControlEvent::ValueChanged);
    form.key(Key::Space);
    require(form.toggle->isOn() && changes == 1, "Space does not turn on the switch");
    form.key(Key::Tab);
    require(form.focused() == form.first, "Tab does not go around");
    form.key(Key::Tab, Shift);
    require(form.focused() == form.toggle, "Shift and Tab do not go back");
    form.toggle->setEnabled(false);
    require(!form.focused(), "A disabled control keeps the focus");
    form.toggle->setEnabled(true);

    form.window->focusSystem().focus(form.first);
    form.key(Key::Right);
    require(form.focused() == form.second, "The arrow does not go to the side");
    form.key(Key::Down);
    require(form.focused() == form.field, "The arrow does not go down");
    form.window->focusSystem().focus(form.first);
    form.tap({300, 600});
    require(!form.focused(), "A tap leaves the ring");
    form.key(Key::Tab);
    require(form.focused() == form.second, "Tab does not go on from where it was");
}

void goingFromTheBarToThePage() {
    ComponentScene scene;
    const auto page = std::make_shared<ViewController>();
    const auto button = std::make_shared<Button>(ButtonType::System);
    page->view()->addSubview(button);
    button->setFrame({20, 100, 100, 40});
    int presses = 0;
    page->navigationItem()->setRightBarButtonItem(std::make_shared<BarButtonItem>("Edit", [&] {
        ++presses;
    }));
    const auto navigation = std::make_shared<NavigationController>();
    navigation->pushViewController(page, false);
    scene.window->setRootViewController(navigation);
    scene.advance(0.5);
    scene.key(Key::Tab);
    scene.key(Key::Space);
    require(presses == 1, "Tab does not begin at the bar");
    scene.key(Key::Tab);
    require(scene.window->focusSystem().focusedView() == button, "Tab does not go from the bar to the page");
}

void changingValues() {
    ComponentScene scene;
    const auto slider = std::make_shared<Slider>();
    slider->setValue(0.5f);
    const auto stepper = std::make_shared<Stepper>();
    const auto segments = std::make_shared<SegmentedControl>();
    segments->setSegments({{.title = "A"}, {.title = "B"}, {.title = "C"}});
    segments->setSelectedSegmentIndex(0);
    segments->setSegmentEnabled(false, 1);
    double y = 20;
    int changes = 0;
    for (const auto &control : std::vector<std::shared_ptr<Control>>{slider, stepper, segments}) {
        scene.root->view()->addSubview(control);
        control->setFrame({20, y, 200, 34});
        control->addAction([&](const auto &) { ++changes; }, ControlEvent::ValueChanged);
        y += 60;
    }
    scene.advance(0.1);
    scene.key(Key::Tab);
    scene.key(Key::Right);
    require(near(slider->value(), 0.55, 0.001) && changes == 1, "The arrow does not move the slider");
    scene.key(Key::Tab);
    scene.key(Key::Up);
    scene.key(Key::Left);
    scene.key(Key::Left);
    require(stepper->value() == 0 && changes == 3, "The arrows do not step");
    scene.key(Key::Tab);
    scene.key(Key::Right);
    require(
        segments->selectedSegmentIndex() == 2 && changes == 4, "The arrow does not skip a disabled segment"
    );
}

class Rows final : public TableViewDataSource, public TableViewDelegate {
    public:
    std::vector<size_t> selected;

    size_t numberOfRowsInSection(TableView &, size_t) override {
        return 100;
    }

    std::shared_ptr<TableViewCell>
    cellForRowAtIndexPath(TableView &table, const IndexPath &indexPath) override {
        return table.dequeueReusableCell("row", indexPath);
    }

    bool shouldHighlightRowAtIndexPath(TableView &, const IndexPath &indexPath) override {
        return indexPath.item != 2;
    }

    void didSelectRowAtIndexPath(TableView &, const IndexPath &indexPath) override {
        selected.push_back(indexPath.item);
    }
};

// The frame of the ring in the window, without the half of its line that is outside.
std::optional<lightmorph::Rect>
ringIn(const std::shared_ptr<lightmorph::Layer> &layer, lightmorph::Point origin = {0, 0}) {
    const auto bounds = layer->bounds();
    const auto position = layer->position();
    const lightmorph::Point corner{
        origin.x + position.x - bounds.size.width / 2 - bounds.origin.x,
        origin.y + position.y - bounds.size.height / 2 - bounds.origin.y
    };
    const auto shape = std::dynamic_pointer_cast<lightmorph::ShapeLayer>(layer);
    if (shape && shape->stroke() && shape->stroke()->width == 4) {
        return lightmorph::Rect{corner.x + 2, corner.y + 2, bounds.size.width - 4, bounds.size.height - 4};
    }
    for (const auto &child : layer->sublayers()) {
        if (const auto ring = ringIn(child, corner)) {
            return ring;
        }
    }
    return std::nullopt;
}

void followingWhatTheArrowsMove() {
    Form form;
    auto traits = form.scene->traitCollection();
    traits.userInterfaceIdiom = UserInterfaceIdiom::Mac;
    form.scene->setTraitCollection(traits);
    form.advance(0.1);
    const auto near = [](lightmorph::Rect a, lightmorph::Rect b) {
        return testing::near(a.origin.x, b.origin.x) && testing::near(a.origin.y, b.origin.y) &&
               testing::near(a.size.width, b.size.width) && testing::near(a.size.height, b.size.height);
    };
    form.window->focusSystem().focus(form.first);
    form.advance(0.3);
    require(near(ringIn(form.window->layer()).value(), {19, 43, 102, 42}), "It is around a button");
    form.field->setBorderStyle(TextFieldBorderStyle::Line);
    form.window->focusSystem().focus(form.field);
    form.advance(0.3);
    require(near(ringIn(form.window->layer()).value(), {20, 120, 200, 34}), "And over the edge of a field");
    const auto control = std::make_shared<SegmentedControl>();
    control->setSegments({{"One"}, {"Two"}});
    control->setSelectedSegmentIndex(0);
    form.root->view()->addSubview(control);
    control->setFrame({20, 300, 200, 32});
    form.advance(0.1);
    form.window->focusSystem().focus(control);
    form.advance(0.3);
    const auto first = ringIn(form.window->layer()).value();
    require(first.origin.x < 25 && first.size.width < 104, "Only the chosen segment has it");
    form.key(Key::Right);
    form.advance(1);
    require(
        near(
            ringIn(form.window->layer()).value(),
            {first.origin.x + 100, first.origin.y, first.size.width, first.size.height}
        ),
        "And it goes with it"
    );
}

void goingThroughRows() {
    ComponentScene scene;
    const auto rows = std::make_shared<Rows>();
    const auto table = std::make_shared<TableView>();
    table->registerCell("row", [] { return std::make_shared<TableViewCell>(); });
    table->setRowHeight(44);
    table->setDataSource(rows);
    table->setDelegate(rows);
    scene.root->view()->addSubview(table);
    table->setFrame({0, 0, 400, 400});
    const auto button = std::make_shared<Button>(ButtonType::System);
    scene.root->view()->addSubview(button);
    button->setFrame({20, 500, 100, 40});
    scene.advance(0.1);
    auto &focus = scene.window->focusSystem();
    const auto row = [&]() -> std::optional<size_t> {
        const auto cell = std::dynamic_pointer_cast<TableViewCell>(focus.focusedView());
        const auto indexPath = cell ? table->indexPathForCell(cell) : std::nullopt;
        return indexPath ? std::optional(indexPath->item) : std::nullopt;
    };
    scene.key(Key::Tab);
    require(row() == 0, "Tab does not go to the first row");
    scene.key(Key::Down);
    scene.key(Key::Down);
    require(row() == 3, "The arrow stops at a row that cannot be selected");
    scene.key(Key::Return);
    require(rows->selected == std::vector<size_t>{3}, "Return does not select the row");
    for (int index = 0; index < 30; ++index) {
        scene.key(Key::Down);
    }
    require(row() == 33 && table->contentOffset().y > 1000, "The arrows do not scroll");
    scene.key(Key::Tab);
    require(focus.focusedView() == button, "Tab does not leave the list");
    scene.key(Key::Tab, Shift);
    require(row() == 33, "The list forgot its row");
    table->setContentOffset({0, 0});
    scene.advance(0.1);
    require(!row(), "A row out of the list keeps the focus");
}

void openingAMenu() {
    Form form;
    int chosen = 0;
    form.first->setMenu(
        Menu::create({morphglass::Action::create("One", [&](morphglass::Action &) { ++chosen; })})
    );
    form.first->setShowsMenuAsPrimaryAction(true);
    form.key(Key::Tab);
    form.key(Key::Space);
    form.advance(1);
    form.key(Key::Down);
    form.key(Key::Return);
    form.advance(1);
    require(chosen == 1, "The keyboard does not choose from the menu");
    require(form.focused() == form.first, "The focus did not stay at the button");
}

struct Television : ComponentScene {
    Television() : ComponentScene({1920, 1080}) {
        auto traits = scene->traitCollection();
        traits.userInterfaceIdiom = UserInterfaceIdiom::TV;
        traits.horizontalSizeClass = UserInterfaceSizeClass::Regular;
        traits.displayScale = 1;
        scene->setTraitCollection(traits);
        scene->setSafeAreaInsets({60, 80, 60, 80});
        advance();
    }

    std::shared_ptr<View> focused() {
        return window->focusSystem().focusedView();
    }

    // The middle button of the remote.
    bool select(bool pressed) {
        const bool handled = scene->dispatchKey({.key = Key::Return, .pressed = pressed});
        advance();
        return handled;
    }
};

struct ButtonsPage : ViewController {
    std::vector<std::shared_ptr<Button>> buttons;
    std::shared_ptr<View> preferred;

    // Two rows of three.
    ButtonsPage() {
        for (int index = 0; index < 6; ++index) {
            const auto button = std::make_shared<Button>(ButtonType::System);
            button->setTitle("Button");
            button->setFrame({200.0 + index % 3 * 300, 400.0 + index / 3 * 150, 240, 66});
            buttons.push_back(button);
        }
    }

    void viewDidLoad() override {
        for (const auto &button : buttons) {
            view()->addSubview(button);
        }
    }

    std::shared_ptr<View> preferredFocusedView() override {
        return preferred;
    }
};

void alwaysHoldingTheFocus() {
    Television tv;
    const auto page = std::make_shared<ButtonsPage>();
    tv.window->setRootViewController(page);
    tv.advance();
    require(tv.focused() == page->buttons[0], "Nothing has the focus to begin with");
    tv.tap({1500, 900});
    require(tv.focused() == page->buttons[0], "A touch takes the focus away");
    require(tv.key(Key::Right) && tv.focused() == page->buttons[1], "It does not go to the right");
    require(tv.key(Key::Down) && tv.focused() == page->buttons[4], "It does not go down");
    require(!tv.key(Key::Down) && tv.focused() == page->buttons[4], "It goes where there is nothing");
    page->buttons[4]->setHidden(true);
    tv.advance();
    require(
        tv.focused() == page->buttons[1] || tv.focused() == page->buttons[3] ||
            tv.focused() == page->buttons[5],
        "It does not go to what is closest once its view is gone"
    );
}

void pressingWithTheRemote() {
    Television tv;
    const auto page = std::make_shared<ButtonsPage>();
    tv.window->setRootViewController(page);
    tv.advance();
    const auto button = page->buttons[0];
    int presses = 0;
    button->setAction([&](const auto &) { ++presses; });
    tv.select(true);
    require(button->isHighlighted() && presses == 0, "The button is not down while the remote's is");
    tv.scene->dispatchKey({.key = Key::Return, .repeats = true});
    tv.select(false);
    tv.advance(0.2);
    require(!button->isHighlighted() && presses == 1, "The remote does not press the button once");
    tv.select(true);
    tv.key(Key::Right);
    tv.select(false);
    tv.advance(0.2);
    require(presses == 1 && !button->isHighlighted(), "Going away does not cancel the press");
}

void leavingARowOfChoices() {
    Television tv;
    const auto segments = std::make_shared<SegmentedControl>();
    segments->setSegments({{.title = "One"}, {.title = "Two"}});
    segments->setSelectedSegmentIndex(0);
    segments->setFrame({200, 400, 400, 66});
    const auto slider = std::make_shared<Slider>();
    slider->setFrame({200, 600, 400, 60});
    const auto button = std::make_shared<Button>(ButtonType::System);
    button->setTitle("Button");
    button->setFrame({800, 400, 240, 66});
    for (const auto &view : std::vector<std::shared_ptr<View>>{segments, slider, button}) {
        tv.window->addSubview(view);
    }
    tv.advance();
    require(tv.focused() == segments, "The first control had to have the focus");
    tv.key(Key::Right);
    require(segments->selectedSegmentIndex() == 1u, "The arrow did not choose the next segment");
    require(tv.focused() == segments, "The focus left while there were segments to choose");
    tv.key(Key::Right);
    require(tv.focused() == button, "The focus stayed in the segments after the last one");
    tv.key(Key::Left);
    tv.key(Key::Down);
    const float value = slider->value();
    require(tv.focused() == slider, "The arrow did not go down to the slider");
    tv.key(Key::Up);
    require(tv.focused() == segments && slider->value() == value, "The slider took the arrow that leaves it");
}

void comingCloserWithTheFocus() {
    Television tv;
    const auto first = std::make_shared<Button>();
    ButtonConfiguration filled;
    filled.style = ButtonConfiguration::Style::Filled;
    filled.title = "First";
    first->setConfiguration(filled);
    const auto second = std::make_shared<Button>();
    second->setConfiguration(filled);
    auto traits = tv.scene->traitCollection();
    traits.userInterfaceStyle = UserInterfaceStyle::Dark;
    tv.scene->setTraitCollection(traits);
    for (const auto &button : {first, second}) {
        tv.window->addSubview(button);
        const auto size = button->sizeThatFits({0, 0});
        require(std::abs(size.height - 59) <= 2, "A button of a television had to be 59 points high");
        button->setFrame({button == first ? 200.0 : 600.0, 400, 200, 59});
    }
    tv.advance();
    tv.advance(0.2);
    const auto scale = [](const Button &button) { return button.outermostLayer()->transform().m11; };
    const auto style = [](const Button &button) { return button.traitCollection().userInterfaceStyle; };
    require(tv.focused() == first, "The first button had to have the focus");
    require(std::abs(scale(*first) - 208.0 / 200) < 1e-6, "The focused button did not come closer");
    require(first->frame() == lightmorph::Rect{200, 400, 200, 59}, "The focus changed the button's frame");
    require(style(*first) == UserInterfaceStyle::Light, "The content over the plate was still white");
    require(style(*second) == UserInterfaceStyle::Dark, "The focus reached the other button");

    tv.scene->dispatchKey({.key = Key::Return});
    tv.advance(0.2);
    require(std::abs(scale(*first) - 202.0 / 200) < 1e-6, "The pressed button did not go back");
    tv.scene->dispatchKey({.key = Key::Return, .pressed = false});
    tv.advance(0.2);
    require(std::abs(scale(*first) - 208.0 / 200) < 1e-6, "The button stayed pressed");

    tv.key(Key::Right);
    require(style(*first) == UserInterfaceStyle::Dark, "The button without the focus kept its appearance");
    tv.advance(0.6);
    require(tv.focused() == second && scale(*first) == 1, "The button that lost the focus stayed closer");
    require(first->interactions().empty(), "The focus left something in the button");
    require(first->allSubviews().size() == first->subviews().size(), "The plate stayed in the button");
}

void stayingInTheColumn() {
    Television tv;
    const auto split = std::make_shared<SplitViewController>();
    const auto left = std::make_shared<ButtonsPage>();
    const auto right = std::make_shared<ButtonsPage>();
    split->setViewController(left, SplitViewController::Column::Primary);
    split->setViewController(right, SplitViewController::Column::Secondary);
    tv.window->setRootViewController(split);
    tv.advance(0.5);
    tv.window->focusSystem().focus(right->buttons.back());
    tv.key(Key::Down);
    require(tv.focused() == right->buttons.back(), "Down went to the other column");
}

void choosingTabs() {
    Television tv;
    const auto first = std::make_shared<ButtonsPage>();
    const auto second = std::make_shared<ButtonsPage>();
    const auto tabs = std::make_shared<TabBarController>();
    tabs->setTabs(
        {std::make_shared<Tab>("One", nullptr, "one", [first](Tab &) { return first; }),
         std::make_shared<Tab>("Two", nullptr, "two", [second](Tab &) { return second; })}
    );
    tv.window->setRootViewController(tabs);
    tv.advance(0.5);
    const auto bar = tabs->tabBar();
    const double top = tabs->view()->safeAreaInsets().top;
    require(bar->bounds().size.height == 68, "The bar of a television is not 68 points high");
    require(bar->frame().origin.y == top - 14, "The bar of a television is not at the top");
    tv.window->focusSystem().focus(bar);
    tv.key(Key::Right);
    tv.advance(1);
    require(tabs->selectedTab()->identifier() == "two", "The tabs are not chosen as the focus moves");
    tv.key(Key::Right);
    require(
        tabs->selectedTab()->identifier() == "two" && tv.focused() == bar,
        "The last tab does not keep the focus"
    );
}

void bringingTheTabsBack() {
    Television tv;
    const auto scrolling = [] {
        const auto page = std::make_shared<ViewController>();
        const auto scroll = std::make_shared<ScrollView>();
        scroll->setContentSize({1920, 4000});
        page->setView(scroll);
        return page;
    };
    const auto first = scrolling();
    const auto second = scrolling();
    const auto navigation = std::make_shared<NavigationController>();
    navigation->setViewControllers({first});
    const auto tabs = std::make_shared<TabBarController>();
    tabs->setTabs(
        {std::make_shared<Tab>("One", nullptr, "one", [navigation](Tab &) { return navigation; }),
         std::make_shared<Tab>("Two", nullptr, "two", [](Tab &) { return std::make_shared<ButtonsPage>(); })}
    );
    tv.window->setRootViewController(tabs);
    tv.advance(0.5);
    const auto bar = tabs->tabBar();
    const double shown = bar->frame().origin.y;
    std::static_pointer_cast<ScrollView>(first->view())->setContentOffset({0, 900}, false);
    tv.advance(0.5);
    require(bar->frame().origin.y < -60, "The tabs do not leave with the page");
    navigation->pushViewController(second, true);
    tv.advance(1.5);
    require(bar->frame().origin.y == shown, "The tabs stay away on a page that has not scrolled");
    navigation->popViewController(true);
    tv.advance(1.5);
    require(bar->frame().origin.y < -60, "The tabs are over a page that comes back scrolled");

    tabs->setBottomAccessory(std::make_shared<TabAccessory>(std::make_shared<View>()));
    tv.advance(1);
    require(
        tabs->bottomAccessory()->contentView()->bounds().size.height == 68,
        "The accessory of the tabs has a phone's height on a television"
    );
}

// A page keeps one that nobody sees nor reaches, such as a player that opens later.
void ignoringAPageThatIsAway() {
    Television tv;
    const auto page = std::make_shared<ButtonsPage>();
    tv.window->setRootViewController(page);
    const auto away = std::make_shared<ViewController>();
    page->addChild(away);
    away->view()->setAlpha(0);
    away->view()->setUserInteractionEnabled(false);
    page->view()->addSubview(away->view());
    away->didMoveToParent(page);
    tv.advance(0.5);
    require(
        tv.focused() && tv.focused()->isDescendantOfView(page->view()),
        "A page that is away leaves the television without a focus"
    );
}

void choosingInAnAlert() {
    Television tv;
    const auto page = std::make_shared<ButtonsPage>();
    tv.window->setRootViewController(page);
    tv.advance(0.5);
    int removed = 0;
    int kept = 0;
    const auto alert = AlertController::create("Remove it?", "", AlertController::Style::Alert);
    alert->addAction(AlertAction::create("Remove", AlertAction::Style::Destructive, [&](auto &) {
        ++removed;
    }));
    alert->addAction(AlertAction::create("Keep", AlertAction::Style::Cancel, [&](auto &) { ++kept; }));
    page->present(alert, true);
    tv.advance(1);
    require(alert->view()->bounds().size.width == 586, "Two actions of a television are not in a row");
    const auto focused = tv.focused();
    require(focused && focused->isDescendantOfView(alert->view()), "An alert does not get the focus");
    require(focused == alert->preferredFocusedView(), "An alert begins with what destroys");
    tv.key(Key::Return);
    tv.advance(1);
    require(kept == 1 && removed == 0, "The remote does not choose an action");
    require(!page->presentedViewController(), "An alert stays after its action");
}

void choosingInAMenu() {
    Television tv;
    const auto page = std::make_shared<ButtonsPage>();
    tv.window->setRootViewController(page);
    tv.advance(0.5);
    std::string chosen;
    const auto choose = [&](Action &action) { chosen = action.title(); };
    const auto more = Menu::create("More", {Action::create("Rename", choose), Action::create("Delete")});
    const auto &button = page->buttons[0];
    button->setMenu(Menu::create({Action::create("Play"), Action::create("Share", choose), more}));
    button->setShowsMenuAsPrimaryAction(true);
    tv.window->focusSystem().focus(button);
    tv.key(Key::Return);
    tv.advance(1);
    require(button->isMenuPresented() && !button->isHidden(), "The remote does not open a menu");
    tv.key(Key::Down);
    tv.key(Key::Return);
    tv.advance(1);
    require(chosen == "Share" && !button->isMenuPresented(), "A menu does not begin with its first element");
    require(tv.focused() == button, "What opened a menu loses the focus");
    // Into the submenu, back out of it, and in again.
    tv.key(Key::Return);
    tv.advance(1);
    tv.key(Key::Down);
    tv.key(Key::Down);
    tv.key(Key::Return);
    tv.advance(1);
    tv.key(Key::Escape);
    tv.advance(1);
    require(button->isMenuPresented(), "Going back from a submenu closes the menu");
    tv.key(Key::Return);
    tv.advance(1);
    tv.key(Key::Return);
    tv.advance(1);
    require(chosen == "Rename", "A submenu does not begin with its first element");
}

void turningOnARow() {
    Television tv;
    bool on = false;
    const auto page = std::make_shared<ViewController>();
    const auto form = morphglass::Form::create(
        {{"Profile",
          {FormRow::toggle("Public", false, [&](bool value) { on = value; }),
           FormRow::toggle("Private", false, nullptr)}}}
    );
    page->setView(form);
    tv.window->setRootViewController(page);
    tv.advance(0.5);
    const auto toggle = std::dynamic_pointer_cast<Switch>(tv.focused());
    require(toggle != nullptr, "A row with a switch does not get the focus");
    const auto effect = toggle->focusEffect();
    require(
        effect && effect->part && effect->part != toggle && effect->rect.size.width > 1000,
        "The focus of a switch is not that of its row"
    );
    tv.key(Key::Return);
    tv.advance(0.5);
    require(on && toggle->isOn(), "The remote does not turn on the switch of a row");
    tv.key(Key::Down);
    require(tv.focused() != toggle, "The focus does not go to the next row");
}

void choosingInsideOfARow() {
    Television tv;
    const auto page = std::make_shared<ViewController>();
    const auto both = StackView::create({std::make_shared<Switch>(), std::make_shared<Switch>()});
    page->setView(morphglass::Form::create({{"Two", {FormRow::content(both)}}}));
    tv.window->setRootViewController(page);
    tv.advance(0.5);
    const auto toggle = std::dynamic_pointer_cast<Switch>(tv.focused());
    require(toggle != nullptr, "A row with two switches does not get the focus");
    const auto effect = toggle->focusEffect();
    require(
        effect && (!effect->part || effect->part == toggle),
        "A row shows the focus of one of its controls as its own"
    );
}

void readingFromTheSofa() {
    Television tv;
    const auto page = std::make_shared<ViewController>();
    const auto label = std::make_shared<Label>();
    label->setFont(Font::preferredFont(FontTextStyle::Body));
    tv.window->setRootViewController(page);
    page->view()->addSubview(label);
    tv.advance();
    require(label->font().pointSize() == 29, "A label keeps a phone's size on a television");
    TraitCollection light;
    light.userInterfaceStyle = UserInterfaceStyle::Light;
    light.userInterfaceIdiom = UserInterfaceIdiom::TV;
    require(
        Color::systemGroupedBackground().resolvedColor(light) ==
            Color::systemBackground().resolvedColor(light),
        "A television has a grouped background"
    );
}

void leavingAText() {
    Television tv;
    const auto page = std::make_shared<ViewController>();
    const auto above = std::make_shared<Button>();
    const auto below = std::make_shared<Button>();
    above->setFrame({200, 100, 400, 66});
    below->setFrame({200, 700, 400, 66});
    tv.window->setRootViewController(page);
    page->view()->addSubview(above);
    page->view()->addSubview(below);
    const auto field = std::make_shared<TextField>();
    const auto text = std::make_shared<TextView>();
    text->setText("One\nTwo");
    // The shapes of a phone inside of a television do not change who moves the focus.
    TraitCollection phone;
    phone.userInterfaceIdiom = UserInterfaceIdiom::Phone;
    for (const bool asPhone : {false, true}) {
        for (const std::shared_ptr<View> &view :
             {std::shared_ptr<View>(field), std::shared_ptr<View>(text)}) {
            view->setTraitOverrides(asPhone ? phone : TraitCollection());
            view->setFrame({200, 300, 400, 200});
            page->view()->addSubview(view);
            for (const bool writes : {false, true}) {
                tv.advance(0.5);
                tv.window->focusSystem().focus(view);
                if (writes) {
                    view->becomeFirstResponder();
                }
                tv.advance(0.5);
                for (int line = 0; line < 3 && tv.focused() == view; ++line) {
                    tv.key(Key::Down);
                }
                require(tv.focused() == below, "The focus does not go down from a text");
                tv.window->focusSystem().focus(view);
                if (writes) {
                    view->becomeFirstResponder();
                }
                for (int line = 0; line < 3 && tv.focused() == view; ++line) {
                    tv.key(Key::Up);
                }
                require(tv.focused() == above, "The focus does not go up from a text");
            }
            view->removeFromSuperview();
        }
    }
}

class Shelves final : public CollectionViewDataSource {
    public:
    size_t numberOfSections(CollectionView &) override {
        return 2;
    }

    size_t numberOfItemsInSection(CollectionView &, size_t) override {
        return 12;
    }

    std::shared_ptr<CollectionViewCell>
    cellForItemAtIndexPath(CollectionView &view, const IndexPath &indexPath) override {
        return view.dequeueReusableCell("poster", indexPath);
    }
};

std::shared_ptr<CollectionView> makeShelves(const std::shared_ptr<Shelves> &source, lightmorph::Rect frame) {
    using Dimension = CollectionLayoutDimension;
    const auto item =
        CollectionLayoutItem::make({Dimension::fractionalWidth(1), Dimension::fractionalHeight(1)});
    const auto section = CollectionLayoutSection::make(
        CollectionLayoutGroup::horizontal({Dimension::absolute(300), Dimension::absolute(200)}, {item})
    );
    section->setInterGroupSpacing(40);
    section->setOrthogonalScrollingBehavior(CollectionLayoutSectionOrthogonalScrollingBehavior::Continuous);
    const auto view =
        std::make_shared<CollectionView>(std::make_shared<CollectionViewCompositionalLayout>(section));
    view->setFrame(frame);
    view->registerCellClass<CollectionViewCell>("poster");
    view->setDataSource(source);
    return view;
}

void goingAlongShelves() {
    const auto source = std::make_shared<Shelves>();
    Television tv;
    const auto page = std::make_shared<ViewController>();
    tv.window->setRootViewController(page);
    const auto shelves = makeShelves(source, {0, 0, 1920, 1080});
    page->view()->addSubview(shelves);
    tv.advance(0.5);
    const auto at = [&] {
        const auto cell = std::dynamic_pointer_cast<CollectionViewCell>(tv.focused());
        return cell ? shelves->indexPathForCell(cell) : std::nullopt;
    };
    require(at() == IndexPath::forItem(0, 0), "A shelf does not get the focus");
    for (size_t item = 1; item < 12; ++item) {
        tv.key(Key::Right);
        tv.advance(0.6);
        require(at() == IndexPath::forItem(item, 0), "The focus does not go along a shelf");
        const auto x = tv.focused()->convertPointToView({}, page->view())->x;
        require(x >= 0 && x + 300 <= 1920, "The focus leaves the screen in a shelf");
    }
    tv.key(Key::Right);
    tv.advance(0.6);
    require(at() == IndexPath::forItem(11, 0), "The end of a shelf does not keep the focus");
    tv.key(Key::Down);
    tv.advance(0.6);
    require(at() && at()->section == 1, "The focus does not go down to the next shelf");
    tv.key(Key::Up);
    tv.advance(0.6);
    require(at() && at()->section == 0, "The focus does not go back up to a shelf");
    for (int item = 0; item < 11; ++item) {
        tv.key(Key::Left);
        tv.advance(0.6);
    }
    require(at() == IndexPath::forItem(0, 0), "The focus does not go back to where a shelf begins");
}

void searchingWithTheRemote() {
    Television tv;
    const auto page = std::make_shared<ButtonsPage>();
    const auto search = SearchController::create();
    page->navigationItem()->setSearchController(search);
    const auto navigation = std::make_shared<NavigationController>();
    navigation->setViewControllers({page}, false);
    tv.window->setRootViewController(navigation);
    tv.advance(0.5);
    const auto bar = search->searchBar();
    require(bar->bounds().size.height > 150, "The search has no room for its letters");
    // The field is above them, and the first is the one that changes them.
    tv.window->focusSystem().focus(bar->searchTextField());
    tv.key(Key::Down);
    for (int step = 0; step < 4; ++step) {
        tv.key(Key::Right);
    }
    tv.key(Key::Return);
    tv.advance(0.5);
    require(bar->text().size() == 1 && search->isActive(), "A letter does not write in the field");
    const auto letter = bar->text().front();
    require(letter >= 'a' && letter <= 'z', "The row does not begin with the letters");
    require(!bar->searchTextField()->isFirstResponder(), "A letter opens the keyboard of the system");
    tv.key(Key::Left);
    tv.key(Key::Return);
    require(bar->text().size() == 2 && bar->text()[1] == letter - 1, "The letters are not in their order");
    for (int step = 0; step < 30; ++step) {
        tv.key(Key::Right);
    }
    tv.key(Key::Return);
    tv.key(Key::Return);
    tv.advance(0.5);
    require(bar->text().empty() && !search->isActive(), "The last key does not take the letters away");
}

void goingBackThroughPages() {
    Television tv;
    const auto first = std::make_shared<ButtonsPage>();
    const auto second = std::make_shared<ButtonsPage>();
    second->preferred = second->buttons[2];
    const auto navigation = std::make_shared<NavigationController>();
    navigation->setViewControllers({first}, false);
    const auto other = std::make_shared<ButtonsPage>();
    const auto tabs = std::make_shared<TabBarController>();
    tabs->setTabs(
        {std::make_shared<Tab>("One", nullptr, "one", [navigation](Tab &) { return navigation; }),
         std::make_shared<Tab>("Two", nullptr, "two", [other](Tab &) { return other; })}
    );
    tv.window->setRootViewController(tabs);
    tv.advance(0.5);
    tv.window->focusSystem().focus(first->buttons[4]);
    navigation->pushViewController(second, true);
    tv.advance(1);
    require(tv.focused() == second->buttons[2], "A new page does not get the focus where it prefers");
    require(tv.scene->goBack(), "There is no way back");
    tv.advance(1);
    require(navigation->topViewController() == first, "Back does not go to the previous page");
    require(tv.focused() == first->buttons[4], "The page forgets what had the focus");
    require(tv.scene->goBack() && tv.focused() == tabs->tabBar(), "Back does not go to the tabs");
    require(!tv.scene->goBack(), "Back at the tabs does not leave the application");
    const auto alert = std::make_shared<ButtonsPage>();
    first->present(alert, false);
    tv.advance(0.5);
    require(tv.focused() == alert->buttons[0], "What is presented does not get the focus");
    require(tv.scene->goBack(), "Back does not close what is presented");
    tv.advance(1);
    require(!first->presentedViewController() && tv.focused(), "The focus does not come back");
}

} // namespace

int main() {
    try {
        followingWhatTheArrowsMove();
        tabbing();
        goingFromTheBarToThePage();
        changingValues();
        goingThroughRows();
        openingAMenu();
        alwaysHoldingTheFocus();
        pressingWithTheRemote();
        leavingARowOfChoices();
        comingCloserWithTheFocus();
        stayingInTheColumn();
        choosingTabs();
        bringingTheTabsBack();
        ignoringAPageThatIsAway();
        goingAlongShelves();
        choosingInAnAlert();
        choosingInAMenu();
        turningOnARow();
        choosingInsideOfARow();
        readingFromTheSofa();
        leavingAText();
        searchingWithTheRemote();
        goingBackThroughPages();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
