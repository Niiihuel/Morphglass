//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Media/MediaPlayer/MediaPlayer.h"

namespace morphglass {
MediaPlayer::~MediaPlayer() = default;

void MediaPlayer::setRepeating(bool repeating) {
    if (std::exchange(repeating_, repeating) != repeating) {
        didChange();
    }
}

void MediaPlayer::addObserver(const std::shared_ptr<void> &owner, std::function<void()> changed) {
    std::erase_if(observers_, [&](const auto &observer) {
        const auto other = observer.first.lock();
        return !other || other == owner;
    });
    observers_.emplace_back(owner, std::move(changed));
}

void MediaPlayer::didChange() {
    std::erase_if(observers_, [](const auto &observer) { return observer.first.expired(); });
    // One of them can add another.
    const auto observers = observers_;
    for (const auto &[owner, changed] : observers) {
        if (const auto alive = owner.lock()) {
            changed();
        }
    }
}
} // namespace morphglass
