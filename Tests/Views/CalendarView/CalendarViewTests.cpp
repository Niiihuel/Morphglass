//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Views/CalendarView/Internal/MonthView.h"
#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Views/CalendarView/CalendarView.h"
#include <algorithm>
#include "Morphglass/Views/Label/Label.h"
#include <iostream>

using namespace morphglass;
using namespace morphglass::testing;
using namespace std::chrono_literals;
using detail::calendar::DayView;
using detail::calendar::MonthView;

namespace {
constexpr auto december = 2026y / 12;

class Delegate final : public CalendarViewDelegate {
    public:
    std::vector<CalendarDay> selected;
    std::vector<CalendarDay> deselected;
    std::vector<std::chrono::year_month> left;

    bool canSelectDay(CalendarView &, CalendarDay day) override {
        return day.day() != 13d;
    }

    void didSelectDay(CalendarView &, CalendarDay day) override {
        selected.push_back(day);
    }

    void didDeselectDay(CalendarView &, CalendarDay day) override {
        deselected.push_back(day);
    }

    void didChangeVisibleMonth(CalendarView &, std::chrono::year_month previous) override {
        left.push_back(previous);
    }
};

struct Stage : ComponentScene {
    std::shared_ptr<CalendarView> calendar = std::make_shared<CalendarView>();
    std::shared_ptr<Delegate> delegate = std::make_shared<Delegate>();

    Stage() {
        calendar->setVisibleMonth(december);
        calendar->setDelegate(delegate);
        calendar->setSelectionMode(CalendarSelectionMode::SingleDay);
        root->view()->addSubview(calendar);
        calendar->setFrame({15, 100, 371, 328});
        advance();
    }

    std::shared_ptr<DayView> find(const std::shared_ptr<View> &view, CalendarDay day) {
        if (const auto month = std::dynamic_pointer_cast<MonthView>(view)) {
            return month->isHidden() ? nullptr : month->dayView(day);
        }
        for (const auto &child : view->subviews()) {
            if (auto found = find(child, day)) {
                return found;
            }
        }
        return nullptr;
    }

