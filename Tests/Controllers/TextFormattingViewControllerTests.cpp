//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Controllers/TextFormattingViewController/TextFormattingViewController.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/ColorWell/ColorWell.h"
#include "Morphglass/Views/ControlGroup/ControlGroup.h"
#include <cmath>
#include <set>

namespace {
using namespace morphglass;
using Component = TextFormattingComponent;
using Kind = TextFormattingChange::Kind;

struct Receiver final : TextFormattingViewControllerDelegate {
    std::vector<TextFormattingChange> changes;
    int finished = 0;

    void textFormattingViewControllerDidChange(
        TextFormattingViewController &, const TextFormattingChange &change
    ) override {
        changes.push_back(change);
    }

    void textFormattingViewControllerDidFinish(TextFormattingViewController &) override {
        ++finished;
    }
};

template <typename T> void find(const std::shared_ptr<View> &view, std::vector<std::shared_ptr<T>> &found) {
    if (const auto match = std::dynamic_pointer_cast<T>(view)) {
        found.push_back(match);
    }
    for (const auto &child : view->subviews()) {
        find(child, found);
    }
}
} // namespace

int main() {
    using namespace morphglass::testing;
    ComponentScene f({393, 852});
    auto traits = f.window->traitCollection();
    traits.userInterfaceIdiom = UserInterfaceIdiom::Phone;
    traits.horizontalSizeClass = UserInterfaceSizeClass::Compact;
    f.scene->setTraitCollection(traits);
    f.advance();
    const auto receiver = std::make_shared<Receiver>();
    const auto panel = std::make_shared<TextFormattingViewController>(TextFormattingConfiguration{
        .groups =
            {{Component::FormattingStyles},
             {Component::FontAttributes, Component::Highlight},
             {Component::ListStyles, Component::TextIndentation, Component::TextColor}},
        .styles = {{"title", "Title", {.font = Font::boldSystemFont(28)}}, {"body", "Body"}},
    });
    panel->setDelegate(receiver);
    panel->setFormattingDescriptor({.fonts = {Font::boldSystemFont(17)}, .styleKey = "body"});
    f.root->present(panel, false);
    f.advance(1);
    std::vector<std::shared_ptr<ControlGroup>> groups;
    find(panel->view(), groups);
    require(groups.size() == 4, "Each component of buttons has a group");
    const auto &attributes = groups[0]->buttons();
    require(attributes.size() == 4 && attributes[0]->isSelected(), "Bold text shows its button on");
    require(!attributes[1]->isSelected(), "And the others off");
    const double column = attributes[0]->bounds().size.width;
    require(
        near(groups[2]->buttons()[0]->bounds().size.width, groups[3]->buttons()[0]->bounds().size.width, 4),
        "The buttons of a row are about as wide"
    );
    require(column > 40, "And can be touched");

    f.tap(f.centerOf(attributes[0]));
    require(
        receiver->changes.size() == 1 && receiver->changes[0].kind == Kind::Bold &&
            !std::get<bool>(receiver->changes[0].value) && !attributes[0]->isSelected(),
        "A tap turns it off and tells"
    );
    const auto &lists = groups[2]->buttons();
    f.tap(f.centerOf(lists[0]));
    f.tap(f.centerOf(lists[2]));
    require(!lists[0]->isSelected() && lists[2]->isSelected(), "One list at a time");
    require(std::get<TextListStyle>(receiver->changes.back().value) == TextListStyle::Decimal, "The last");
    f.tap(f.centerOf(lists[2]));
    require(
        !lists[2]->isSelected() && std::holds_alternative<std::monostate>(receiver->changes.back().value),
        "Touching it again removes it"
    );
    f.tap(f.centerOf(groups[3]->buttons()[1]));
    require(receiver->changes.back().kind == Kind::IncreaseIndentation, "The indentation has no state");
    std::vector<std::shared_ptr<Button>> buttons;
    find(panel->view(), buttons);
    const auto title = *std::ranges::find_if(buttons, [](const auto &button) {
        return button->configuration()->title == "Title";
    });
    f.tap(f.centerOf(title));
    require(
        title->isSelected() && std::get<std::string>(receiver->changes.back().value) == "title",
        "A style is chosen by its key"
    );
    std::vector<std::shared_ptr<ColorWell>> wells;
    find(panel->view(), wells);
    f.tap(f.centerOf(wells.at(0)));
    f.advance(1);
    require(panel->presentedViewController() != nullptr, "The color opens a picker");
    panel->presentedViewController()->dismiss();
    f.advance(1);
    panel->setFormattingDescriptor({.lists = {TextListStyle::Disc, TextListStyle::Decimal}});
    require(!lists[0]->isSelected() && !lists[2]->isSelected(), "Several values show none");
    panel->dismiss();
    f.advance(1);
    require(receiver->finished == 1, "It tells that it closed");
    f.advance(1);

    // The panel of iOS: as tall as its rows, which are fewer in a sheet than in a popover.
    const auto usual = std::make_shared<TextFormattingViewController>();
    require(usual->preferredContentSize() == lightmorph::Size{320, 313}, "Five rows in a popover");
    f.root->present(usual, true);
    f.advance(2);
    const auto rows = [&](const auto &shown) {
        std::vector<std::shared_ptr<ControlGroup>> capsules;
        find(shown->view(), capsules);
        std::set<double> tops;
        for (const auto &capsule : capsules) {
            tops.insert(std::round(f.centerOf(capsule).y));
        }
        return tops.size();
    };
    require(rows(usual) == 3, "Three rows in a sheet");
    const auto height = usual->view()->bounds().size.height;
    require(near(height, 247 + f.window->safeAreaInsets().bottom, 1), "The sheet is as tall as the panel");

    // Whoever keeps the views may use them when nobody has the controller.
    auto gone = std::make_shared<TextFormattingViewController>();
    gone->setDelegate(receiver);
    std::vector<std::shared_ptr<Button>> orphans;
    find(gone->view(), orphans);
    const auto left = gone->view();
    const auto controller = std::weak_ptr(gone);
    gone = nullptr;
    require(controller.expired() && orphans.size() > 10, "Something keeps the controller");
    const int before = receiver->finished;
    for (const auto &button : orphans) {
        button->sendActionsForControlEvents(ControlEvent::TouchUpInside);
    }
    require(receiver->finished == before, "And its buttons do nothing");
}
