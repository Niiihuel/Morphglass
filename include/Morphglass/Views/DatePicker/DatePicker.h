//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Text/CalendarLocale/CalendarLocale.h"
#include "Morphglass/Views/Control/Control.h"
#include <chrono>
#include <memory>
#include <optional>

namespace morphglass {
namespace detail::datePicker {
class Element;
} // namespace detail::datePicker

enum class DatePickerMode { Time, Date, DateAndTime, YearAndMonth, CountDownTimer };

// Automatic is wheels for a count down and for a year and month, and compact for the others.
enum class DatePickerStyle { Automatic, Wheels, Compact, Inline };

// Chooses a date, a time, both or a duration. Its dates are what a clock on the wall shows, without a time
// zone. ControlEvent::ValueChanged tells that the person changed it.
class DatePicker : public Control {
    public:
    using Date = std::chrono::local_seconds;

    // Now where the device is, to the minute.
    DatePicker();

    ~DatePicker() override;

    DatePickerMode mode() const {
        return mode_;
    }

    void setMode(DatePickerMode mode);

    DatePickerStyle preferredStyle() const {
        return preferredStyle_;
    }

    void setPreferredStyle(DatePickerStyle style);

    // The style in use, never Automatic.
    DatePickerStyle style() const;

    Date date() const {
        return date_;
    }

    // Kept within the minimum and maximum dates.
    void setDate(Date date, bool animated = false);

    std::optional<Date> minimumDate() const {
        return minimum_;
    }

    void setMinimumDate(std::optional<Date> date);

    std::optional<Date> maximumDate() const {
        return maximum_;
    }

    void setMaximumDate(std::optional<Date> date);

    // Minutes between the choices of the wheels: a divisor of 60.
    int minuteInterval() const {
        return minuteInterval_;
    }

    void setMinuteInterval(int minutes);

    // The choice of a CountDownTimer, from one minute to under a day.
    std::chrono::minutes countDownDuration() const {
        return countDown_;
    }

    void setCountDownDuration(std::chrono::minutes duration);

    const CalendarLocale &locale() const {
        return locale_;
    }

    void setLocale(CalendarLocale locale);

    // Of what a compact picker shows, whose capsules go along with it. 17 as on a phone, and 13 in the rows
    // of a window.
    double compactTextSize() const {
        return compactTextSize_;
    }

    void setCompactTextSize(double size);

    lightmorph::Size sizeThatFits(lightmorph::Size availableSize) const override;

    // Its parts are.
    bool canBecomeFocused() const override {
        return false;
    }

    protected:
    // Its parts are.
    bool isAccessibilityElementByDefault() const override {
        return false;
    }

    void layoutSubviews() override;

    void didMoveToWindow() override;

    void stateDidChange() override;

    private:
    friend class detail::datePicker::Element;

    void ensureElement();

    // Replaces the element after a change of mode, style, range or language.
    void rebuild();

    Date clamped(Date date) const;

    // A change by the person.
    void change(Date date);

    void changeCountDown(std::chrono::minutes duration);

    DatePickerMode mode_ = DatePickerMode::DateAndTime;
    DatePickerStyle preferredStyle_ = DatePickerStyle::Automatic;
    Date date_;
    std::optional<Date> minimum_;
    std::optional<Date> maximum_;
    double compactTextSize_ = 17;
    int minuteInterval_ = 1;
    std::chrono::minutes countDown_{1};
    CalendarLocale locale_ = CalendarLocale::current();
    bool inPanel_ = false;
    std::shared_ptr<detail::datePicker::Element> element_;
};
} // namespace morphglass
