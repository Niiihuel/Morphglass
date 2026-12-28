//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/Form/Form.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/PickerView/PickerView.h"
#include "Morphglass/Views/SegmentedControl/SegmentedControl.h"
#include <iostream>

namespace {
using namespace morphglass;
using namespace morphglass::testing;

const std::vector<PickerOption> flavors{{"Lemon"}, {"Mint"}, {"Vanilla"}};

void picks() {
    ComponentScene f;
    const auto picker = Picker::create(flavors);
    picker->setFrame({20, 100, 200, 44});
    f.root->view()->addSubview(picker);
    int changes = 0;
    picker->addAction([&](const auto &) { ++changes; }, ControlEvent::ValueChanged);
    f.advance();
    const auto button = std::dynamic_pointer_cast<Button>(picker->contentView());
    require(button && button->configuration()->title == "Lemon", "A menu shows the first option");
    picker->setSelectedIndex(2);
    require(button->configuration()->title == "Vanilla" && changes == 0, "And the one set by code");
    picker->setSelectedIndex(9);
    require(!picker->selectedIndex(), "There is no such option");
    picker->setPickerStyle(PickerStyle::Segmented);
    picker->setSelectedIndex(1);
    f.advance();
    const auto segments = std::dynamic_pointer_cast<SegmentedControl>(picker->contentView());
    require(segments && segments->selectedSegmentIndex() == 1u, "Another style keeps the selection");
    const auto frames = segments->segmentFrames();
    f.tap({20 + frames[2].origin.x + frames[2].size.width / 2, 122});
    f.advance(1);
    require(picker->selectedIndex() == 2u && changes == 1, "A tap changes it and tells so");
    picker->setPickerStyle(PickerStyle::Wheel);
    const auto wheel = std::dynamic_pointer_cast<PickerView>(picker->contentView());
    require(wheel && wheel->selectedRowInComponent(0) == 2, "A wheel turns to it");
    picker->setOptions({{"One"}, {"Two"}});
    require(picker->selectedIndex() == 1u, "Fewer options keep a selection");
}

struct Page final : ViewController {
    std::shared_ptr<Form> form;

