//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Charts/ChartAxis.h"
#include "Source/Charts/Internal/Moments.h"
#include <optional>
#include <string>
#include <vector>

namespace morphglass::detail {
// How far apart the marks of an axis are.
struct AxisStride {
    double number = 0;
    // So many of a unit instead of a number.
    std::optional<CalendarUnit> unit;
    int count = 1;
};

// What an axis marks when nobody says how much.
inline constexpr int usualSteps = 4;

// Round steps that take the least room from one end to the other, and no more than asked for.
AxisStride
roundStride(double lower, double upper, int desiredCount = usualSteps, std::optional<double> minimum = {});

// The unit whose moments from one end to the other are about as many as asked for.
AxisStride momentStride(double lower, double upper, int desiredCount = usualSteps);

// The multiples of a stride from one end to the other.
std::vector<double> multiples(double lower, double upper, const AxisStride &stride);

// The multiple at an end or beyond it.
double multipleBelow(double value, const AxisStride &stride);

double multipleAbove(double value, const AxisStride &stride);

// The powers of ten from one end to the other, and with zero and the negative ones when it has two sides.
// They are few enough to tell apart.
std::vector<double> decades(double lower, double upper, bool hasSides);

// The power of ten at an end or beyond it.
double decadeBeyond(double value, bool isUpper, bool hasSides);

// A number in the application's language, with the decimals that a step needs.
std::string numberText(double number, double step);

// Months have their year when the axis goes through more than one.
std::string momentText(
    CalendarMoment moment, const AxisStride &stride, const CalendarLocale &locale, bool hasYears = false
);
} // namespace morphglass::detail
