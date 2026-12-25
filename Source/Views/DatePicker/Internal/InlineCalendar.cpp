//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Views/DatePicker/Internal/Element.h"
#include "UiUi/Views/CalendarView/CalendarView.h"

namespace uiui::detail::datePicker {
namespace {
using namespace std::chrono;

class InlineCalendar final : public Element, public CalendarViewDelegate {
    public:
    using Element::Element;

    void install() override {
        const auto owner = picker();
        calendar_ = std::make_shared<CalendarView>();
        calendar_->setLocale(owner->locale());
        const auto day = [](std::optional<local_seconds> date) {
            return date ? std::optional(year_month_day(floor<days>(*date))) : std::nullopt;
        };
        calendar_->setAvailableDays(day(owner->minimumDate()), day(owner->maximumDate()));
        calendar_->setSelectionMode(CalendarSelectionMode::SingleDay);
        calendar_->setDelegate(std::shared_ptr<CalendarViewDelegate>(shared_from_this(), this));
        addSubview(calendar_);
        update(false);
    }

    void update(bool animated) override {
        if (const auto owner = picker()) {
            const year_month_day day(floor<days>(owner->date()));
            calendar_->setSelectedDays({day});
            calendar_->setVisibleMonth(day.year() / day.month(), animated);
        }
    }

    ipr::Size sizeThatFits(ipr::Size size) const override {
        return calendar_->sizeThatFits(size);
    }

    // A date picker always has a date.
    bool canDeselectDay(CalendarView &, CalendarDay) override {
        return false;
    }

    void didSelectDay(CalendarView &, CalendarDay day) override {
        const auto owner = picker();
        if (owner) {
            change(local_days(day) + (owner->date() - floor<days>(owner->date())));
        }
    }

    protected:
    void layoutSubviews() override {
        calendar_->setFrame(bounds());
    }

    private:
    std::shared_ptr<CalendarView> calendar_;
};
} // namespace

std::shared_ptr<Element> makeInlineCalendar(const std::shared_ptr<DatePicker> &picker) {
    auto element = std::make_shared<InlineCalendar>(picker);
    element->install();
    return element;
}
} // namespace uiui::detail::datePicker
