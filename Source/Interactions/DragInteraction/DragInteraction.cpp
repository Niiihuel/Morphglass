//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Interactions/DragInteraction/DragInteraction.h"
#include "Source/Interactions/DragInteraction/Internal/DragPreviewView.h"
#include "Source/Interactions/DropInteraction/Internal/DropTracker.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Gestures/LongPressGestureRecognizer/LongPressGestureRecognizer.h"
#include "Morphglass/Gestures/PanGestureRecognizer/PanGestureRecognizer.h"
#include <cmath>

namespace morphglass {
namespace {
// How far a finger goes with what it lifted before the drag begins.
constexpr double dragDistance = 10;
} // namespace

std::optional<TargetedPreview>
DragInteractionDelegate::previewForLiftingItem(DragInteraction &interaction, const DragItem &) {
    return TargetedPreview(interaction.view());
}

DragInteraction::DragInteraction(std::weak_ptr<DragInteractionDelegate> delegate)
    : delegate_(std::move(delegate)) {}

DragInteraction::~DragInteraction() {
    if (preview_) {
        preview_->removeFromSuperview();
    }
}

void DragInteraction::setEnabled(bool enabled) {
    enabled_ = enabled;
    if (press_) {
        press_->setEnabled(enabled);
        pull_->setEnabled(enabled);
    }
}

void DragInteraction::willMoveToView(const std::shared_ptr<View> &) {
    if (const auto previous = view(); previous && press_) {
        end(true);
        previous->removeGestureRecognizer(press_);
        previous->removeGestureRecognizer(pull_);
    }
    press_.reset();
    pull_.reset();
}

void DragInteraction::didMoveToView(const std::shared_ptr<View> &view) {
    if (!view) {
        return;
    }
    const auto self = std::static_pointer_cast<DragInteraction>(shared_from_this());
    press_ = std::make_shared<LongPressGestureRecognizer>();
    press_->setAllowedPointerKinds({PointerKind::Touch, PointerKind::Pen});
    press_->addTarget(self, &DragInteraction::pressed);
    press_->setDelegate(self);
    pull_ = std::make_shared<PanGestureRecognizer>();
    pull_->setAllowedPointerKinds({PointerKind::Mouse});
    pull_->addTarget(self, &DragInteraction::pulled);
    pull_->setDelegate(self);
    setEnabled(enabled_);
    view->addGestureRecognizer(press_);
    view->addGestureRecognizer(pull_);
}

bool DragInteraction::gestureRecognizerShouldBegin(const GestureRecognizer &gesture) {
    const auto delegate = delegate_.lock();
    const auto location = &gesture == pull_.get() ? std::optional(grabbed_) : gesture.locationInView(view());
    if (!delegate || !location || session_) {
        return false;
    }
    items_ = delegate->itemsForBeginningDrag(*this, *location);
    return !items_.empty();
}

bool DragInteraction::shouldReceiveTouch(const GestureRecognizer &gesture, const Touch &touch) {
    if (&gesture == pull_.get()) {
        grabbed_ = touch.locationInView(view()).value_or(grabbed_);
    }
    return true;
}

bool DragInteraction::shouldBeRequiredToFailBy(
    const GestureRecognizer &gesture, const GestureRecognizer &other
) {
    // A pointer that drags the content does not scroll the list that it is in.
    return &gesture == pull_.get() && other.isGestureType(GestureType::Pan);
}

void DragInteraction::pressed(LongPressGestureRecognizer &gesture) {
    const auto window = view() ? view()->window() : nullptr;
    const auto location = window ? gesture.locationInView(window) : std::nullopt;
    if (gesture.state() == GestureState::Began && location) {
        lift(*location);
    } else if (gesture.state() == GestureState::Changed && location) {
        if (drop_ || std::hypot(location->x - start_.x, location->y - start_.y) > dragDistance) {
            move(*location);
        }
    } else {
        end(gesture.state() != GestureState::Ended);
    }
}

void DragInteraction::pulled(PanGestureRecognizer &gesture) {
    const auto window = view() ? view()->window() : nullptr;
    const auto location = window ? gesture.locationInView(window) : std::nullopt;
    if (gesture.state() == GestureState::Began && location) {
        lift(view()->convertPointToView(grabbed_, window).value_or(*location));
        move(*location);
    } else if (gesture.state() == GestureState::Changed && location) {
        move(*location);
    } else {
        end(gesture.state() != GestureState::Ended);
    }
}

void DragInteraction::lift(lightmorph::Point location) {
    const auto delegate = delegate_.lock();
    if (!delegate) {
        return;
    }
    start_ = location;
    session_ =
        std::make_shared<DragSession>(std::exchange(items_, {}), true, delegate->allowsMoveOperation(*this));
    session_->window_ = view()->window();
    session_->location_ = location;
    std::vector<TargetedPreview> previews;
    for (const auto &item : session_->items()) {
        if (auto preview = delegate->previewForLiftingItem(*this, item)) {
            previews.push_back(std::move(*preview));
        }
    }
    delegate->willLiftItems(*this, *session_);
    preview_ = detail::DragPreviewView::create(view()->window(), previews, location);
    preview_->lift();
}

void DragInteraction::move(lightmorph::Point location) {
    const auto delegate = delegate_.lock();
    const auto window = view() ? view()->window() : nullptr;
    if (!delegate || !session_ || !window) {
        return;
    }
    if (!drop_) {
        drop_ = std::make_unique<detail::DropTracker>(session_);
        delegate->sessionWillBegin(*this, *session_);
        preview_->gather();
    }
    const auto previous = drop_->target();
    const auto operation = drop_->move(window, location);
    if (const auto target = drop_->target(); target != previous) {
        const auto show = [target, session = session_] {
            std::vector<std::shared_ptr<View>> views;
            const auto receiver = target->delegate();
            for (const auto &item : session->items()) {
                views.push_back(receiver ? receiver->viewForDraggedItem(*target, item, *session) : nullptr);
            }
            return views;
        };
        preview_->setViews(target ? show : detail::DragPreviewView::Views());
    }
    preview_->follow(location);
    preview_->setBadge(operation, session_->items().size());
    delegate->sessionDidMove(*this, *session_);
}

void DragInteraction::end(bool cancelled) {
    if (!session_) {
        return;
    }
    const auto lifetime = shared_from_this();
    const auto delegate = delegate_.lock();
    const auto session = std::exchange(session_, nullptr);
    const auto preview = std::exchange(preview_, nullptr);
    const std::shared_ptr<detail::DropTracker> drop = std::exchange(drop_, nullptr);
    const auto target = drop ? drop->target() : nullptr;
    if (drop && cancelled) {
        // Whoever would take it knows at once, not when the views are back.
        drop->move(nullptr, {});
    }
    const auto operation = drop && !cancelled ? drop->drop() : DropOperation::Cancel;
    if (drop && delegate) {
        delegate->sessionWillEnd(*this, *session, operation);
    }
    const auto finish = [lifetime, delegate, session, drop, target, operation, this] {
        const auto receiver = target ? target->delegate() : nullptr;
        if (operation != DropOperation::Cancel && receiver) {
            receiver->concludeDrop(*target, *session);
        }
        if (drop) {
            drop->end();
        }
        if (delegate) {
            delegate->sessionDidEnd(*this, *session, operation);
        }
    };
    if (operation == DropOperation::Cancel) {
        preview->returnToSources(finish);
        return;
    }
    std::vector<std::optional<TargetedPreview>> places;
    if (const auto receiver = target->delegate()) {
        for (const auto &item : session->items()) {
            places.push_back(receiver->previewForDroppingItem(*target, item, *session));
        }
    }
    preview->dropInto(places, finish);
}
} // namespace morphglass
