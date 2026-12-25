//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "UiUi/Menus/Action/Action.h"
#include "UiUi/Menus/Menu/Menu.h"
#include "UiUi/Views/Button/Button.h"

int main() {
    using namespace uiui;
    using namespace uiui::testing;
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
