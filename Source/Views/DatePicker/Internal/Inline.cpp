//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Views/DatePicker/Internal/Element.h"
#include "Morphglass/Text/Localization/Localization.h"
#include "Morphglass/Views/CalendarView/CalendarView.h"
#include "Morphglass/Views/Label/Label.h"
#include <algorithm>

namespace morphglass::detail::datePicker {
namespace {
using namespace std::chrono;

constexpr double margin = 8;
// The calendar's margin at the bottom is smaller in a date picker.
constexpr double calendarOverhang = 6;
// Of a time below a calendar, from the bottom, and of one alone.
constexpr double timeRow = 200.0 / 3;
constexpr double timeRowBottom = 104.0 / 3;
constexpr double timeHeight = 114;

class Inline final : public Element, public CalendarViewDelegate {
    public:
    using Element::Element;

    void install() override {
        const auto owner = picker();
        if (owner->mode() != DatePickerMode::Time) {
            calendar_ = std::make_shared<CalendarView>();
            if (isInPanel(*owner)) {
                setInPanel(*calendar_);
                overhang_ = 0;
            }
            calendar_->setLocale(owner->locale());
            const auto day = [](std::optional<local_seconds> date) {
                return date ? std::optional(year_month_day(floor<days>(*date))) : std::nullopt;
            };
            calendar_->setAvailableDays(day(owner->minimumDate()), day(owner->maximumDate()));
            calendar_->setSelectionMode(CalendarSelectionMode::SingleDay);
            calendar_->setWantsDecorations(false);
            calendar_->setDelegate(std::shared_ptr<CalendarViewDelegate>(shared_from_this(), this));
            addSubview(calendar_);
        }
        if (owner->mode() != DatePickerMode::Date) {
            time_ = makeCompact(owner, true);
            addSubview(time_);
        }
        if (calendar_ && time_) {
            title_ = std::make_shared<Label>();
            title_->setText(Localization::text("Time"));
            title_->setFont(Font::systemFont(17, FontWeight::Semibold));
            addSubview(title_);
        }
        update(false);
    }

    void update(bool animated) override {
        const auto owner = picker();
        if (owner && calendar_) {
            const year_month_day day(floor<days>(owner->date()));
            calendar_->setSelectedDays({day});
            calendar_->setVisibleMonth(day.year() / day.month(), animated);
        }
        if (time_) {
            time_->update(animated);
        }
    }

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override {
        if (!calendar_) {
            return {std::max(size.width, time_->sizeThatFits(size).width + 2 * margin), timeHeight};
        }
        auto result = calendar_->sizeThatFits(size);
        result.height += (time_ ? timeRow : 0) - overhang_;
        return result;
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
        const auto size = bounds().size;
        if (calendar_) {
            calendar_->setFrame({0, 0, size.width, size.height + overhang_ - (time_ ? timeRow : 0)});
        }
        if (!time_) {
            return;
        }
        const double height = time_->sizeThatFits(size).height;
        const double top = calendar_ ? size.height - timeRowBottom - height : (size.height - height) / 2;
        const lightmorph::Rect row{margin, top, std::max(0.0, size.width - 2 * margin), height};
        time_->setFrame(row);
        if (title_) {
            title_->setFrame(row);
        }
    }

    private:
    std::shared_ptr<CalendarView> calendar_;
    std::shared_ptr<Label> title_;
    std::shared_ptr<Element> time_;
    double overhang_ = calendarOverhang;
};
} // namespace

std::shared_ptr<Element> makeInline(const std::shared_ptr<DatePicker> &picker) {
    auto element = std::make_shared<Inline>(picker);
    element->install();
    return element;
}
} // namespace morphglass::detail::datePicker
