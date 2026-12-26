//
//  Created by ktiays on 2026/9/25.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Morphglass/Gestures/GestureRecognizer.h"

namespace morphglass::detail {

class ScrollViewDelayedTouchesBeganGestureRecognizer final : public GestureRecognizer {
    public:
    static constexpr double TouchDelay = 0.15;

    ScrollViewDelayedTouchesBeganGestureRecognizer();

    bool acceptsPointer(const PointerEvent &event) const override;

    protected:
    void pointerEvent(const PointerEvent &event) override;

    void advanceTime(double timestamp) override;

    bool advancesWithTime() const override {
        return true;
    }

    void reset() override;

    private:
    double deadline_ = 0;
};

} // namespace morphglass::detail
