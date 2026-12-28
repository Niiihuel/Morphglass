//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Charts/Internal/PositionScale.h"
#include "Source/Charts/Internal/Moments.h"
#include <algorithm>
#include <cmath>

namespace morphglass::detail {
std::optional<double> amount(const Plottable &value) {
    if (const auto *number = value.number()) {
        return *number;
    }
    if (const auto *moment = value.moment()) {
        return secondsOf(*moment);
    }
    return std::nullopt;
}

PositionScale PositionScale::categories(std::vector<std::string> names) {
    PositionScale scale;
    scale.isCategorical_ = true;
    scale.type_ = ChartScale::Type::Category;
    scale.names_ = std::move(names);
    return scale;
}

PositionScale PositionScale::continuous(
    double lower, double upper, ChartScale::Type type, double parameter, bool areMoments
) {
    PositionScale scale;
    scale.lower_ = lower;
    scale.upper_ = upper;
    scale.type_ = type;
    scale.parameter_ = parameter;
    scale.areMoments_ = areMoments;
    return scale;
}

double PositionScale::transformed(double value) const {
    const double sign = value < 0 ? -1 : 1;
    switch (type_) {
        case ChartScale::Type::SquareRoot:
            return sign * std::sqrt(std::abs(value));
        case ChartScale::Type::Power:
            return sign * std::pow(std::abs(value), parameter_);
        case ChartScale::Type::Logarithmic:
            return std::log(std::max(value, 1e-300));
        case ChartScale::Type::SymmetricLogarithmic:
            return sign * std::log1p(std::abs(value) * parameter_);
        default:
            return value;
    }
}

double PositionScale::restored(double value) const {
    const double sign = value < 0 ? -1 : 1;
    switch (type_) {
        case ChartScale::Type::SquareRoot:
            return sign * value * value;
        case ChartScale::Type::Power:
            return sign * std::pow(std::abs(value), 1 / parameter_);
        case ChartScale::Type::Logarithmic:
            return std::exp(value);
        case ChartScale::Type::SymmetricLogarithmic:
            return sign * std::expm1(std::abs(value)) / parameter_;
        default:
            return value;
    }
}

double PositionScale::step() const {
    return names_.empty() ? end_ - start_ : (end_ - start_) / static_cast<double>(names_.size());
}

double PositionScale::position(double amount) const {
    const double from = transformed(lower_);
    const double to = transformed(upper_);
    // A domain of one value has it in the middle.
    const double part = from == to ? 0.5 : (transformed(amount) - from) / (to - from);
    return start_ + (end_ - start_) * part;
}

std::optional<double> PositionScale::position(const Plottable &value) const {
    if (isCategorical_) {
        const auto place = range(value);
        return place ? std::optional((place->first + place->second) / 2) : std::nullopt;
    }
    const auto number = amount(value);
    return number ? std::optional(position(*number)) : std::nullopt;
}

std::optional<std::pair<double, double>> PositionScale::range(const Plottable &value) const {
    if (!isCategorical_) {
        const auto place = position(value);
        return place ? std::optional(std::pair(*place, *place)) : std::nullopt;
    }
    const auto *name = value.category();
    const auto found = name ? std::ranges::find(names_, *name) : names_.end();
    if (found == names_.end()) {
        return std::nullopt;
    }
    const double first = start_ + step() * static_cast<double>(found - names_.begin());
    return std::pair(first, first + step());
}

Plottable PositionScale::value(double position) const {
    if (start_ == end_) {
        return {};
    }
    const double part = std::clamp((position - start_) / (end_ - start_), 0.0, 1.0);
    if (isCategorical_) {
        const auto count = names_.size();
        const auto index = std::min(static_cast<size_t>(part * static_cast<double>(count)), count - 1);
        return count > 0 ? Plottable(names_[index]) : Plottable();
    }
    const double from = transformed(lower_);
    const double number = restored(from + (transformed(upper_) - from) * part);
    return areMoments_ ? Plottable(momentOf(number)) : Plottable(number);
}

std::vector<Plottable> PositionScale::domain() const {
    if (isCategorical_) {
        return {names_.begin(), names_.end()};
    }
    return areMoments_ ? std::vector<Plottable>{momentOf(lower_), momentOf(upper_)}
                       : std::vector<Plottable>{lower_, upper_};
}
} // namespace morphglass::detail
