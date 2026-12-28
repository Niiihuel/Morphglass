//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Charts/PlottableValue.h"
#include <algorithm>
#include <cmath>

namespace morphglass::detail {
// The start of the unit a moment is in. A week starts on the locale's first day.
CalendarMoment startOf(CalendarMoment moment, CalendarUnit unit, std::chrono::weekday firstWeekday);

// So many units later. Months that are shorter end on their last day.
CalendarMoment adding(CalendarMoment moment, CalendarUnit unit, int count);

// How long a unit is, about.
double secondsIn(CalendarUnit unit);

inline double secondsOf(CalendarMoment moment) {
    return static_cast<double>(moment.time_since_epoch().count());
}

inline CalendarMoment momentOf(double seconds) {
    return CalendarMoment(std::chrono::seconds(static_cast<long long>(std::llround(seconds))));
}
} // namespace morphglass::detail
