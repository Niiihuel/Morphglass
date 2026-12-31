//
//  Created by niihuel on 2026/12/31.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <algorithm>
#include <limits>

namespace morphglass::detail {

// When a host makes the next graphics device after one was lost or could not be made. At once the first time;
// later and later while they do not last, for what is drawn may be what resets the graphics card.
class DeviceRecovery {
    public:
    // Longer than the longest wait: a device that lasts this long begins again.
    static constexpr double lastingTime = 60;
    static constexpr double firstDelay = 0.5;
    static constexpr double longestDelay = 30;

    double nextAttempt(double now) {
        if (now - attempt_ > lastingTime) {
            delay_ = 0;
        }
        attempt_ = now + delay_;
        delay_ = std::clamp(delay_ * 2, firstDelay, longestDelay);
        return attempt_;
    }

    private:
    double attempt_ = -std::numeric_limits<double>::infinity();
    double delay_ = 0;
};

} // namespace morphglass::detail
