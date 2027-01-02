//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Controllers/Presentation/PopoverPresentationController.h"
#include "Morphglass/Views/DatePicker/DatePicker.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/PickerView/PickerView.h"
#include <functional>
#include <iostream>

using namespace morphglass;
using namespace morphglass::testing;
using namespace std::chrono;

namespace {
constexpr auto christmas = local_days(2026y / December / 25) + 9h + 41min;

struct Stage : ComponentScene {
    std::shared_ptr<DatePicker> picker = std::make_shared<DatePicker>();
    int changes = 0;

    explicit Stage(DatePickerMode mode, DatePickerStyle style = DatePickerStyle::Wheels) {
        picker->setMode(mode);
        picker->setPreferredStyle(style);
        picker->setDate(christmas);
        picker->addAction([this](const auto &) { ++changes; }, ControlEvent::ValueChanged);
        root->view()->addSubview(picker);
        const auto size = picker->sizeThatFits({370, 0});
        picker->setFrame({15, 100, 370, size.height});
        advance();
    }

    std::shared_ptr<PickerView> wheels() const {
        return std::dynamic_pointer_cast<PickerView>(picker->subviews()[0]->subviews()[0]);
    }

    std::string title(int component) const {
        const auto view = wheels();
        const auto row = view->viewForRow(view->selectedRowInComponent(component), component);
        return std::dynamic_pointer_cast<Label>(row->subviews()[0])->text();
    }

