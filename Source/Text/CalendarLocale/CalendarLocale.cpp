//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Text/CalendarLocale/CalendarLocale.h"
#include "Morphglass/Text/Localization/Localization.h"
#include <ctime>

namespace morphglass {
std::chrono::local_seconds currentCalendarDate() {
    // Not std::chrono::current_zone, which libc++ does not have on every platform.
    const std::time_t now = std::time(nullptr);
    std::tm local{};
#if defined(_WIN32)
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    const CalendarDay day{
        std::chrono::year(local.tm_year + 1900),
        std::chrono::month(static_cast<unsigned>(local.tm_mon + 1)),
        std::chrono::day(static_cast<unsigned>(local.tm_mday))
    };
    return std::chrono::local_days(day) + std::chrono::hours(local.tm_hour) +
           std::chrono::minutes(local.tm_min);
}

CalendarDay currentCalendarDay() {
    return CalendarDay(std::chrono::floor<std::chrono::days>(currentCalendarDate()));
}

CalendarLocale CalendarLocale::current() {
    CalendarLocale locale;
    if (Localization::baseLanguage() != "es") {
        return locale;
    }
    locale.months = {
        "enero",
        "febrero",
        "marzo",
        "abril",
        "mayo",
        "junio",
        "julio",
        "agosto",
        "septiembre",
        "octubre",
        "noviembre",
        "diciembre"
    };
    locale.shortMonths = {"ene", "feb", "mar", "abr", "may", "jun", "jul", "ago", "sep", "oct", "nov", "dic"};
    locale.shortWeekdays = {"dom", "lun", "mar", "mié", "jue", "vie", "sáb"};
    locale.firstWeekday = std::chrono::Monday;
    locale.dateOrder = DateOrder::DayMonthYear;
    locale.uses24HourClock = true;
    locale.am = "a. m.";
    locale.pm = "p. m.";
    locale.today = "Hoy";
    locale.hour = "hora";
    locale.hours = "horas";
    locale.yearSeparator = " de ";
    return locale;
}

std::string CalendarLocale::monthAndYear(std::chrono::year_month month) const {
    return months[static_cast<unsigned>(month.month()) - 1] + yearSeparator +
           std::to_string(static_cast<int>(month.year()));
}

std::string CalendarLocale::mediumDate(CalendarDay day) const {
    const auto &month = shortMonths[static_cast<unsigned>(day.month()) - 1];
    const auto number = std::to_string(static_cast<unsigned>(day.day()));
    const auto year = std::to_string(static_cast<int>(day.year()));
    switch (dateOrder) {
        case DateOrder::DayMonthYear:
            return number + " " + month + " " + year;
        case DateOrder::YearMonthDay:
            return year + " " + month + " " + number;
        case DateOrder::MonthDayYear:
            break;
    }
    return month + " " + number + ", " + year;
}

std::string CalendarLocale::time(int hour, int minute) const {
    const auto minutes = (minute < 10 ? ":0" : ":") + std::to_string(minute);
    if (uses24HourClock) {
        return std::to_string(hour) + minutes;
    }
    return std::to_string((hour + 11) % 12 + 1) + minutes + " " + (hour < 12 ? am : pm);
}
} // namespace morphglass
