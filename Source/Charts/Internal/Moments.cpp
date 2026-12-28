//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Charts/Internal/Moments.h"

namespace morphglass::detail {
using namespace std::chrono;

namespace {
CalendarMoment addingMonths(CalendarMoment moment, int count) {
    const auto day = floor<days>(moment);
    const year_month_day date(day);
    const auto month = year_month(date.year(), date.month()) + months(count);
    const auto last = year_month_day(month / std::chrono::last).day();
    return local_days(month / std::min(date.day(), last)) + (moment - day);
}
} // namespace

CalendarMoment startOf(CalendarMoment moment, CalendarUnit unit, weekday firstWeekday) {
    const auto day = floor<days>(moment);
    const year_month_day date(day);
    switch (unit) {
        case CalendarUnit::Second:
            return moment;
        case CalendarUnit::Minute:
            return floor<minutes>(moment);
        case CalendarUnit::Hour:
            return floor<hours>(moment);
        case CalendarUnit::Day:
            return day;
        case CalendarUnit::Week:
            return day - (weekday(day) - firstWeekday);
        case CalendarUnit::Month:
            return local_days(date.year() / date.month() / 1);
        case CalendarUnit::Quarter:
            return local_days(date.year() / month((static_cast<unsigned>(date.month()) - 1) / 3 * 3 + 1) / 1);
        case CalendarUnit::Year:
            return local_days(date.year() / January / 1);
    }
    return moment;
}

CalendarMoment adding(CalendarMoment moment, CalendarUnit unit, int count) {
    switch (unit) {
        case CalendarUnit::Second:
            return moment + std::chrono::seconds(count);
        case CalendarUnit::Minute:
            return moment + minutes(count);
        case CalendarUnit::Hour:
            return moment + hours(count);
        case CalendarUnit::Day:
            return moment + days(count);
        case CalendarUnit::Week:
            return moment + weeks(count);
        case CalendarUnit::Month:
            return addingMonths(moment, count);
        case CalendarUnit::Quarter:
            return addingMonths(moment, count * 3);
        case CalendarUnit::Year:
            return addingMonths(moment, count * 12);
    }
    return moment;
}

double secondsIn(CalendarUnit unit) {
    constexpr double day = 86400;
    switch (unit) {
        case CalendarUnit::Second:
            return 1;
        case CalendarUnit::Minute:
            return 60;
        case CalendarUnit::Hour:
            return 3600;
        case CalendarUnit::Day:
            return day;
        case CalendarUnit::Week:
            return 7 * day;
        case CalendarUnit::Month:
            return 365.2425 / 12 * day;
        case CalendarUnit::Quarter:
            return 365.2425 / 4 * day;
        case CalendarUnit::Year:
            return 365.2425 * day;
    }
    return 1;
}
} // namespace morphglass::detail
