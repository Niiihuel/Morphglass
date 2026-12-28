//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Charts/Internal/AxisValues.h"
#include "Morphglass/Text/Localization/Localization.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <limits>

namespace morphglass::detail {
namespace {
using namespace std::chrono;

struct Candidate {
    CalendarUnit unit;
    int count;
};

// The steps that people count time with.
constexpr std::array candidates{Candidate{CalendarUnit::Second, 1},  Candidate{CalendarUnit::Second, 5},
                                Candidate{CalendarUnit::Second, 15}, Candidate{CalendarUnit::Second, 30},
                                Candidate{CalendarUnit::Minute, 1},  Candidate{CalendarUnit::Minute, 5},
                                Candidate{CalendarUnit::Minute, 15}, Candidate{CalendarUnit::Minute, 30},
                                Candidate{CalendarUnit::Hour, 1},    Candidate{CalendarUnit::Hour, 3},
                                Candidate{CalendarUnit::Hour, 6},    Candidate{CalendarUnit::Hour, 12},
                                Candidate{CalendarUnit::Day, 1},     Candidate{CalendarUnit::Day, 2},
                                Candidate{CalendarUnit::Week, 1},    Candidate{CalendarUnit::Week, 2},
                                Candidate{CalendarUnit::Month, 1},   Candidate{CalendarUnit::Month, 2},
                                Candidate{CalendarUnit::Month, 3},   Candidate{CalendarUnit::Month, 6},
                                Candidate{CalendarUnit::Year, 1},    Candidate{CalendarUnit::Year, 2},
                                Candidate{CalendarUnit::Year, 5},    Candidate{CalendarUnit::Year, 10},
                                Candidate{CalendarUnit::Year, 20},   Candidate{CalendarUnit::Year, 50},
                                Candidate{CalendarUnit::Year, 100}};

} // namespace

AxisStride roundStride(double lower, double upper, int desiredCount, std::optional<double> minimum) {
    const double span = std::max(upper - lower, std::numeric_limits<double>::min());
    const int most = std::max(desiredCount, 1);
    const int decade = static_cast<int>(std::floor(std::log10(span / most)));
    AxisStride best;
    std::pair<bool, double> cost;
    for (int exponent = decade - 1; exponent <= decade + 2; ++exponent) {
        for (const double multiple : {1.0, 2.0, 2.5, 5.0}) {
            // A quarter of a hundred is round, and a quarter of ten is not.
            if (multiple == 2.5 && exponent < 1) {
                continue;
            }
            const AxisStride stride{.number = multiple * std::pow(10, exponent)};
            const double room = multipleAbove(upper, stride) - multipleBelow(lower, stride);
            const auto count = static_cast<int>(std::lround(room / stride.number));
            if (count < 1 || count > most) {
                continue;
            }
            // The one that leaves the least room over, when it does not leave too few.
            const std::pair next(count * 4 < most * 3, room);
            if (!(best.number > 0) || next.first < cost.first ||
                (next.first == cost.first && next.second < cost.second - span * 1e-9)) {
                best = stride;
                cost = next;
            }
        }
    }
    best.number = std::max(best.number, minimum.value_or(0));
    return best;
}

AxisStride momentStride(double lower, double upper, int desiredCount) {
    const auto from = momentOf(std::ceil(lower));
    const auto to = momentOf(std::floor(upper));
    const int desired = std::max(desiredCount, 1);
    AxisStride best;
    int nearest = std::numeric_limits<int>::max();
    for (const auto &candidate : candidates) {
        const AxisStride stride{.unit = candidate.unit, .count = candidate.count};
        auto next = momentOf(multipleBelow(lower, stride));
        if (stride.unit == CalendarUnit::Month) {
            // Groups of months count from January here, though they are drawn from the first one.
            const auto month = static_cast<unsigned>(year_month_day(floor<days>(next)).month()) - 1;
            next = adding(next, CalendarUnit::Month, -(static_cast<int>(month) % stride.count));
        }
        int count = 0;
        for (; next <= to && count <= desired * 3; next = adding(next, *stride.unit, stride.count)) {
            count += next >= from ? 1 : 0;
        }
        if (std::abs(count - desired) < nearest) {
            nearest = std::abs(count - desired);
            best = stride;
        }
    }
    return best;
}

double multipleBelow(double value, const AxisStride &stride) {
    if (stride.unit) {
        // They count from the unit where the first one is.
        return secondsOf(
            startOf(momentOf(std::floor(value)), *stride.unit, CalendarLocale::current().firstWeekday)
        );
    }
    const double count = value / stride.number;
    return (std::abs(count - std::round(count)) < 1e-9 ? std::round(count) : std::floor(count)) *
           stride.number;
}

double multipleAbove(double value, const AxisStride &stride) {
    const double below = multipleBelow(value, stride);
    if (below >= value - (stride.unit ? 0 : stride.number * 1e-9)) {
        return below;
    }
    return stride.unit ? secondsOf(adding(momentOf(below), *stride.unit, stride.count))
                       : (std::round(below / stride.number) + 1) * stride.number;
}

std::vector<double> multiples(double lower, double upper, const AxisStride &stride) {
    // As many as anyone could tell apart.
    constexpr size_t most = 2000;
    std::vector<double> result;
    if (stride.unit) {
        auto next = momentOf(multipleAbove(lower, stride));
        while (secondsOf(next) <= upper && result.size() < most) {
            result.push_back(secondsOf(next));
            next = adding(next, *stride.unit, std::max(stride.count, 1));
        }
        return result;
    }
    if (!(stride.number > 0)) {
        return result;
    }
    const double first = std::round(multipleAbove(lower, stride) / stride.number);
    for (double index = first; index * stride.number <= upper + stride.number * 1e-9 && result.size() < most;
         ++index) {
        result.push_back(index * stride.number);
    }
    return result;
}

std::vector<double> decades(double lower, double upper, bool hasSides) {
    constexpr int most = 8;
    std::vector<double> result;
    const auto add = [&](double from, double to, double sign) {
        if (!(from > 0) || !(to >= from)) {
            return;
        }
        const int first = static_cast<int>(std::ceil(std::log10(from) - 1e-9));
        const int last = static_cast<int>(std::floor(std::log10(to) + 1e-9));
        const int step = std::max(1, (last - first + most) / most);
        for (int exponent = first; exponent <= last; exponent += step) {
            result.push_back(sign * std::pow(10, exponent));
        }
    };
    if (!hasSides) {
        add(lower, upper, 1);
        return result;
    }
    // Around zero it is even, and ten is the first one that is not.
    add(std::max(10.0, -upper), -lower, -1);
    std::ranges::reverse(result);
    if (lower <= 0 && upper >= 0) {
        result.push_back(0);
    }
    add(std::max(10.0, lower), upper, 1);
    return result;
}

double decadeBeyond(double value, bool isUpper, bool hasSides) {
    if (value == 0 || (!hasSides && value < 0)) {
        return value;
    }
    const double exponent = std::log10(std::abs(value));
    // The end of the negative ones grows downwards.
    const bool grows = isUpper == (value > 0);
    const double power = std::pow(10, grows ? std::ceil(exponent - 1e-9) : std::floor(exponent + 1e-9));
    return hasSides && power < 10 ? (grows ? std::copysign(10, value) : 0) : std::copysign(power, value);
}

std::string numberText(double number, double step) {
    if (number == 0) {
        return "0";
    }
    int decimals = 0;
    for (double part = std::abs(step); decimals < 9 && std::abs(part - std::round(part)) > 1e-6 * part;
         part *= 10) {
        ++decimals;
    }
    std::array<char, 400> buffer{};
    std::snprintf(buffer.data(), buffer.size(), "%.*f", decimals, std::abs(number));
    std::string digits(buffer.data());
    const bool isSpanish = Localization::baseLanguage() == "es";
    std::string fraction;
    if (decimals > 0) {
        const auto whole = digits.size() - static_cast<size_t>(decimals) - 1;
        fraction = (isSpanish ? "," : ".") + digits.substr(whole + 1);
        digits.resize(whole);
    }
    // Spanish leaves numbers of four digits as they are.
    if (digits.size() > (isSpanish ? 4U : 3U)) {
        for (size_t place = digits.size() - 3; place < digits.size() && place > 0;
             place -= std::min<size_t>(place, 3)) {
            digits.insert(place, isSpanish ? "." : ",");
        }
    }
    const bool isZero = std::ranges::all_of(digits + fraction, [](char digit) {
        return digit == '0' || digit == '.' || digit == ',';
    });
    return (number < 0 && !isZero ? "-" : "") + digits + fraction;
}

std::string
momentText(CalendarMoment moment, const AxisStride &stride, const CalendarLocale &locale, bool hasYears) {
    // Narrow, as Unicode's formats of the time have it.
    constexpr auto space = "\u202F";
    const auto day = floor<days>(moment);
    const year_month_day date(day);
    const hh_mm_ss time(moment - day);
    const auto &month = locale.shortMonths[static_cast<unsigned>(date.month()) - 1];
    const auto number = std::to_string(static_cast<unsigned>(date.day()));
    switch (stride.unit.value_or(CalendarUnit::Day)) {
        case CalendarUnit::Second:
        case CalendarUnit::Minute: {
            auto text =
                locale.time(static_cast<int>(time.hours().count()), static_cast<int>(time.minutes().count()));
            if (const auto place = text.find(' '); place != std::string::npos) {
                text.replace(place, 1, space);
            }
            return text;
        }
        case CalendarUnit::Hour: {
            const auto hour = static_cast<int>(time.hours().count());
            return locale.uses24HourClock
                       ? std::to_string(hour)
                       : std::to_string((hour + 11) % 12 + 1) + space + (hour < 12 ? locale.am : locale.pm);
        }
        case CalendarUnit::Day:
        case CalendarUnit::Week:
            return locale.dateOrder == CalendarLocale::DateOrder::DayMonthYear ? number + " " + month
                                                                               : month + " " + number;
        case CalendarUnit::Month:
        case CalendarUnit::Quarter:
            return hasYears ? month + " " + std::to_string(static_cast<int>(date.year())) : month;
        case CalendarUnit::Year:
            return std::to_string(static_cast<int>(date.year()));
    }
    return {};
}
} // namespace morphglass::detail
