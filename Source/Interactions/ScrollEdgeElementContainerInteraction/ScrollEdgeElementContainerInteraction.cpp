//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Interactions/ScrollEdgeElementContainerInteraction/ScrollEdgeElementContainerInteraction.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include <stdexcept>

namespace morphglass {
namespace {
ScreenEdge checked(ScreenEdge edge) {
    if (edge != ScreenEdge::Top && edge != ScreenEdge::Bottom) {
        throw std::invalid_argument("Views float at the top or at the bottom of a scroll view");
    }
    return edge;
}
} // namespace

ScrollEdgeElementContainerInteraction::ScrollEdgeElementContainerInteraction(
    const std::shared_ptr<ScrollView> &scrollView, ScreenEdge edge
)
    : scrollView_(scrollView), edge_(checked(edge)) {}

ScrollEdgeElementContainerInteraction::~ScrollEdgeElementContainerInteraction() {
    if (const auto view = this->view()) {
        view->layer()->removeChangeObserver(this);
    }
    if (const auto scrollView = scrollView_.lock()) {
        scrollView->removeEdgeElements(*this);
    }
}

void ScrollEdgeElementContainerInteraction::setScrollView(const std::shared_ptr<ScrollView> &scrollView) {
    const auto previous = scrollView_.lock();
    if (previous == scrollView) {
        return;
    }
    if (previous) {
        previous->removeEdgeElements(*this);
    }
    scrollView_ = scrollView;
    if (scrollView && view()) {
        scrollView->addEdgeElements(
            std::static_pointer_cast<ScrollEdgeElementContainerInteraction>(shared_from_this())
        );
    }
}

void ScrollEdgeElementContainerInteraction::setEdge(ScreenEdge edge) {
    edge_ = checked(edge);
    if (const auto scrollView = scrollView_.lock()) {
        scrollView->setNeedsLayout();
    }
}

void ScrollEdgeElementContainerInteraction::willMoveToView(const std::shared_ptr<View> &) {
    if (const auto previous = view()) {
        previous->layer()->removeChangeObserver(this);
    }
}

bool ScrollEdgeElementContainerInteraction::advanceAnimations(double) {
    updates_ = false;
    if (const auto scrollView = scrollView_.lock()) {
        scrollView->updateEdgeEffects();
    }
    return false;
}

void ScrollEdgeElementContainerInteraction::didMoveToView(const std::shared_ptr<View> &view) {
    if (view) {
        // Once per frame, however much of the container changes. Asking for the frame is a change too.
        view->layer()->addChangeObserver(this, [this](lightmorph::LayerChange) {
            if (!updates_) {
                updates_ = true;
                setNeedsAnimationUpdate();
            }
        });
    }
    if (const auto scrollView = scrollView_.lock()) {
        scrollView->removeEdgeElements(*this);
        if (view) {
            scrollView->addEdgeElements(
                std::static_pointer_cast<ScrollEdgeElementContainerInteraction>(shared_from_this())
            );
        }
    }
}
} // namespace morphglass
