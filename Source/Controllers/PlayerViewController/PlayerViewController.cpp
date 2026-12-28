//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Controllers/PlayerViewController/PlayerViewController.h"

namespace morphglass {
std::shared_ptr<PlayerViewController> PlayerViewController::create(std::shared_ptr<MediaPlayer> player) {
    const auto controller = std::shared_ptr<PlayerViewController>(new PlayerViewController());
    controller->playerView_ = PlayerView::create(std::move(player));
    controller->playerView_->fillsScreen_ = true;
    controller->playerView_->fullScreen_ = controller;
    controller->playerView_->rebuildControls();
    controller->setModalPresentationStyle(PresentationStyle::OverFullScreen);
    controller->setModalPresentationCapturesStatusBarAppearance(true);
    return controller;
}

void PlayerViewController::loadView() {
    setView(playerView_);
}

void PlayerViewController::viewDidAppear(bool animated) {
    ViewController::viewDidAppear(animated);
    playerView_->becomeFirstResponder();
}

void PlayerViewController::viewDidDisappear(bool animated) {
    ViewController::viewDidDisappear(animated);
    if (const auto closed = std::exchange(closed_, {})) {
        closed();
    }
}
} // namespace morphglass
