//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "UiUi/Controllers/NavigationController/NavigationController.h"
#include "UiUi/Views/Button/Button.h"
#include "UiUi/Views/Form/Form.h"
#include "UiUi/Views/PickerView/PickerView.h"
#include "UiUi/Views/SegmentedControl/SegmentedControl.h"
#include <iostream>

namespace {
using namespace uiui;
using namespace uiui::testing;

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
} // namespace

int main() {
    try {
        picks();
        fillsForms();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
