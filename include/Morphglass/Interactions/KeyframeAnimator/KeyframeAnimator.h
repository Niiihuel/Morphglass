//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Animation/KeyframeTrack.h"
#include "Morphglass/Interactions/Interaction.h"
#include <functional>
#include <vector>

namespace morphglass {
// Plays tracks of keyframes together and shows their values in its view, frame by frame.
class KeyframeAnimator final : public Interaction {
    public:
    // Receives a value for each track, in their order.
    using Update = std::function<void(View &view, const std::vector<double> &values)>;

    // One that repeats plays while its view is in a window; another waits for trigger.
    static std::shared_ptr<KeyframeAnimator>
    create(std::vector<KeyframeTrack> tracks, Update update, bool repeating = false);

    // Plays once from the beginning, or from where the values are if they are still moving.
    void trigger();

    void stop();

    bool isPlaying() const {
        return playing_;
    }

    // The longest of the tracks.
    double duration() const;

    void didMoveToView(const std::shared_ptr<View> &view) override;

    protected:
    void didMoveToWindow(
        const std::shared_ptr<Window> &oldWindow, const std::shared_ptr<Window> &newWindow
    ) override;

    bool advanceAnimations(double timestamp) override;

    private:
    KeyframeAnimator(std::vector<KeyframeTrack> tracks, Update update, bool repeating);

    void show(double time);

    std::vector<KeyframeTrack> tracks_;
    // Those that play: they may begin at other values.
    std::vector<KeyframeTrack> current_;
    Update update_;
    std::optional<double> start_;
    double time_ = 0;
    bool repeating_;
    bool playing_ = false;
};
} // namespace morphglass
