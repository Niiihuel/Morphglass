//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Views/DatePicker/Internal/Element.h"
#include "Source/Views/PickerView/Internal/PickerWheel.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/PickerView/PickerView.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace morphglass::detail::datePicker {
namespace {
using namespace std::chrono;

// `Hour` wraps around the whole day, so it carries `Period` along.
enum class Column { Month, MonthDay, Year, Day, Hour, Minute, Period, CountDownHours, CountDownMinutes };

constexpr double panelRowHeight = 32;
constexpr double countDownWidth = 80;
constexpr double unitSpacing = 104.0 / 3;
constexpr double dayMargin = 22.0 / 3;
// A wheel that wraps around repeats its values, and returns to the middle while no one sees it.
constexpr int repeats = 200;
constexpr local_days firstDay{1900y / January / 1};
constexpr local_days lastDay{2199y / December / 31};
constexpr int firstYear = 1;
constexpr int lastYear = 9999;

int remainder(int value, int count) {
    return ((value % count) + count) % count;
}

// A value in its column. Numbers are flush right inside the room of two digits.
class ValueView final : public PickerRowView {
    public:
    static std::shared_ptr<ValueView> create() {
        auto view = std::make_shared<ValueView>();
        view->addSubview(view->label_);
        return view;
    }

    void show(Column column, const std::string &text, const Color &color) {
        column_ = column;
        label_->setText(text);
        label_->setTextColor(color);
        setNeedsLayout();
    }

    void setMagnified(bool magnified) override {
        numberWidth_ = magnified ? 29 : 76.0 / 3;
        label_->setFont(Font::systemFont(magnified ? 23.5 : 21));
        setNeedsLayout();
    }

    protected:
    void layoutSubviews() override {
        const auto size = bounds().size;
        const double width = std::min(size.width, label_->sizeThatFits(size).width);
        const bool rtl = effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
        double x = (size.width - width) / 2;
        switch (column_) {
            case Column::Month:
                x = rtl ? size.width - width : 0;
                break;
            case Column::Day:
                x = rtl ? dayMargin : size.width - dayMargin - width;
                break;
            case Column::MonthDay:
            case Column::Hour:
            case Column::CountDownHours:
                x = rtl ? size.width - width : numberWidth_ - width;
                break;
            case Column::Minute:
                x = rtl ? (size.width + numberWidth_) / 2 - width
                        : std::ceil((size.width - numberWidth_) / 2);
                break;
            case Column::CountDownMinutes:
                x = rtl ? size.width - width : 0;
                break;
            default:
                break;
        }
        label_->setFrame({std::max(0.0, x), 0, width, size.height});
    }

    private:
    std::shared_ptr<Label> label_ = std::make_shared<Label>();
    Column column_ = Column::Month;
    double numberWidth_ = 0;
};

class Wheels final : public Element, public PickerViewDataSource, public PickerViewDelegate {
    public:
    using Element::Element;

    void install() override {
        const auto owner = picker();
        const auto &locale = owner->locale();
        interval_ = owner->minuteInterval();
        const auto addTime = [&] {
            columns_.insert(columns_.end(), {Column::Hour, Column::Minute});
            if (!locale.uses24HourClock) {
                columns_.push_back(Column::Period);
            }
        };
        switch (owner->mode()) {
            case DatePickerMode::Time:
                addTime();
                break;
            case DatePickerMode::Date:
                switch (locale.dateOrder) {
                    case CalendarLocale::DateOrder::MonthDayYear:
                        columns_ = {Column::Month, Column::MonthDay, Column::Year};
                        break;
                    case CalendarLocale::DateOrder::DayMonthYear:
                        columns_ = {Column::MonthDay, Column::Month, Column::Year};
                        break;
                    case CalendarLocale::DateOrder::YearMonthDay:
                        columns_ = {Column::Year, Column::Month, Column::MonthDay};
                        break;
                }
                break;
            case DatePickerMode::DateAndTime:
                columns_ = {Column::Day};
                addTime();
                break;
            case DatePickerMode::YearAndMonth:
                columns_ = {Column::Month, Column::Year};
                break;
            case DatePickerMode::CountDownTimer:
                columns_ = {Column::CountDownHours, Column::CountDownMinutes};
                break;
        }
        const auto self = shared_from_this();
        view_ = std::make_shared<PickerView>();
        addSubview(view_);
        view_->setDataSource(std::shared_ptr<PickerViewDataSource>(self, this));
        view_->setDelegate(std::shared_ptr<PickerViewDelegate>(self, this));
        if (owner->mode() == DatePickerMode::CountDownTimer) {
            for (const auto &text : {locale.hours, locale.minutes}) {
                auto label = std::make_shared<Label>();
                label->setFont(Font::systemFont(17, FontWeight::Semibold));
                label->setText(text);
                addSubview(label);
                units_.push_back(std::move(label));
            }
        }
        update(false);
    }