    lightmorph::Point place(CalendarDay day) {
        const auto view = find(calendar, day);
        require(view != nullptr, "The day is loaded");
        return centerOf(view);
    }
};

std::shared_ptr<Label> labelWithText(const std::shared_ptr<View> &view, const std::string &text) {
    if (const auto label = std::dynamic_pointer_cast<Label>(view); label && label->text() == text) {
        return label;
    }
    for (const auto &child : view->subviews()) {
        if (const auto found = labelWithText(child, text)) {
            return found;
        }
    }
    return nullptr;
}

void placesDays() {
    Stage stage;
    // December 2026 begins on a Tuesday.
    const auto first = stage.place(december / 1);
    require(near(first.x, 15 + 371.0 * 2.5 / 7, 1), "The first day's column");
    const auto last = stage.place(december / 31);
    require(near(last.x, 15 + 371.0 * 4.5 / 7, 1) && last.y > first.y, "The last day's");
    CalendarLocale monday;
    monday.firstWeekday = std::chrono::Monday;
    stage.calendar->setLocale(monday);
    stage.advance();
    require(near(stage.place(december / 1).x, 15 + 371.0 * 1.5 / 7, 1), "Weeks begin on the locale's day");
    monday.shortWeekdays = {"dom", "lun", "mar", "mié", "jue", "vie", "sáb"};
    stage.calendar->setLocale(monday);
    stage.advance();
    require(
        labelWithText(stage.calendar, "MIÉ") && labelWithText(stage.calendar, "SÁB"),
        "A letter with an accent is not a capital"
    );
}

void selectsDays() {
    Stage stage;
    stage.tap(stage.place(december / 10));
    require(stage.calendar->selectedDays() == std::vector<CalendarDay>{december / 10}, "A tap selects");
    stage.tap(stage.place(december / 13));
    require(stage.delegate->selected.size() == 1, "The delegate refuses a day");
    stage.tap(stage.place(december / 11));
    require(stage.calendar->selectedDays() == std::vector<CalendarDay>{december / 11}, "One at a time");
    stage.tap(stage.place(december / 11));
    require(
        stage.calendar->selectedDays().empty() && stage.delegate->deselected.size() == 1,
        "Another tap deselects"
    );
    stage.calendar->setSelectionMode(CalendarSelectionMode::MultipleDays);
    for (const auto day : {20, 4, 9}) {
        stage.tap(stage.place(december / day));
    }
    require(
        stage.calendar->selectedDays() == std::vector<CalendarDay>{december / 4, december / 9, december / 20},
        "Several, in order"
    );
}

void changesMonths() {
    Stage stage;
    stage.drag({340, 300}, {60, 300});
    stage.advance(2);
    require(stage.calendar->visibleMonth() == 2027y / 1, "A swipe shows the next month");
    require(near(stage.place(2027y / 1 / 1).x, 15 + 371.0 * 5.5 / 7, 1), "In place");
    stage.drag({60, 300}, {340, 300});
    stage.advance(2);
    require(stage.calendar->visibleMonth() == december, "And back");
    require(stage.delegate->left.size() == 2, "The delegate hears both");
    stage.calendar->setVisibleMonth(2028y / 3, true);
    stage.advance(0.1);
    stage.calendar->setVisibleMonth(2026y / 2, true);
    stage.advance(2);
    require(stage.calendar->visibleMonth() == 2026y / 2, "The last of two changes stays");
    require(near(stage.place(2026y / 2 / 1).x, 15 + 371.0 * 0.5 / 7, 1), "Its first day is a Sunday");
}

// As measured on iOS 26.2.
void titlesMonths() {
    Stage stage;
    const auto shows = [&](std::chrono::year_month month) {
        return labelWithText(stage.calendar, stage.calendar->locale().monthAndYear(month)) != nullptr;
    };
    const auto next = stage.calendar->bounds().size.width + 15 - 22;
    require(shows(december), "The title names the visible month");
    const double day = stage.place(december / 10).x;
    stage.tap({next, 122});
    stage.advance(0.1);
    require(shows(2027y / 1), "A step names its month at once");
    const double moved = day - stage.place(december / 10).x;
    require(moved > 60 && moved < 160, "While the days are on their way");
    stage.send(PointerPhase::Began, {next, 122});
    const double january = stage.place(2027y / 1 / 10).x;
    stage.send(PointerPhase::Ended, {next, 122});
    require(shows(2027y / 2), "And another step, the month after that");
    require(near(stage.place(2027y / 1 / 10).x, january, 5), "Which the days go to from where they are");
    stage.advance(1);
    require(stage.calendar->visibleMonth() == 2027y / 2, "Both are taken");
    stage.send(PointerPhase::Began, {340, 300});
    for (double x = 340; x > 180; x -= 10) {
        stage.send(PointerPhase::Moved, {x, 300});
    }
    require(shows(2027y / 2), "A drag of less than half of the page keeps the title");
    for (double x = 180; x > 100; x -= 10) {
        stage.send(PointerPhase::Moved, {x, 300});
    }
    require(shows(2027y / 3) && stage.calendar->visibleMonth() == 2027y / 2, "Past the half it changes");
}

void staysInRange() {
    Stage stage;
    stage.calendar->setAvailableDays(december / 5, 2027y / 1 / 10);
    stage.advance();
    stage.tap(stage.place(december / 4));
    require(stage.calendar->selectedDays().empty(), "A day out of range is not selectable");
    stage.drag({60, 300}, {340, 300});
    stage.advance(2);
    require(stage.calendar->visibleMonth() == december, "Nothing comes before the first month");
    stage.drag({340, 300}, {60, 300});
    stage.advance(2);
    stage.drag({340, 300}, {60, 300});
    stage.advance(2);
    require(stage.calendar->visibleMonth() == 2027y / 1, "Nor after the last one");
    stage.calendar->setVisibleMonth(2030y / 1);
    require(stage.calendar->visibleMonth() == 2027y / 1, "By code too");
}

void choosesAMonthWithWheels() {
    Stage stage;
    stage.tap({60, 122});
    stage.advance(1);
    require(stage.calendar->showsMonthPicker(), "The title shows the wheels");
    const auto picker = std::dynamic_pointer_cast<PickerView>(stage.calendar->subviews().back());
    require(
        picker && picker->selectedRowInComponent(0) == 11 && picker->selectedRowInComponent(1) == 2025,
        "At the visible month"
    );
    picker->selectRow(4, 0);
    stage.calendar->didSelectRow(*picker, 4, 0);
    require(stage.calendar->visibleMonth() == 2026y / 5, "They change it");
    stage.tap({60, 122});
    stage.advance(1);
    require(!stage.calendar->showsMonthPicker(), "And the title hides them");
}

// Another width in an animation, laid out in it, as a page gets when a sidebar leaves.
void changesSizeInAnAnimation() {
    Stage stage;
    const auto resize = [&](double width) {
        View::animateSpring(0.35, 0, 0, 0, {}, [&] {
            stage.calendar->setFrame({15, 100, width, 328});
            stage.calendar->layoutIfNeeded();
        });
        for (int frame = 0; frame < 30; ++frame) {
            stage.advance();
        }
        stage.advance(1);
        const double column = width / 7;
        require(
            near(stage.place(december / 10).x, 15 + 4.5 * column, 2) &&
                near(stage.place(december / 13).x, 15 + 0.5 * column, 2),
            "The month leaves its place with another width"
        );
    };
    resize(240);
    resize(371);
    // The wheels turn their rows in three dimensions, which an animation does not take.
    stage.tap({60, 122});
    stage.advance(1);
    stage.calendar->setFrame({15, 100, 371, 328});
    View::animateSpring(0.35, 0, 0, 0, {}, [&] {
        stage.calendar->setFrame({15, 100, 240, 328});
        stage.calendar->layoutIfNeeded();
    });
    stage.advance(2);
    require(near(stage.calendar->subviews().back()->bounds().size.width, 240, 1), "The wheels do not follow");
}

// August 2026 has six weeks. A day's number is centered over its decoration, in Apple's places.
void makesRoomForDecorations() {
    Stage stage;
    stage.calendar->setVisibleMonth(2026y / 8);
    stage.calendar->setFrame({16, 100, 361, 460});
    stage.advance();
    const auto number = [&](int day) {
        const auto view = stage.find(stage.calendar, 2026y / 8 / day);
        const auto label = labelWithText(view, std::to_string(day));
        return label->convertPointToView({0, label->bounds().size.height / 2}, stage.window)->y;
    };
    require(near(number(2), 266.667, 1), "Above the room of a decoration");
    require(near(number(9) - number(2), 59.333, 0.5), "In each of the six weeks");
    const double decorated = stage.calendar->sizeThatFits({}).height;
    stage.calendar->setWantsDecorations(false);
    stage.advance();
    require(near(number(2), 275.333, 1), "Or in the middle of the day without them");
    require(stage.calendar->sizeThatFits({}).height < decorated, "Which is less tall");
}
} // namespace

int main() {
    try {
        placesDays();
        makesRoomForDecorations();
        selectsDays();
        changesMonths();
        titlesMonths();
        staysInRange();
        choosesAMonthWithWheels();
        changesSizeInAnAnimation();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
