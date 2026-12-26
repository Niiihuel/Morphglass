//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Animation/Animation.h"
#include "Morphglass/Interactions/Interaction.h"
#include <functional>

namespace morphglass {
// Takes its view through a list of phases, each with its animation. The next one begins when the last seems
// to end.
class PhaseAnimator final : public Interaction {
    public:
    // Shows a phase in the view.
    using Content = std::function<void(View &view, size_t phase)>;
    // How the view goes to a phase.
    using AnimationProvider = std::function<Animation(size_t phase)>;

    // One that repeats goes round while its view is in a window. Another waits for trigger, goes through the
    // phases once and comes back to the first.
    static std::shared_ptr<PhaseAnimator>
    create(size_t phases, Content content, AnimationProvider animation = {}, bool repeating = true);

    void trigger();

    size_t phase() const {
        return phase_;
    }

    void didMoveToView(const std::shared_ptr<View> &view) override;

    protected:
    void didMoveToWindow(
        const std::shared_ptr<Window> &oldWindow, const std::shared_ptr<Window> &newWindow
    ) override;

    bool advanceAnimations(double timestamp) override;

    private:
    PhaseAnimator(size_t phases, Content content, AnimationProvider animation, bool repeating);

    size_t phases_;
    Content content_;
    AnimationProvider animation_;
    bool repeating_;
    bool playing_;
    size_t phase_ = 0;
    // When the next phase begins.
    std::optional<double> next_;
};
} // namespace morphglass