    void update(bool animated) override {
        const auto owner = picker();
        if (!owner) {
            return;
        }
        for (size_t index = 0; index < columns_.size(); ++index) {
            show(static_cast<int>(index), valueOf(columns_[index], *owner), animated);
        }
        updateUnits();
    }

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override {
        return view_->sizeThatFits(size);
    }

    int numberOfComponents(PickerView &) override {
        return static_cast<int>(columns_.size());
    }

    int numberOfRowsInComponent(PickerView &, int component) override {
        const auto column = columns_[static_cast<size_t>(component)];
        return valueCount(column) * (wraps(column) ? repeats : 1);
    }

    std::optional<double> rowHeightForComponent(PickerView &, int) override {
        const auto owner = picker();
        return owner && isInPanel(*owner) ? std::optional(panelRowHeight) : std::nullopt;
    }

    std::optional<double> widthForComponent(PickerView &, int component) override {
        const bool withDay = columns_.front() == Column::Day;
        switch (columns_[static_cast<size_t>(component)]) {
            case Column::Month:
                return 133;
            case Column::Year:
                return 75;
            case Column::Day:
                return 135;
            case Column::MonthDay:
                return 49;
            case Column::Hour:
                return withDay ? 45 : 55;
            case Column::Minute:
                return 50;
            case Column::Period:
                return withDay ? 51 : 65;
            case Column::CountDownHours:
            case Column::CountDownMinutes:
                return countDownWidth;
        }
        return std::nullopt;
    }

    std::shared_ptr<View>
    viewForRow(PickerView &, int row, int component, const std::shared_ptr<View> &reusableView) override {
        auto view = std::dynamic_pointer_cast<ValueView>(reusableView);
        if (!view) {
            view = ValueView::create();
        }
        if (const auto owner = picker()) {
            const auto column = columns_[static_cast<size_t>(component)];
            const int value = remainder(row, valueCount(column));
            view->show(
                column,
                title(column, value, owner->locale()),
                isAvailable(column, value, *owner) ? Color::label() : Color::tertiaryLabel()
            );
        }
        return view;
    }

    void didSelectRow(PickerView &, int, int component) override {
        const auto owner = picker();
        if (!owner) {
            return;
        }
        const auto lifetime = shared_from_this();
        if (owner->mode() == DatePickerMode::CountDownTimer) {
            const auto duration = hours(selected(Column::CountDownHours)) +
                                  minutes(selected(Column::CountDownMinutes) * interval_);
            // Not zero: the minutes move on to the first choice.
            changeCountDown(duration.count() > 0 ? duration_cast<minutes>(duration) : minutes(interval_));
            update(true);
            return;
        }
        const auto date = owner->date();
        const auto day = floor<days>(date);
        auto time = date - day;
        auto chosen = year_month_day(day);
        if (has(Column::Day)) {
            chosen = year_month_day(firstDay + days(selected(Column::Day)));
        }
        if (has(Column::Year)) {
            const auto wanted = year(selected(Column::Year) + firstYear) /
                                month(static_cast<unsigned>(selected(Column::Month) + 1));
            const auto number = has(Column::MonthDay)
                                    ? std::chrono::day(static_cast<unsigned>(selected(Column::MonthDay) + 1))
                                    : chosen.day();
            // February 30 becomes its last day.
            chosen = wanted / std::min(number, (wanted / last).day());
        }
        if (has(Column::Hour)) {
            int hour = selected(Column::Hour);
            if (columns_[static_cast<size_t>(component)] == Column::Period) {
                hour = hour % 12 + 12 * selected(Column::Period);
            }
            time = hours(hour) + minutes(selected(Column::Minute) * interval_);
        }
        const bool changesMonth = has(Column::MonthDay) && component != indexOf(Column::MonthDay);
        change(local_days(chosen) + time);
        update(true);
        if (changesMonth) {
            // Its last days may come or go.
            view_->reloadComponent(indexOf(Column::MonthDay));
        }
    }

