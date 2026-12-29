//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Source/Accessibility/AccessibilityTree.h"
#include "Morphglass/Controllers/AlertController/AlertController.h"
#include "Morphglass/Controllers/TableViewController/TableViewController.h"
#include "Morphglass/Interactions/ToolTipInteraction/ToolTipInteraction.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/Form/Form.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include "Morphglass/Views/SegmentedControl/SegmentedControl.h"
#include "Morphglass/Views/Slider/Slider.h"
#include "Morphglass/Views/Switch/Switch.h"
#include "Morphglass/Views/TextField/TextField.h"
#include <algorithm>
#include <cmath>
#include <iostream>

using namespace morphglass;
using namespace morphglass::testing;
using detail::AccessibilityNode;
using detail::AccessibilityTree;

namespace {
// By its name.
const AccessibilityNode *find(const AccessibilityTree &tree, const std::string &label) {
    const auto found = std::ranges::find(tree.nodes, label, &AccessibilityNode::label);
    return found == tree.nodes.end() ? nullptr : &*found;
}

const AccessibilityNode &get(const AccessibilityTree &tree, const std::string &label) {
    const auto *node = find(tree, label);
    require(node != nullptr, "The tree has \"" + label + "\"");
    return *node;
}

bool is(const AccessibilityNode &node, AccessibilityTraits traits) {
    return (node.traits & traits) == traits;
}

template <typename T> std::shared_ptr<T> place(ComponentScene &scene, std::shared_ptr<T> view, double y) {
    scene.root->view()->addSubview(view);
    view->setFrame({20, y, 200, 40});
    return view;
}

void testNamesValuesAndTraits() {
    ComponentScene scene;
    auto label = std::make_shared<Label>();
    label->setText("Title");
    place(scene, label, 100);
    auto button = place(scene, std::make_shared<Button>(), 150);
    button->setTitle("Play");
    int presses = 0;
    button->setAction([&](const auto &) { ++presses; });
    auto icon = place(scene, std::make_shared<Button>(), 200);
    icon->setImage(Image::systemNamed("xmark"));
    auto tipped = place(scene, std::make_shared<Button>(), 250);
    tipped->addInteraction(std::make_shared<ToolTipInteraction>("Queue"));
    auto toggle = place(scene, std::make_shared<Switch>(), 300);
    toggle->setAccessibilityLabel("Wi-Fi");
    toggle->setOn(true);
    auto slider = place(scene, std::make_shared<Slider>(), 350);
    slider->setAccessibilityLabel("Volume");
    slider->setValue(0.5F);
    auto field = place(scene, std::make_shared<TextField>(), 400);
    field->setPlaceholder("Name");
    field->setText("Ana");
    scene.advance();

    const AccessibilityTree tree(*scene.scene);
    require(is(get(tree, "Title"), AccessibilityTraits::StaticText), "A label is text");
    const auto &play = get(tree, "Play");
    require(is(play, AccessibilityTraits::Button) && play.isElement, "A button takes its title's name");
    require(
        play.frame && near(play.frame->origin.x, 20) && near(play.frame->origin.y, 150) &&
            near(play.frame->size.width, 200),
        "Its frame is in the scene"
    );
    require(play.children.empty(), "The title is not said again");
    require(find(tree, "Close") != nullptr, "A symbol alone names its button");
    require(get(tree, "Queue").hint.empty(), "A tool tip names what has no other name, once");
    require(get(tree, "Wi-Fi").value == "1", "A switch says whether it is on");
    const auto &volume = get(tree, "Volume");
    require(
        volume.value == "50%" && volume.range && near(volume.range->value, 0.5), "A slider has its range"
    );
    const auto &name = get(tree, "Name");
    require(name.value == "Ana" && name.selection, "A field has its text and where the caret is");
    require(
        play.identifier == tree.node(play.identifier)->identifier && find(tree, "Play") < find(tree, "Name"),
        "They are in reading order"
    );

    require(button->accessibilityActivate() && presses == 1, "Activating a button presses it");
    button->setEnabled(false);
    require(!button->accessibilityActivate() && presses == 1, "One that is not enabled does nothing");
    require(
        hasAny(button->accessibilityTraits(), AccessibilityTraits::NotEnabled),
        "Its traits say that it is not"
    );
    int changes = 0;
    slider->addAction([&](const auto &) { ++changes; }, ControlEvent::ValueChanged);
    slider->adjustAccessibilityValue(2);
    require(
        near(slider->value(), 1) && changes == 1, "A value is set within its range, and the app hears of it"
    );

    field->setSecureTextEntry(true);
    const AccessibilityTree secure(*scene.scene);
    require(get(secure, "Name").value == "\u2022\u2022\u2022", "A password is never told");
}

void testTurnedView() {
    ComponentScene scene;
    auto button = place(scene, std::make_shared<Button>(), 100);
    button->setTitle("Play");
    button->setFrame({100, 200, 100, 100});
    button->setTransform(lightmorph::Transform3D::rotation(std::acos(-1) / 4, 0, 0, 1));
    const auto frame = get(AccessibilityTree(*scene.scene), "Play").frame;
    require(
        frame && near(frame->size.width, 141.42, 0.01) && near(frame->size.height, 141.42, 0.01) &&
            near(frame->origin.x, 79.29, 0.01) && near(frame->origin.y, 179.29, 0.01),
        "A view that is turned has the frame around its four corners"
    );
}

void testRequests() {
    ComponentScene scene;
    auto scroll = place(scene, std::make_shared<ScrollView>(), 100);
    scroll->setContentInsetAdjustmentBehavior(ScrollViewContentInsetAdjustmentBehavior::Never);
    scroll->setContentSize({200, 100});
    auto last = std::make_shared<View>();
    last->setIsAccessibilityElement(true);
    last->setAccessibilityLabel("Last");
    scroll->addSubview(last);
    last->setFrame({0, 80, 200, 20});
    auto slider = place(scene, std::make_shared<Slider>(), 200);
    slider->setAccessibilityLabel("Volume");
    slider->setValue(0.5F);
    auto field = place(scene, std::make_shared<TextField>(), 300);
    field->setPlaceholder("Name");
    field->setText("Ana");
    scene.advance();

    const auto isScroll = [&](const auto &node) { return node.view.lock() == scroll; };
    require(
        std::ranges::none_of(AccessibilityTree(*scene.scene).nodes, isScroll),
        "Only the systems that ask for them get the scroll views"
    );
    const AccessibilityTree tree(*scene.scene, true);
    const auto list = std::ranges::find_if(tree.nodes, isScroll);
    require(list != tree.nodes.end(), "A system that scrolls by itself gets the scroll views");
    const auto offsetAfter = [&](bool forward) {
        list->scroll(forward);
        for (int frame = 0; frame < 120; ++frame) {
            scene.advance();
        }
        return scroll->contentOffset().y;
    };
    require(offsetAfter(true) == 40, "It scrolls by what is seen of it");
    require(offsetAfter(true) == 60, "It stops at the end");
    require(offsetAfter(false) == 20, "It scrolls back");
    get(tree, "Last").reveal();
    for (int frame = 0; frame < 120; ++frame) {
        scene.advance();
    }
    require(scroll->contentOffset().y == 60, "What a reader goes to is shown");

    const auto &volume = get(tree, "Volume");
    volume.adjust(1);
    require(std::abs(slider->value() - 0.55F) < 1e-4F, "A step is a twentieth of a slider");
    volume.setValue(7);
    require(slider->value() == 1, "A value stays in its range");
    slider->setEnabled(false);
    volume.setValue(0);
    require(slider->value() == 1, "A control that is not enabled does not change");
    get(tree, "Name").select({1, 2});
    require(field->selectedTextRange() == TextRange{1, 2}, "A reader selects text");
    int edits = 0;
    field->addAction([&](const auto &) { ++edits; }, ControlEvent::EditingChanged);
    get(tree, "Name").setText("Eva 😀");
    require(field->text() == "Eva 😀" && edits == 1, "A reader writes the whole text of a field");
    require(field->selectedTextRange() == TextRange{6, 0}, "The caret goes to the end");
    get(tree, "Name").setText("");
    require(field->text().empty(), "A reader empties a field");
    field->setEnabled(false);
    get(tree, "Name").setText("Ana");
    require(field->text().empty(), "One that is not enabled keeps its text");
    require(detail::quoted("a\"\\\n") == "\"a\\\"\\\\\\u000a\"", "Text is written as JSON has it");
}

void testWhatIsLeftOut() {
    ComponentScene scene;
    auto group = place(scene, std::make_shared<View>(), 100);
    auto first = std::make_shared<Button>();
    first->setTitle("First");
    group->addSubview(first);
    auto second = place(scene, std::make_shared<Button>(), 200);
    second->setTitle("Second");
    scene.advance();
    const auto has = [&](const std::string &label) {
        return find(AccessibilityTree(*scene.scene), label) != nullptr;
    };
    require(has("First") && has("Second"), "Both are there");
    second->setHidden(true);
    require(!has("Second"), "Not what is hidden");
    second->setHidden(false);
    group->setAccessibilityElementsHidden(true);
    require(!has("First") && has("Second"), "Nor what is left out on purpose");
    group->setAccessibilityElementsHidden(false);
    group->setAccessibilityViewIsModal(true);
    require(has("First") && !has("Second"), "Nor what is beside a modal view");
    group->setAccessibilityLabel("Transport");
    const AccessibilityTree tree(*scene.scene);
    const auto &transport = get(tree, "Transport");
    require(
        !transport.isElement && transport.children == std::vector{get(tree, "First").identifier},
        "A group with a name holds its own"
    );
}

void testParts() {
    ComponentScene scene;
    auto segments = place(scene, std::make_shared<SegmentedControl>(), 100);
    segments->insertSegment({"Day"}, 0);
    segments->insertSegment({"Week"}, 1);
    segments->setSelectedSegmentIndex(0);
    int changes = 0;
    segments->addAction([&](const auto &) { ++changes; }, ControlEvent::ValueChanged);
    scene.advance();
    const AccessibilityTree tree(*scene.scene);
    require(is(get(tree, "Day"), AccessibilityTraits::Selected), "The selected segment says so");
    const auto &week = get(tree, "Week");
    require(!is(week, AccessibilityTraits::Selected) && week.frame->origin.x > 100, "Each has its place");
    week.activate();
    require(segments->selectedSegmentIndex() == 1u && changes == 1, "Activating one chooses it");
    week.activate();
    require(changes == 1, "But not twice");
}

void testRows() {
    ComponentScene scene;
    int sent = 0;
    const auto form = Form::create(
        {{"Sounds", {FormRow::toggle("Clicks", true, {}), FormRow::button("Send", [&] { ++sent; })}}}
    );
    scene.root->view()->addSubview(form);
    form->setFrame({0, 0, 400, 800});
    scene.advance(0.5);
    const AccessibilityTree tree(*scene.scene);
    const auto toggle = std::ranges::find_if(tree.nodes, [](const AccessibilityNode &node) {
        return is(node, AccessibilityTraits::ToggleButton);
    });
    require(toggle != tree.nodes.end() && toggle->label == "Clicks", "A switch takes the name of its row");
    const auto list =
        std::ranges::find(tree.nodes, AccessibilityContainerType::List, &AccessibilityNode::container);
    require(list != tree.nodes.end(), "The rows are in a list");
    const auto row = get(tree, "Send").view.lock();
    require(row && row->accessibilityActivate(), "A row can be chosen");
    scene.advance(0.5);
    require(sent == 1, "As a tap does");
}

struct Rows final : TableViewController {
    std::vector<std::string> names{"Apple", "Banana"};
    std::vector<std::string> *done = nullptr;