    // As if the person turned a wheel by some rows.
    void turn(int component, int rows) {
        const auto view = wheels();
        const int row = view->selectedRowInComponent(component) + rows;
        view->selectRow(row, component);
        view->delegate()->didSelectRow(*view, row, component);
        advance(1);
    }
};

void choosesADate() {
    Stage stage(DatePickerMode::Date);
    require(stage.title(0) == "December" && stage.title(1) == "25" && stage.title(2) == "2026", "The wheels");
    stage.turn(0, 1);
    require(stage.picker->date() == local_days(2026y / January / 25) + 9h + 41min, "Months wrap around");
    stage.turn(1, 6);
    stage.turn(0, 1);
    require(stage.picker->date() == local_days(2026y / February / 28) + 9h + 41min, "Days stay in the month");
    require(stage.title(1) == "28" && stage.changes == 3, "And the wheel follows");
    CalendarLocale spanish;
    spanish.dateOrder = CalendarLocale::DateOrder::DayMonthYear;
    stage.picker->setLocale(spanish);
    stage.advance();
    require(stage.title(0) == "28" && stage.title(1) == "February", "The locale orders the wheels");
}

void choosesATime() {
    Stage stage(DatePickerMode::Time);
    require(stage.title(0) == "9" && stage.title(1) == "41" && stage.title(2) == "AM", "The wheels");
    stage.turn(0, 3);
    require(stage.picker->date() == local_days(2026y / December / 25) + 12h + 41min, "Hours reach noon");
    require(stage.title(0) == "12" && stage.title(2) == "PM", "Which changes the half of the day");
    stage.turn(2, -1);
    require(stage.picker->date() == local_days(2026y / December / 25) + 41min, "As its wheel does");
    CalendarLocale military;
    military.uses24HourClock = true;
    stage.picker->setLocale(military);
    stage.advance();
    require(stage.wheels()->numberOfComponents() == 2 && stage.title(0) == "0", "A clock of 24 hours");
    stage.picker->setMinuteInterval(15);
    stage.advance();
    require(stage.title(1) == "30", "Fewer minutes");
}

// No text of a wheel is cut.
void showsWholeTitles() {
    const std::function<void(const View &)> check = [&](const View &view) {
        if (const auto label = dynamic_cast<const Label *>(&view); label && !label->text().empty()) {
            require(
                label->sizeThatFits({1000, 100}).width <= label->bounds().size.width + 0.01,
                "\"" + label->text() + "\" is cut"
            );
        }
        for (const auto &child : view.subviews()) {
            check(*child);
        }
    };
    for (const auto mode : {DatePickerMode::Date, DatePickerMode::Time, DatePickerMode::DateAndTime}) {
        Stage stage(mode);
        for (int step = 0; step < 12; ++step) {
            stage.picker->setDate(christmas + std::chrono::days(31 * step) + 65min * step);
            stage.advance(0.1);
            check(*stage.picker);
        }
    }
}

void staysInRange() {
    Stage stage(DatePickerMode::DateAndTime);
    stage.picker->setMinimumDate(christmas - 1h);
    stage.picker->setMaximumDate(christmas + days(1));
    stage.advance();
    stage.turn(0, 3);
    require(stage.picker->date() == christmas + days(1), "Not after the maximum");
    require(stage.title(0) == "Sat Dec 26" || stage.title(0) == "Today", "The wheel returns");
    stage.turn(0, -1);
    stage.turn(1, -4);
    require(stage.picker->date() == christmas - 1h, "Nor before the minimum");
    stage.picker->setDate(christmas - days(9));
    require(stage.picker->date() == christmas - 1h, "By code too");
}

void countsDown() {
    Stage stage(DatePickerMode::CountDownTimer);
    stage.picker->setCountDownDuration(90min);
    stage.advance();
    require(stage.title(0) == "1" && stage.title(1) == "30", "Hours and minutes");
    stage.turn(0, -1);
    require(stage.picker->countDownDuration() == 30min && stage.changes == 1, "Turning them");
    stage.turn(1, -30);
    require(stage.picker->countDownDuration() == 1min && stage.title(1) == "1", "Never none");
}

void showsACalendar() {
    Stage stage(DatePickerMode::Date, DatePickerStyle::Inline);
    // December 2026 begins on a Tuesday, so the 16th is a Wednesday of the third week.
    const auto calendar = stage.picker->subviews()[0]->subviews()[0];
    const auto size = calendar->bounds().size;
    stage.tap({15 + size.width / 2, 100 + 86 + (size.height - 102) * 2.5 / 5});
    require(stage.picker->date() == local_days(2026y / December / 16) + 9h + 41min, "A tap keeps the time");
    require(stage.changes == 1, "And tells it");
}

void showsTheTimeBelowACalendar() {
    Stage both(DatePickerMode::DateAndTime, DatePickerStyle::Inline);
    const auto parts = both.picker->subviews()[0]->subviews();
    require(parts.size() == 3, "A calendar, the time and its title");
    require(both.centerOf(parts[0]).y < both.centerOf(parts[1]).y, "The time is below");
    const auto pills = parts[1]->subviews();
    require(pills.size() == 1, "Without the date, which the calendar shows");
    require(
        near(
            both.centerOf(pills[0]).x + pills[0]->bounds().size.width / 2,
            both.centerOf(parts[1]).x + parts[1]->bounds().size.width / 2
        ),
        "At the trailing edge"
    );
    both.tap(both.centerOf(pills[0]));
    both.advance(1);
    require(both.root->presentedViewController() != nullptr, "A tap opens the time's wheels");

    Stage time(DatePickerMode::Time, DatePickerStyle::Inline);
    require(time.picker->subviews()[0]->subviews().size() == 1, "A time alone has no calendar");
}

void opensInAPopover() {
    Stage stage(DatePickerMode::DateAndTime, DatePickerStyle::Automatic);
    require(stage.picker->style() == DatePickerStyle::Compact, "Compact by default");
    {
        // Before it is shown it is as large as its own date needs, and its capsule goes with the text.
        const auto sized = [](int hour, double text) {
            const auto picker = std::make_shared<DatePicker>();
            picker->setMode(DatePickerMode::Time);
            picker->setDate(std::chrono::local_days(std::chrono::year(2027) / 1 / 1) + std::chrono::hours(hour));
            picker->setCompactTextSize(text);
            return picker->sizeThatFits({});
        };
        require(sized(7, 17).width < sized(22, 17).width, "It is measured with another date");
        require(sized(22, 13).height < 28 && sized(22, 17).height > 32, "The capsule is not of its text");
    }
    const auto pills = stage.picker->subviews()[0]->subviews();
    require(pills.size() == 2, "The date and the time");
    stage.tap(stage.centerOf(pills[1]));
    stage.advance(1);
    const auto opened = stage.root->presentedViewController();
    require(opened != nullptr, "A tap opens a popover");
    const auto inner = std::dynamic_pointer_cast<DatePicker>(opened->view()->subviews()[0]);
    require(inner->mode() == DatePickerMode::Time && inner->date() == christmas, "With the time's wheels");
    const auto wheels = std::dynamic_pointer_cast<PickerView>(inner->subviews()[0]->subviews()[0]);
    const int row = wheels->selectedRowInComponent(0) + 1;
    wheels->selectRow(row, 0);
    wheels->delegate()->didSelectRow(*wheels, row, 0);
    require(stage.picker->date() == christmas + 1h && stage.changes == 1, "They change the picker");
    stage.tap({380, 780});
    stage.advance(1);
    require(!stage.root->presentedViewController(), "A tap outside closes it");
}

// Away from a Mac a panel without an arrow ends a little before the middle of what opened it.
void opensAPanel() {
    ComponentScene scene({402, 874});
    TraitCollection traits = scene.window->traitCollection();
    traits.userInterfaceIdiom = UserInterfaceIdiom::Phone;
    traits.horizontalSizeClass = UserInterfaceSizeClass::Compact;
    scene.scene->setTraitCollection(traits);
    const auto panel = [&](DatePickerMode mode, lightmorph::Rect frame) {
        const auto picker = std::make_shared<DatePicker>();
        picker->setMode(mode);
        picker->setPreferredStyle(DatePickerStyle::Compact);
        picker->setDate(christmas);
        picker->setFrame(frame);
        scene.root->view()->addSubview(picker);
        scene.advance();
        const auto pill = picker->subviews()[0]->subviews()[0];
        scene.tap(scene.centerOf(pill));
        scene.advance(1);
        const auto opened = scene.root->presentedViewController();
        require(opened != nullptr, "A tap opens it");
        const auto result = opened->popoverPresentationController()->frameOfPresentedViewInContainerView();
        scene.tap({390, 440});
        scene.advance(1);
        require(!scene.root->presentedViewController(), "A tap outside closes it");
        picker->removeFromSuperview();
        return result;
    };
    const auto below = panel(DatePickerMode::Date, {16, 120, 130, 34});
    require(below.size == lightmorph::Size{320, 332}, "The calendar's");
    require(near(below.origin.x, 16) && near(below.origin.y, 143), "Below, and inside the margins");
    const auto above = panel(DatePickerMode::Time, {296, 780, 90, 36});
    require(above.size == lightmorph::Size{232, 204}, "The wheels'");
    require(near(above.origin.y + above.size.height, 792), "Above, where there is more room");
    require(above.origin.x > 16 && above.origin.x + above.size.width < 386, "Beside the middle");
}
} // namespace

int main() {
    try {
        choosesADate();
        choosesATime();
        showsWholeTitles();
        staysInRange();
        countsDown();
        showsACalendar();
        showsTheTimeBelowACalendar();
        opensInAPopover();
        opensAPanel();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