    protected:
    void layoutSubviews() override {
        const auto size = bounds().size;
        // A panel is smaller than the wheels want to be.
        const auto owner = picker();
        const auto wheels = owner && isInPanel(*owner) ? size : view_->sizeThatFits(size);
        const double width = std::max(wheels.width, size.width);
        view_->setFrame({(size.width - width) / 2, (size.height - wheels.height) / 2, width, wheels.height});
        for (size_t index = 0; index < units_.size(); ++index) {
            const auto label = units_[index]->sizeThatFits(size);
            // After the wheel's number.
            const double column = size.width / 2 + (index == 0 ? -countDownWidth - 2.5 : 2.5);
            units_[index]->setFrame(
                {column + unitSpacing,
                 std::round((size.height - label.height) / 2) + 1,
                 label.width,
                 label.height}
            );
        }
    }

    private:
    static bool wraps(Column column) {
        return column == Column::Month || column == Column::MonthDay || column == Column::Hour ||
               column == Column::Minute || column == Column::CountDownMinutes;
    }

    int valueCount(Column column) const {
        switch (column) {
            case Column::Month:
                return 12;
            case Column::MonthDay:
                return 31;
            case Column::Year:
                return lastYear - firstYear + 1;
            case Column::Day:
                return static_cast<int>((lastDay - firstDay).count()) + 1;
            case Column::Hour:
            case Column::CountDownHours:
                return 24;
            case Column::Minute:
            case Column::CountDownMinutes:
                return 60 / interval_;
            case Column::Period:
                return 2;
        }
        return 0;
    }

    int valueOf(Column column, const DatePicker &owner) const {
        const auto day = floor<days>(owner.date());
        const year_month_day date(day);
        const hh_mm_ss time(owner.date() - day);
        switch (column) {
            case Column::Month:
                return static_cast<int>(static_cast<unsigned>(date.month())) - 1;
            case Column::MonthDay:
                return static_cast<int>(static_cast<unsigned>(date.day())) - 1;
            case Column::Year:
                return static_cast<int>(date.year()) - firstYear;
            case Column::Day:
                return static_cast<int>((std::clamp(day, firstDay, lastDay) - firstDay).count());
            case Column::Hour:
                return static_cast<int>(time.hours().count());
            case Column::Minute:
                return static_cast<int>(time.minutes().count()) / interval_;
            case Column::Period:
                return time.hours().count() < 12 ? 0 : 1;
            case Column::CountDownHours:
                return static_cast<int>(owner.countDownDuration().count() / 60);
            case Column::CountDownMinutes:
                return static_cast<int>(owner.countDownDuration().count() % 60) / interval_;
        }
        return 0;
    }

    std::string title(Column column, int value, const CalendarLocale &locale) const {
        switch (column) {
            case Column::Month:
                return locale.months[static_cast<size_t>(value)];
            case Column::MonthDay:
                return std::to_string(value + 1);
            case Column::Year:
                return std::to_string(value + firstYear);
            case Column::Day: {
                const auto day = firstDay + days(value);
                const year_month_day date(day);
                if (date == currentCalendarDay()) {
                    return locale.today;
                }
                const auto &month = locale.shortMonths[static_cast<unsigned>(date.month()) - 1];
                const auto number = std::to_string(static_cast<unsigned>(date.day()));
                const bool dayFirst = locale.dateOrder == CalendarLocale::DateOrder::DayMonthYear;
                return locale.shortWeekdays[weekday(day).c_encoding()] + " " +
                       (dayFirst ? number + " " + month : month + " " + number);
            }
            case Column::Hour:
                return std::to_string(locale.uses24HourClock ? value : (value + 11) % 12 + 1);
            case Column::Minute:
                return (value * interval_ < 10 ? "0" : "") + std::to_string(value * interval_);
            case Column::Period:
                return value == 0 ? locale.am : locale.pm;
            case Column::CountDownHours:
                return std::to_string(value);
            case Column::CountDownMinutes:
                return std::to_string(value * interval_);
        }
        return {};
    }

