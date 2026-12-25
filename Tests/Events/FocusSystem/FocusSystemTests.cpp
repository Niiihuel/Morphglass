//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "UiUi/Controllers/NavigationController/NavigationController.h"
#include "UiUi/Menus/Action/Action.h"
#include "UiUi/Menus/Menu/Menu.h"
#include "UiUi/Views/BarButtonItem/BarButtonItem.h"
#include "UiUi/Views/Button/Button.h"
#include "UiUi/Views/NavigationItem/NavigationItem.h"
#include "UiUi/Views/SegmentedControl/SegmentedControl.h"
#include "UiUi/Views/Slider/Slider.h"
#include "UiUi/Views/Stepper/Stepper.h"
#include "UiUi/Views/Switch/Switch.h"
#include "UiUi/Views/TableView/TableView.h"
#include "UiUi/Views/TextField/TextField.h"
#include <iostream>

namespace {
using namespace uiui;
using namespace uiui::testing;

struct Form : ComponentScene {
    std::shared_ptr<Button> second = std::make_shared<Button>(ButtonType::System);
    std::shared_ptr<Button> first = std::make_shared<Button>(ButtonType::System);
    std::shared_ptr<TextField> field = std::make_shared<TextField>();
    std::shared_ptr<Switch> toggle = std::make_shared<Switch>();

    // Two buttons in a row, added from the last to the first, a field, and a switch.
    Form() {
        const auto place = [this](const std::shared_ptr<View> &view, ipr::Rect frame) {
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
    form.first->setMenu(Menu::create({uiui::Action::create("One", [&](uiui::Action &) { ++chosen; })}));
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
} // namespace

int main() {
    try {
        tabbing();
        goingFromTheBarToThePage();
        changingValues();
        goingThroughRows();
        openingAMenu();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