    void loadView() override {
        setView(form);
    }
};

void fillsForms() {
    ComponentScene f;
    const auto page = std::make_shared<Page>();
    std::vector<std::string> events;
    const auto say = [&](std::string what) {
        return [&events, what](size_t index) { events.push_back(what + std::to_string(index)); };
    };
    std::vector<FormSection> sections{
        {"First",
         {FormRow::toggle("Sound", true, [&](bool on) { events.push_back(on ? "on" : "off"); }),
          FormRow::labeled("Version", "26.2"),
          FormRow::button("Send", [&] { events.push_back("send"); }),
          FormRow::navigationPicker("Flavor", flavors, 0, say("navigation"))},
         "Below"},
        {"Second", FormRow::inlinePicker(flavors, 1, say("inline")), ""}
    };
    const auto early = Form::create(sections);
    f.root->view()->addSubview(early);
    f.advance();
    require(near(early->bounds().size.width, 0), "A form may be laid out before it has room");
    early->removeFromSuperview();
    page->form = Form::create(sections);
    const auto navigation = std::make_shared<NavigationController>();
    navigation->setViewControllers({page}, false);
    f.window->setRootViewController(navigation);
    f.advance();
    const auto &form = page->form;
    const auto cell = [&](size_t section, size_t row) { return form->cellForRowAtIndexPath({section, row}); };
    require(form->numberOfSections() == 2 && cell(0, 0) && cell(1, 2), "Every row has its cell");
    require(near(cell(0, 0)->bounds().size.height, cell(0, 2)->bounds().size.height), "Of one same height");
    f.tap(f.centerOf(cell(0, 1)));
    require(events.empty(), "A value does nothing");
    f.tap(f.centerOf(cell(0, 2)));
    require(events == std::vector<std::string>{"send"}, "A button does");
    require(
        cell(1, 1)->accessoryType() == TableViewCellAccessoryType::Checkmark, "The selected option is marked"
    );
    f.tap(f.centerOf(cell(1, 2)));
    f.advance(1);
    require(
        cell(1, 2)->accessoryType() == TableViewCellAccessoryType::Checkmark &&
            cell(1, 1)->accessoryType() == TableViewCellAccessoryType::None,
        "The mark goes to the one that is tapped"
    );
    require(events.back() == "inline2", "Which it tells");
    f.tap(f.centerOf(cell(0, 3)));
    f.advance(1);
    require(navigation->viewControllers().size() == 2, "The options have their own screen");
    const auto options = std::static_pointer_cast<Form>(navigation->topViewController()->view());
    f.tap(f.centerOf(options->cellForRowAtIndexPath({0, 1})));
    f.advance(1);
    require(
        navigation->viewControllers().size() == 1 && events.back() == "navigation1", "Choosing one goes back"
    );
    form->setSections({sections[1]});
    f.advance();
    require(form->numberOfSections() == 1, "Other sections replace them");
}

void opensRows() {
    ComponentScene f;
    std::vector<bool> changes;
    const auto text = [](std::string title) { return FormRow::labeled(std::move(title), "Value"); };
    const auto form = Form::create(
        {{"",
          {text("Above"),
           FormRow::disclosure(
               "Outer",
               {text("First"), FormRow::disclosure("Inner", {text("Deep")}, true), text("Last")},
               false,
               [&](bool expanded) { changes.push_back(expanded); }
           ),
           text("Below")},
          ""}}
    );
    form->setFrame({0, 0, 400, 800});
    f.root->view()->addSubview(form);
    f.advance();
    const auto cell = [&](size_t row) { return form->cellForRowAtIndexPath({0, row}); };
    const auto level = [&](size_t row) { return cell(row)->indentationLevel(); };
    require(form->numberOfRowsInSection(0) == 3 && level(1) == 0, "What is inside shows from the start");
    const double height = cell(1)->bounds().size.height;
    const auto below = cell(2);
    const double y = below->center().y;
    f.tap(f.centerOf(cell(1)));
    f.advance(1);
    require(changes == std::vector<bool>{true}, "It does not tell that it opened");
    require(form->numberOfRowsInSection(0) == 7, "What is inside does not show, with what is open in it");
    require(level(2) == 1 && level(3) == 1 && level(4) == 2 && level(5) == 1, "The rows' levels");
    const auto x = [&](size_t row) {
        const auto content = cell(row)->contentView()->subviews().front();
        return content->convertPointToView({}, form)->x;
    };
    require(near(x(2) - x(0), 20) && near(x(4) - x(0), 40) && near(x(6), x(0)), "Nor are they indented");
    require(
        near(cell(1)->bounds().size.height, height) && near(below->center().y, y + 4 * height),
        "The rows below do not make room"
    );
    f.tap(f.centerOf(cell(3)));
    f.advance(1);
    require(form->numberOfRowsInSection(0) == 6 && changes.size() == 1, "The inner one does not close");
    f.tap(f.centerOf(cell(1)));
    f.advance(1);
    require(form->numberOfRowsInSection(0) == 3 && near(below->center().y, y), "It does not close");
    f.tap(f.centerOf(cell(1)));
    f.tap(f.centerOf(cell(1)));
    f.advance(1);
    require(form->numberOfRowsInSection(0) == 3 && near(below->center().y, y), "It loses its rows");
}

std::shared_ptr<Label> findLabel(const View &view, const std::string &text) {
    for (const auto &subview : view.subviews()) {
        auto label = std::dynamic_pointer_cast<Label>(subview);
        if (label && label->text() == text) {
            return label;
        }
        if ((label = findLabel(*subview, text))) {
            return label;
        }
    }
    return nullptr;
}

// The words that are of the tint's color take that of the views they are in.
void takesTheTint() {
    ComponentScene f;
    std::vector<FormSection> sections{{"", {FormRow::button("Send", [] {})}, ""}};
    const auto form = Form::create(sections);
    form->setFrame({0, 0, 400, 600});
    f.root->view()->addSubview(form);
    f.advance();
    const auto shown = [&] {
        const auto label = findLabel(*form, "Send");
        require(label != nullptr, "The button of the form is not there");
        return label->textColor();
    };
    const auto traits = f.scene->traitCollection();
    const auto is = [&](const Color &color) {
        return shown().resolvedColor(traits) == color.resolvedColor(traits);
    };
    require(is(Color::tintColor()), "Without one of its own it is not the system's");
    f.root->view()->setTintColor(Color::systemPink());
    f.advance(0.5);
    require(is(Color::systemPink()), "A button does not take the tint of its page");
    form->setTintColor(Color::systemGreen());
    f.advance(0.5);
    require(is(Color::systemGreen()), "A button does not take the tint of its form");
}
} // namespace

int main() {
    try {
        takesTheTint();
        opensRows();
        picks();
        fillsForms();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
