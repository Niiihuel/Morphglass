//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include "Morphglass/Controllers/ViewController.h"
#include "Morphglass/Events/KeyCommand/KeyCommand.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Views/BarButtonItem/BarButtonItem.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/NavigationItem/NavigationItem.h"
#include "Morphglass/Views/TextField/TextField.h"

namespace {
using namespace morphglass;
using namespace morphglass::testing;

#if defined(__APPLE__)
constexpr uint32_t primary = Command;
#else
constexpr uint32_t primary = ControlModifier;
#endif

void matching() {
    const KeyCommand find{.input = "f"};
    require(find.matches({.modifiers = primary, .characters = "f"}), "The command does not match its key");
    require(
        find.matches({.modifiers = primary | CapsLock, .characters = "F"}), "Caps lock stops the command"
    );
    require(!find.matches({.characters = "f"}), "The command matches without its modifier");
    require(!find.matches({.modifiers = primary | Shift, .characters = "F"}), "Another modifier is ignored");
    const KeyCommand close{.key = Key::Escape, .modifiers = 0};
    require(
        close.matches({.key = Key::Escape}) && !close.matches({.key = Key::Return}),
        "A named key does not match"
    );
    const KeyCommand undo{.input = "z", .modifiers = KeyCommand::Primary | Shift};
#if defined(__APPLE__)
    require(undo.displayText() == "\u21E7\u2318Z", "The shortcut reads " + undo.displayText());
#else
    require(undo.displayText() == "Ctrl+Shift+Z", "The shortcut reads " + undo.displayText());
#endif
}

void dispatching() {
    ComponentScene scene;
    const auto controller = std::make_shared<ViewController>();
    scene.window->setRootViewController(controller);
    const auto field = std::make_shared<TextField>();
    field->setFrame({0, 0, 200, 40});
    controller->view()->addSubview(field);
    const auto button = std::make_shared<Button>();
    button->setFrame({0, 60, 200, 40});
    controller->view()->addSubview(button);
    int found = 0;
    int plain = 0;
    int selected = 0;
    int saved = 0;
    controller->addKeyCommand({.input = "f", .handler = [&] { ++found; }});
    controller->addKeyCommand({.input = "g", .modifiers = 0, .handler = [&] { ++plain; }});
    button->setAction([&](const auto &) { ++saved; });
    button->setKeyboardShortcut(KeyCommand{.input = "s"});
    const auto press = [&](std::string characters, uint32_t modifiers) {
        return scene.window->eventDispatcher()->dispatchKey(
            {.modifiers = modifiers, .characters = std::move(characters)}
        );
    };
    require(press("f", primary) && found == 1, "The controller in front did not get its command");
    require(press("g", 0) && plain == 1, "A command without modifiers did not work");
    require(press("s", primary) && saved == 1, "The button's shortcut did not press it");
    require(!press("q", primary), "A key without a command was taken");

    field->becomeFirstResponder();
    press("g", 0);
    require(plain == 1, "A letter being typed was taken by a command");
    require(press("f", primary) && found == 2, "The command did not reach the controller of the field");
    field->insertText("text");
    press("a", primary);
    require(field->selectedTextRange().length == 4, "The field lost its own shortcut");
    controller->addKeyCommand(
        {.input = "a", .handler = [&] { ++selected; }, .wantsPriorityOverSystemBehavior = true}
    );
    press("a", primary);
    require(selected == 1, "The command that wants priority did not get it");

    int duplicated = 0;
    const auto duplicate =
        morphglass::Action::create("Duplicate", [&](morphglass::Action &) { ++duplicated; });
    duplicate->setKeyCommand(KeyCommand{.input = "d"});
    const auto more = std::make_shared<Button>();
    more->setFrame({0, 120, 200, 40});
    more->setMenu(Menu::create({Menu::create("Edit", nullptr, {}, MenuOptions::DisplayInline, {duplicate})}));
    controller->view()->addSubview(more);
    require(
        press("d", primary) && duplicated == 1, "The shortcut of a closed menu does not perform its action"
    );
    duplicate->setAttributes(MenuElementAttributes::Disabled);
    more->setMenu(Menu::create({duplicate}));
    require(!press("d", primary) && duplicated == 1, "A disabled action answers to its shortcut");

    button->setEnabled(false);
    require(!press("s", primary) && saved == 1, "A disabled button answers to its shortcut");
    button->setEnabled(true);
    button->setHidden(true);
    require(!press("s", primary) && saved == 1, "A hidden button answers to its shortcut");
}

void barItems() {
    ComponentScene scene;
    const auto page = std::make_shared<ViewController>();
    int undone = 0;
    int shared = 0;
    const auto undo = std::make_shared<BarButtonItem>("Undo", [&](auto &&...) { ++undone; });
    undo->setKeyboardShortcut(KeyCommand{.input = "z"});
    const auto share = morphglass::Action::create("Share", [&](morphglass::Action &) { ++shared; });
    share->setKeyCommand(KeyCommand{.input = "s"});
    const auto more = std::make_shared<BarButtonItem>("More", nullptr);
    more->setMenu(Menu::create({share}));
    page->navigationItem()->setRightBarButtonItems({undo, more});
    const auto navigation = std::make_shared<NavigationController>();
    navigation->pushViewController(page, false);
    scene.window->setRootViewController(navigation);
    scene.advance(0.5);
    require(scene.key(Key::Unknown, primary, "z") && undone == 1, "The shortcut of a bar item does nothing");
    require(scene.key(Key::Unknown, primary, "s") && shared == 1, "The menu of a bar item has no shortcuts");
}
} // namespace

int main() {
    try {
        matching();
        dispatching();
        barItems();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
