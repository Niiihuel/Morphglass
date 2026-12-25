//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Views/CalendarView/Internal/MonthView.h"
#include "Tests/Support/ComponentScene.h"
#include "UiUi/Views/CalendarView/CalendarView.h"
#include <algorithm>
#include <iostream>

using namespace uiui;
using namespace uiui::testing;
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

    ipr::Point place(CalendarDay day) {
        const auto view = find(calendar, day);
        require(view != nullptr, "The day is loaded");
        return centerOf(view);
    }
};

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
} // namespace

int main() {
    try {
        placesDays();
        selectsDays();
        changesMonths();
        staysInRange();
        choosesAMonthWithWheels();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
