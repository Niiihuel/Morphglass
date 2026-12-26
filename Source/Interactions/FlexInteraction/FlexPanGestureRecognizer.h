//
//  Created by ktiays on 2026/9/21.
//  Copyright (c) 2026 ktiays. All rights reserved.
//
#pragma once
#include "Morphglass/Gestures/GestureRecognizer.h"

namespace morphglass::detail {
// Each flex interaction attaches a recognizer to its view's window. Every touch it receives
// re-bases tracking to the touch centroid, and any lift ends it. Touch continuation is supported
// so a menu presented under a held touch begins flexing at the contact.
class FlexPanGestureRecognizer final : public GestureRecognizer {
    public:
    // Does not cancel touches in view or delay touches ended.
    FlexPanGestureRecognizer();

    // The location less the initial location converted into `view`; zero when the initial location does
    // not convert.
    std::optional<lightmorph::Point> translationInView(const std::shared_ptr<View> &view = nullptr) const;

    bool canPrevent(const std::shared_ptr<GestureRecognizer> &) const override;

    bool canBePreventedBy(const std::shared_ptr<GestureRecognizer> &) const override;

    bool canCancel(const std::shared_ptr<GestureRecognizer> &) const override;

    protected:
    // Re-bases the initial location to the centroid of active touches and transitions to Began.
    void touchesBegan(const Touches &touches, const Event &event) override;

    // Moves are reported as Changed automatically by the gesture node coordinator.
    void touchesMoved(const Touches &touches, const Event &event) override;

    void touchesEnded(const Touches &touches, const Event &event) override;

    void touchesCancelled(const Touches &touches, const Event &event) override;

    void reset() override;

    private:
    // Initial touch centroid in root coordinates.
    std::optional<lightmorph::Point> initialTouchLocation_;
};
} // namespace morphglass::detail
