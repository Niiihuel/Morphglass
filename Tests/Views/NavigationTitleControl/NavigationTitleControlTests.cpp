//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "UiUi/Controllers/NavigationController/NavigationController.h"
#include "UiUi/Menus/Action/Action.h"
#include "UiUi/Menus/Menu/Menu.h"
#include "UiUi/Views/NavigationItem/NavigationItem.h"
#include "UiUi/Views/NavigationTitleControl/NavigationTitleControl.h"
#include <iostream>

namespace {
using namespace uiui;
using namespace uiui::testing;

std::shared_ptr<TextField> fieldIn(const std::shared_ptr<View> &view) {
    for (const auto &subview : view->subviews()) {
        if (auto field = std::dynamic_pointer_cast<TextField>(subview)) {
            return field;
        }
    }
    return nullptr;
}

void renaming() {
    ComponentScene scene;
    const auto page = std::make_shared<ViewController>();
    std::vector<std::string> names;
    const auto title =
        NavigationTitleControl::create("Notes", nullptr, [&](const auto &name) { names.push_back(name); });
    page->navigationItem()->setTitleView(title);
    const auto navigation = std::make_shared<NavigationController>();
    navigation->pushViewController(page, false);
    scene.window->setRootViewController(navigation);
    scene.advance(0.5);
    require(
        near(title->center().x, title->superview()->bounds().size.width / 2, 1), "The title is not centered"
    );
    const double width = title->bounds().size.width;
    require(width > 60 && width < 160, "The title is " + std::to_string(width) + " wide");

    const auto field = fieldIn(title);
    title->beginRenaming();
    scene.advance(0.5);
    require(
        field->isFirstResponder() && field->selectedTextRange().length == 5, "The title is not being edited"
    );
    require(title->bounds().size.width > width, "The field has no room to write");
    field->insertText("Ideas");
    scene.key(Key::Return);
    require(
        title->title() == "Ideas" && names == std::vector<std::string>{"Ideas"}, "Return lost the new title"
    );
    require(!title->isRenaming() && !field->isFirstResponder(), "Return did not end the renaming");

    title->beginRenaming();
    field->insertText("Other");
    scene.key(Key::Escape);
    require(
        title->title() == "Ideas" && names.size() == 1 && !title->isRenaming(), "Escape kept the new title"
    );

    title->beginRenaming();
    field->insertText("");
    field->resignFirstResponder();
    require(
        title->title() == "Ideas" && names.size() == 1 && !title->isRenaming(), "An empty title was kept"
    );

    const auto button = RenameButton::create(title);
    button->sendActionsForControlEvents(ControlEvent::PrimaryActionTriggered);
    require(title->isRenaming(), "The button does not start the renaming");
}
} // namespace

int main() {
    try {
        renaming();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
