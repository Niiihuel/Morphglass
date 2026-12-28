//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Text/CalendarLocale/CalendarLocale.h"
#include <chrono>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <variant>

namespace morphglass {
// A moment of the Gregorian calendar, without a time zone.
using CalendarMoment = std::chrono::local_seconds;

enum class CalendarUnit { Second, Minute, Hour, Day, Week, Month, Quarter, Year };

// What a chart can plot: a number, a moment or the name of a category.
class Plottable {
    public:
    // Nothing.
    Plottable() = default;

    template <typename Number>
        requires(std::is_arithmetic_v<Number> && !std::is_same_v<Number, bool>)
    Plottable(Number number) : value_(static_cast<double>(number)), isWhole_(std::is_integral_v<Number>) {}

    Plottable(CalendarMoment moment) : value_(moment) {}

    Plottable(CalendarDay day) : value_(CalendarMoment(std::chrono::local_days(day))) {}

    Plottable(std::string category) : value_(std::move(category)) {}

    Plottable(std::string_view category) : value_(std::string(category)) {}

    Plottable(const char *category) : value_(std::string(category)) {}

    explicit operator bool() const {
        return !std::holds_alternative<std::monostate>(value_);
    }

    // Null when it is something else.
    const double *number() const {
        return std::get_if<double>(&value_);
    }

    // It counts things: an axis with only values of these marks no halves.
    bool isWhole() const {
        return isWhole_;
    }

    const CalendarMoment *moment() const {
        return std::get_if<CalendarMoment>(&value_);
    }

    const std::string *category() const {
        return std::get_if<std::string>(&value_);
    }

    bool operator==(const Plottable &other) const {
        return value_ == other.value_;
    }

    private:
    std::variant<std::monostate, double, CalendarMoment, std::string> value_;
    bool isWhole_ = false;
};

// A value with the name of what it measures: {"Month", "Jan"}, {"Amount", 34}.
struct PlottableValue {
    std::string label;
    Plottable value;
    // A moment stands for the whole hour, day or month it is in, and a bar takes all of its width.
    std::optional<CalendarUnit> unit;

    explicit operator bool() const {
        return static_cast<bool>(value);
    }

    bool operator==(const PlottableValue &) const = default;
};
} // namespace morphglass
