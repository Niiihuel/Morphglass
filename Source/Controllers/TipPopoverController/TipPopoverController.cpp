//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Controllers/TipPopoverController/TipPopoverController.h"
#include "Morphglass/Views/TipView/TipView.h"
#include <stdexcept>

namespace morphglass {
namespace {
constexpr double width = 320;
// On a phone it takes the screen's width, up to the largest in Apple's pictures.
constexpr double phoneWidth = 382;
} // namespace

std::shared_ptr<TipPopoverController>
TipPopoverController::create(std::shared_ptr<Tip> tip, const std::shared_ptr<View> &sourceView) {
    if (!tip || !sourceView) {
        throw std::invalid_argument("A tip popover needs a tip and what it is about");
    }
    auto controller = std::make_shared<TipPopoverController>();
    controller->tip_ = std::move(tip);
    controller->setModalPresentationStyle(PresentationStyle::Popover);
    const auto popover = controller->popoverPresentationController();
    popover->setSourceView(sourceView);
    popover->setAdaptsToSheet(false);
    popover->setDelegate(controller);
    const std::weak_ptr<TipPopoverController> weak = controller;
    controller->handler_ = controller->tip_->addStatusHandler([weak](Tip &) {
        if (const auto controller = weak.lock()) {
            controller->leaveIfNeeded();
        }
    });
    return controller;
}

TipPopoverController::~TipPopoverController() {
    if (tip_) {
        tip_->removeStatusHandler(handler_);
    }
}

void TipPopoverController::loadView() {
    auto view = TipView::create(tip_);
    view->setShowsBackground(false);
    const auto source = popoverPresentationController()->sourceView();
    const bool phone = source && source->traitCollection().userInterfaceIdiom == UserInterfaceIdiom::Phone;
    setPreferredContentSize(view->sizeThatFits({phone ? phoneWidth : width, 0}));
    setView(view);
}

void TipPopoverController::popoverPresentationControllerDidDismiss(PopoverPresentationController &) {
    tip_->invalidate(Tip::InvalidationReason::Closed);
}

void TipPopoverController::leaveIfNeeded() {
    if (tip_->status() != Tip::Status::Available && presentingViewController() && !isTransitioning()) {
        dismiss(true);
    }
}
} // namespace morphglass