    int indexOf(Column column) const {
        return static_cast<int>(std::ranges::find(columns_, column) - columns_.begin());
    }

    bool has(Column column) const {
        return std::ranges::find(columns_, column) != columns_.end();
    }

    int selected(Column column) const {
        return remainder(std::max(0, view_->selectedRowInComponent(indexOf(column))), valueCount(column));
    }

    // Selects the closest row with the value.
    void show(int component, int value, bool animated) {
        const auto column = columns_[static_cast<size_t>(component)];
        const int count = valueCount(column);
        const int current = view_->selectedRowInComponent(component);
        int row = value;
        if (wraps(column)) {
            const int middle = count * (repeats / 2);
            if (animated && std::abs(current - middle) < count * repeats / 4) {
                row = current - remainder(current, count) + value;
                if (row - current > count / 2) {
                    row -= count;
                } else if (current - row > count / 2) {
                    row += count;
                }
            } else {
                row = middle + value;
                animated = false;
            }
        }
        if (column == Column::Hour && remainder(row - current, 12) == 0) {
            // The same number of the clock, before or after noon.
            animated = false;
        }
        if (row != current) {
            view_->selectRow(row, component, animated);
        }
    }

    // Whether the value, with the others as they are, gives a date in the picker's range.
    bool isAvailable(Column column, int value, const DatePicker &owner) const {
        if (owner.mode() == DatePickerMode::CountDownTimer) {
            return true;
        }
        const auto day = floor<days>(owner.date());
        const year_month_day date(day);
        local_seconds first = day;
        local_seconds end = day + days(1);
        switch (column) {
            case Column::Year:
                first = local_days(year(value + firstYear) / January / 1);
                end = local_days(year(value + firstYear + 1) / January / 1);
                break;
            case Column::Month: {
                const auto month = date.year() / std::chrono::month(static_cast<unsigned>(value + 1));
                first = local_days(month / 1);
                end = local_days((month + months(1)) / 1);
                break;
            }
            case Column::MonthDay: {
                const auto wanted =
                    date.year() / date.month() / std::chrono::day(static_cast<unsigned>(value + 1));
                if (!wanted.ok()) {
                    return false;
                }
                first = local_days(wanted);
                end = first + days(1);
                break;
            }
            case Column::Day:
                first = firstDay + days(value);
                end = first + days(1);
                break;
            case Column::Hour:
                first = day + hours(value);
                end = first + hours(1);
                break;
            case Column::Minute:
                first = floor<hours>(owner.date()) + minutes(value * interval_);
                end = first + minutes(1);
                break;
            case Column::Period:
                first = day + hours(12 * value);
                end = first + hours(12);
                break;
            case Column::CountDownHours:
            case Column::CountDownMinutes:
                return true;
        }
        return (!owner.minimumDate() || end > *owner.minimumDate()) &&
               (!owner.maximumDate() || first <= *owner.maximumDate());
    }

    void updateUnits() {
        const auto owner = picker();
        if (!units_.empty() && owner) {
            const auto &locale = owner->locale();
            units_[0]->setText(owner->countDownDuration() / hours(1) == 1 ? locale.hour : locale.hours);
            setNeedsLayout();
        }
    }

    std::shared_ptr<PickerView> view_;
    std::vector<std::shared_ptr<Label>> units_;
    std::vector<Column> columns_;
    int interval_ = 1;
};
} // namespace

std::shared_ptr<Element> makeWheels(const std::shared_ptr<DatePicker> &picker) {
    auto element = std::make_shared<Wheels>(picker);
    element->install();
    return element;
}
} // namespace morphglass::detail::datePicker
