//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Interactions/DropInteraction/Internal/DropTracker.h"
#include "Morphglass/Application/Window.h"
#include <algorithm>

namespace morphglass::detail {
DropOperation DropTracker::move(const std::shared_ptr<Window> &window, lightmorph::Point location) {
    session_->window_ = window;
    session_->location_ = location;
    std::shared_ptr<DropInteraction> target;
    for (auto view = window ? window->hitTest(location) : nullptr; view && !target;
         view = view->superview()) {
        for (const auto &interaction : view->interactions()) {
            const auto drop = std::dynamic_pointer_cast<DropInteraction>(interaction);
            const auto delegate = drop ? drop->delegate() : nullptr;
            if (delegate && delegate->canHandleSession(*drop, *session_)) {
                target = drop;
                break;
            }
        }
    }
    setTarget(std::move(target));
    const auto delegate = target_ ? target_->delegate() : nullptr;
    operation_ = delegate ? delegate->sessionDidUpdate(*target_, *session_) : DropOperation::Cancel;
    if (operation_ == DropOperation::Move && !session_->allowsMoveOperation()) {
        operation_ = DropOperation::Copy;
    }
    return operation_;
}

DropOperation DropTracker::drop() {
    const auto delegate = target_ ? target_->delegate() : nullptr;
    if (!delegate || (operation_ != DropOperation::Copy && operation_ != DropOperation::Move)) {
        setTarget(nullptr);
        return DropOperation::Cancel;
    }
    delegate->performDrop(*target_, *session_);
    return operation_;
}

void DropTracker::end() {
    for (const auto &interaction : std::exchange(entered_, {})) {
        if (const auto delegate = interaction->delegate()) {
            delegate->sessionDidEnd(*interaction, *session_);
        }
    }
    target_.reset();
}

void DropTracker::setTarget(std::shared_ptr<DropInteraction> target) {
    if (target == target_) {
        return;
    }
    if (const auto previous = std::exchange(target_, std::move(target))) {
        if (const auto delegate = previous->delegate()) {
            delegate->sessionDidExit(*previous, *session_);
        }
    }
    if (!target_) {
        return;
    }
    if (std::ranges::find(entered_, target_) == entered_.end()) {
        entered_.push_back(target_);
    }
    if (const auto delegate = target_->delegate()) {
        delegate->sessionDidEnter(*target_, *session_);
    }
}
} // namespace morphglass::detail
