//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "UiUi/Views/CalendarView/CalendarView.h"
#include "UiUi/Views/Control/Control.h"

namespace uiui::detail::calendar {
constexpr int columns = 7;
constexpr int rows = 6;

// A day's number in the circle of the selection, with its decoration below.
class DayView final : public Control {
    public:
    struct State {
        std::string number;
        bool today = false;
        bool selected = false;
        bool available = true;
        // Whether a tap does anything.
        bool selectable = false;
    };

    static std::shared_ptr<DayView> create();

    void show(const State &state, const std::optional<CalendarDecoration> &decoration);

    CalendarDay day{};

    protected:
    void layoutSubviews() override;

    void stateDidChange() override;

    private:
    void showDecoration(const std::optional<CalendarDecoration> &decoration);

    State state_;
    std::shared_ptr<View> circle_;
    std::shared_ptr<Label> number_;
    std::shared_ptr<View> decoration_;
    ipr::Size decorationSize_;
};

// The days of a month in weeks.
class MonthView final : public View {
    public:
    static std::shared_ptr<MonthView> create(const std::shared_ptr<CalendarView> &calendar);

    // Hidden without a month.
    void show(std::optional<std::chrono::year_month> month);

    const std::optional<std::chrono::year_month> &month() const {
        return month_;
    }

    void reload();

    std::shared_ptr<DayView> dayView(CalendarDay day) const;

    protected:
    void layoutSubviews() override;

    private:
    std::weak_ptr<CalendarView> calendar_;
    std::optional<std::chrono::year_month> month_;
    std::vector<std::shared_ptr<DayView>> days_;
    // The first day's column.
    int offset_ = 0;
};
} // namespace uiui::detail::calendar
