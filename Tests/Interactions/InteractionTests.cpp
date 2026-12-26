//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Tests/Support/ScrollInput.h"
#include "Morphglass/Interactions/EditMenuInteraction/EditMenuInteraction.h"
#include "Morphglass/Interactions/ToolTipInteraction/ToolTipInteraction.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include <iostream>

namespace {
using namespace morphglass;
using namespace morphglass::testing;

std::shared_ptr<View> named(const std::shared_ptr<View> &parent, const std::string &name) {
    for (const auto &child : parent->subviews()) {
        if (child->layer()->name() == name) {
            return child;
        }
    }
    return nullptr;
}

struct Commands final : EditMenuInteractionDelegate {
    std::vector<std::string> titles{"Bold", "Italic"};
    std::vector<std::string> performed;
    int dismissed = 0;

    std::shared_ptr<Menu>
    menuForConfiguration(EditMenuInteraction &, const EditMenuConfiguration &) override {
        std::vector<std::shared_ptr<MenuElement>> elements;
        for (const auto &title : titles) {
            elements.push_back(Action::create(title, [this, title](auto &) { performed.push_back(title); }));
        }
        return Menu::create(std::move(elements));
    }

    void willDismissMenu(EditMenuInteraction &, const EditMenuConfiguration &) override {
        ++dismissed;
    }
};

// What is around the menu does what it does without one, and the menu leaves as it begins to.
void leavesForWhatIsAroundIt() {
    ComponentScene f;
    const auto scrollView = std::make_shared<ScrollView>();
    scrollView->setFrame({0, 0, 400, 800});
    scrollView->setContentSize({400, 4000});
    f.root->view()->addSubview(scrollView);
    const auto commands = std::make_shared<Commands>();
    const auto interaction = std::make_shared<EditMenuInteraction>(commands);
    scrollView->addInteraction(interaction);
    f.advance();
    interaction->presentEditMenu({"", {200, 300}});
    f.advance(1);
    f.send(PointerPhase::Began, {200, 600});
    f.advance(0.05);
    require(!interaction->isMenuVisible(), "A finger elsewhere does not close it");
    for (int step = 1; step <= 10; ++step) {
        f.send(PointerPhase::Moved, {200, 600 - 10.0 * step});
        f.advance();
    }
    require(scrollView->contentOffset().y > 50, "And the same finger does not scroll");
    f.send(PointerPhase::Ended, {200, 500});
    f.advance(2);
    const double offset = scrollView->contentOffset().y;
    interaction->presentEditMenu({"", {200, offset + 300}});
    f.advance(1);
    require(interaction->isMenuVisible(), "It opens again");
    for (const auto phase :
         {InputPhase::Began, InputPhase::Changed, InputPhase::Changed, InputPhase::Ended}) {
        f.scene->dispatchScroll(trackpadScroll({200, 600}, {0, -40}, f.time, phase));
        f.advance(0.05);
    }
    f.advance(1);
    require(!interaction->isMenuVisible(), "Nor does a trackpad");
    require(scrollView->contentOffset().y > offset + 20, "Which scrolls as well");
}

void editsBesideAPoint() {
    ComponentScene f;
    const auto view = std::make_shared<View>();
    view->setFrame({0, 0, 400, 800});
    f.root->view()->addSubview(view);
    const auto commands = std::make_shared<Commands>();
    const auto interaction = std::make_shared<EditMenuInteraction>(commands);
    view->addInteraction(interaction);
    f.advance();
    interaction->presentEditMenu({"", {200, 300}});
    f.advance(1);
    auto bar = std::static_pointer_cast<VisualEffectView>(named(f.window, "EditMenu"));
    require(bar != nullptr && interaction->isMenuVisible(), "The commands are shown");
    require(near(bar->center().x, 204) && near(bar->center().y, 300 - 15 - 22), "Above the point");
    const auto parts = bar->contentView()->subviews();
    require(parts.size() == 4 && near(parts[2]->bounds().size.width, 1), "A line is between two commands");
    f.send(PointerPhase::Began, f.centerOf(parts[3]));
    f.advance(0.1);
    require(near(parts[2]->alpha(), 0) && parts[0]->alpha() > 0, "It leaves while one of them is held");
    f.send(PointerPhase::Ended, f.centerOf(parts[3]));
    f.advance(1);
    require(commands->performed == std::vector<std::string>{"Italic"}, "A command does what it says");
    require(!named(f.window, "EditMenu") && commands->dismissed == 1, "And the menu leaves");
    interaction->presentEditMenu({"", {200, 300}});
    f.advance(1);
    require(f.key(Key::Escape) && !interaction->isMenuVisible(), "Escape does not close it");
    f.advance(1);
    require(!named(f.window, "EditMenu") && !f.key(Key::Escape), "Something of it stays");
    commands->dismissed = 1;
    interaction->presentEditMenu({"", {10, 20}});
    f.advance(1);
    bar = std::static_pointer_cast<VisualEffectView>(named(f.window, "EditMenu"));
    require(near(bar->center().x - bar->bounds().size.width / 2, 16), "It stays in the window");
    require(bar->center().y > 20, "And goes below without room above");
    f.tap({300, 600});
    f.advance(1);
    require(!interaction->isMenuVisible() && commands->performed.size() == 1, "A tap elsewhere dismisses it");
    commands->titles = {"Cut", "Copy", "Paste", "Select All", "Look Up", "Translate", "Search Web", "Share"};
    interaction->presentEditMenu({"", {200, 300}});
    f.advance(1);
    bar = std::static_pointer_cast<VisualEffectView>(named(f.window, "EditMenu"));
    require(bar->bounds().size.width <= 400 - 32, "Many commands take one row");
    const auto more = bar->contentView()->subviews().back();
    require(more->layer()->name() == "EditMenuMore", "And a button for the others");
    f.tap(f.centerOf(more));
    f.advance(1);
    require(named(f.window, "ContextMenuContainer") != nullptr, "Which grows into a menu");
    f.tap({20, 700});
    f.advance(2);
    require(
        !named(f.window, "ContextMenuContainer") && !named(f.window, "EditMenu"),
        "Both leave with a tap elsewhere"
    );
    interaction->presentEditMenu({"", {200, 300}});
    f.advance(1);
    view->removeFromSuperview();
    require(!named(f.window, "EditMenu"), "It does not outlive its view");
}

void tellsWhatAViewDoes() {
    ComponentScene f;
    const auto view = std::make_shared<View>();
    view->setFrame({100, 100, 100, 40});
    f.root->view()->addSubview(view);
    const auto interaction = std::make_shared<ToolTipInteraction>("Sends the message");
    view->addInteraction(interaction);
    f.advance();
    const auto hover = [&](lightmorph::Point point) {
        HoverFrame frame;
        frame.location = point;
        frame.timestamp = f.time;
        f.scene->dispatchHover(frame);
        f.advance();
    };
    hover({150, 120});
    f.advance(0.5);
    hover({152, 120});
    f.advance(0.7);
    require(!interaction->isToolTipVisible(), "A moving pointer gets no help");
    f.advance(0.5);
    const auto tip = named(f.window, "ToolTip");
    require(interaction->isToolTipVisible() && tip, "One that rests does");
    require(tip->center().y > 120 + 12 && tip->center().x > 150, "Beside it");
    hover({300, 400});
    f.advance(0.5);
    require(!interaction->isToolTipVisible() && !named(f.window, "ToolTip"), "Until it leaves");
}
} // namespace

int main() {
    try {
        editsBesideAPoint();
        leavesForWhatIsAroundIt();
        tellsWhatAViewDoes();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