    void viewDidLoad() override {
        TableViewController::viewDidLoad();
        tableView()->registerCell("cell", [] { return std::make_shared<TableViewCell>(); });
    }

    size_t numberOfRowsInSection(TableView &, size_t) override {
        return names.size();
    }

    std::shared_ptr<TableViewCell>
    cellForRowAtIndexPath(TableView &table, const IndexPath &indexPath) override {
        const auto cell = table.dequeueReusableCell("cell", indexPath);
        auto content = cell->defaultContentConfiguration();
        content.text = names[indexPath.item];
        cell->setContentConfiguration(std::make_shared<ListContentConfiguration>(content));
        return cell;
    }

    std::optional<SwipeActionsConfiguration>
    trailingSwipeActionsConfigurationForRowAtIndexPath(TableView &, const IndexPath &path) override {
        SwipeActionsConfiguration swipe;
        for (const std::string title : {"Delete", "Flag"}) {
            swipe.actions.push_back(
                std::make_shared<ContextualAction>(
                    ContextualActionStyle::Normal,
                    title,
                    [done = done, title, path](auto &, auto &, auto end) {
                        done->push_back(title + std::to_string(path.item));
                        end(true);
                    }
                )
            );
        }
        return swipe;
    }
};

void testRowActions() {
    ComponentScene scene;
    std::vector<std::string> done;
    const auto rows = std::make_shared<Rows>();
    rows->done = &done;
    const auto list = rows->tableView();
    scene.root->view()->addSubview(list);
    list->setFrame({0, 0, 400, 800});
    scene.advance(0.5);
    const AccessibilityTree tree(*scene.scene);
    const auto actions = std::ranges::count(tree.nodes, std::string("Delete"), &AccessibilityNode::label);
    require(actions == 2, "Each row has what its swipe would show");
    const auto &flag = get(tree, "Flag");
    const auto &row = tree.nodes[flag.parent];
    require(
        row.label == "Apple" && flag.identifier != row.identifier && row.children.size() == 2,
        "Within the row, with a name of their own"
    );
    require(
        flag.frame && row.frame && near(flag.frame->origin.x + flag.frame->size.width, row.frame->size.width),
        "At its trailing edge"
    );
    flag.activate();
    require(done == std::vector<std::string>{"Flag0"}, "They do what the swipe's buttons do");
    rows->names.erase(rows->names.begin());
    list->deleteRowsAtIndexPaths({{0, 0}});
    scene.advance(1);
    flag.activate();
    require(done.size() == 1, "But not to the row that has come in its place");

    const auto button = std::make_shared<Button>();
    button->setTitle("Song");
    button->setAccessibilityCustomActions({{{"Love", [&] { done.push_back("Love"); }}}});
    scene.root->view()->addSubview(button);
    button->setFrame({0, 600, 200, 40});
    scene.advance();
    get(AccessibilityTree(*scene.scene), "Love").activate();
    require(done.back() == "Love", "An application adds its own to any element");
}

void testMenuKey() {
    ComponentScene scene;
    const auto button = place(scene, std::make_shared<Button>(), 300);
    button->setTitle("Song");
    button->setMenu(Menu::create({Action::create("Copy", [](auto &&...) {})}));
    scene.scene->setMediaTimeSource([&] { return scene.time; });
    scene.advance();
    require(!scene.scene->dispatchKey({Key::Menu, true}), "Without the focus there is nothing to open");
    require(scene.window->focusSystem().focus(button), "The button takes the focus");
    scene.scene->dispatchKey({Key::Menu, true});
    scene.advance(1);
    require(find(AccessibilityTree(*scene.scene), "Copy"), "The menu key opens the menu of what has it");
}

void testAlerts() {
    ComponentScene scene;
    auto behind = place(scene, std::make_shared<Button>(), 100);
    behind->setTitle("Behind");
    bool deleted = false;
    const auto alert = AlertController::create("Delete?", "It cannot be undone.");
    alert->addAction(AlertAction::create("Delete", AlertAction::Style::Destructive, [&](auto &&...) {
        deleted = true;
    }));
    scene.root->present(alert, true);
    scene.advance(1);
    const AccessibilityTree tree(*scene.scene);
    require(!find(tree, "Behind"), "An alert covers what is behind it");
    const auto dialog = std::ranges::find(tree.nodes, true, &AccessibilityNode::isDialog);
    require(
        dialog != tree.nodes.end() && dialog->label == "Delete?" && tree.focus == dialog->identifier,
        "It is a dialog with its title's name"
    );
    require(find(tree, "It cannot be undone."), "It has its message");
    get(tree, "Delete").view.lock()->accessibilityActivate();
    scene.advance(1);
    require(deleted && find(AccessibilityTree(*scene.scene), "Behind"), "Its actions end it");
}
} // namespace

int main() {
    try {
        testNamesValuesAndTraits();
        testTurnedView();
        testRequests();
        testWhatIsLeftOut();
        testParts();
        testRows();
        testRowActions();
        testMenuKey();
        testAlerts();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
