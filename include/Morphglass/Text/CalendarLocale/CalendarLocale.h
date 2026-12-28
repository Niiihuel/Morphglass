//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <array>
#include <chrono>
#include <string>

namespace morphglass {
// A day of the Gregorian calendar, without a time zone.
using CalendarDay = std::chrono::year_month_day;

// Now where the device is, to the minute.
std::chrono::local_seconds currentCalendarDate();

CalendarDay currentCalendarDay();

// The words and conventions calendars and date pickers write dates with. They start with those of
// Localization's language, and one made by itself has the United States'.
struct CalendarLocale {
    enum class DateOrder { MonthDayYear, DayMonthYear, YearMonthDay };

    std::array<std::string, 12> months{
        "January",
        "February",
        "March",
        "April",
        "May",
        "June",
        "July",
        "August",
        "September",
        "October",
        "November",
        "December"
    };
    std::array<std::string, 12> shortMonths{
        "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"
    };
    // From Sunday.
    std::array<std::string, 7> shortWeekdays{"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
    std::chrono::weekday firstWeekday = std::chrono::Sunday;
    DateOrder dateOrder = DateOrder::MonthDayYear;
    bool uses24HourClock = false;
    std::string am = "AM";
    std::string pm = "PM";
    std::string today = "Today";
    std::string hour = "hour";
    std::string hours = "hours";
    std::string minutes = "min";
    // Between a month and its year.
    std::string yearSeparator = " ";

    // Those of Localization's language, or the United States' when the library does not have them.
    static CalendarLocale current();

    // "December 2026"
    std::string monthAndYear(std::chrono::year_month month) const;

    // "Dec 25, 2026", in the locale's order.
    std::string mediumDate(CalendarDay day) const;

    // "9:41 AM"
    std::string time(int hour, int minute) const;

    bool operator==(const CalendarLocale &) const = default;
};
} // namespace morphglass
