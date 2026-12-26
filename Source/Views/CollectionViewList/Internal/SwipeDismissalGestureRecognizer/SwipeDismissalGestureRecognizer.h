//
//  Created by ktiays on 2026/12/5.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Morphglass/Gestures/GestureRecognizer.h"

namespace morphglass::detail::list {
class SwipeDismissalGestureRecognizer final : public GestureRecognizer {
    public:
    using ShouldDismiss = std::function<bool(lightmorph::Point, bool touchUp)>;

    explicit SwipeDismissalGestureRecognizer(ShouldDismiss shouldDismiss);

    protected:
    void pointerEvent(const PointerEvent &event) override;

    private:
    ShouldDismiss shouldDismiss_;
    lightmorph::Point origin_;
};
} // namespace morphglass::detail::list
