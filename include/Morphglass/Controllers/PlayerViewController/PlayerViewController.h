//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Controllers/ViewController.h"
#include "Morphglass/Views/PlayerView/PlayerView.h"
#include <functional>
#include <memory>

namespace morphglass {
// A video that fills the screen, over everything: a player's view opens it out of its place, and an app can
// present it by itself.
class PlayerViewController final : public ViewController {
    public:
    static std::shared_ptr<PlayerViewController> create(std::shared_ptr<MediaPlayer> player);

    const std::shared_ptr<PlayerView> &playerView() const {
        return playerView_;
    }

    protected:
    void loadView() override;

    void viewDidAppear(bool animated) override;

    void viewDidDisappear(bool animated) override;

    private:
    friend class PlayerView;

    PlayerViewController() = default;

    std::shared_ptr<PlayerView> playerView_;
    std::function<void()> closed_;
};
} // namespace morphglass
