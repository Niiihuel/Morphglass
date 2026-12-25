//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "UiUi/Views/RefreshControl/RefreshControl.h"
#include "UiUi/Feedback/ImpactFeedbackGenerator/ImpactFeedbackGenerator.h"
#include "UiUi/Views/ActivityIndicatorView/ActivityIndicatorView.h"
#include "UiUi/Views/Label/Label.h"
#include <algorithm>
#include <cmath>

namespace uiui {
namespace {
constexpr double controlHeight = 60;
constexpr double titleHeight = 20;
// The pull at which the first spoke shows, and the one that refreshes.
constexpr double revealStart = 20;
constexpr double refreshDistance = 110;
} // namespace

RefreshControl::RefreshControl() {
    setUserInteractionEnabled(false);
}

RefreshControl::~RefreshControl() = default;

void RefreshControl::attach(ScrollView *scrollView) {
    if (!spinner_) {
        spinner_ = std::make_shared<ActivityIndicatorView>(ActivityIndicatorViewStyle::Large);
        spinner_->setHidesWhenStopped(false);
        addSubview(spinner_);
        feedback_ = ImpactFeedbackGenerator::create(ImpactFeedbackStyle::Light, shared_from_this());
        spinner_->setColor(color_);
    }
    scrollView_ = scrollView ? scrollView->weak_from_this() : std::weak_ptr<Responder>{};
    armed_ = true;
}

std::shared_ptr<ScrollView> RefreshControl::scrollView() const {
    return std::static_pointer_cast<ScrollView>(scrollView_.lock());
}

double RefreshControl::pulledDistance() const {
    const auto view = scrollView();
    return view ? -view->contentOffset().y - (view->adjustedContentInset().top_ - view->refreshInset()) : 0;
}

ipr::Size RefreshControl::sizeThatFits(ipr::Size available) const {
    return {available.width, controlHeight + (title_ ? titleHeight : 0)};
}

void RefreshControl::setAttributedTitle(std::optional<AttributedString> title) {
    title_ = std::move(title);
    if (title_ && !label_) {
        label_ = std::make_shared<Label>();
        label_->setTextAlignment(TextAlignment::Center);
        addSubview(label_);
    }
    if (label_) {
        label_->setAttributedText(title_.value_or(AttributedString()));
    }
    if (const auto view = scrollView()) {
        view->updateRefreshInset();
        update();
    }
    setNeedsLayout();
}

void RefreshControl::setTintColor(std::optional<Color> color) {
    Control::setTintColor(color);
    color_ = std::move(color);
    if (spinner_) {
        spinner_->setColor(color_);
    }
}

void RefreshControl::layoutSubviews() {
    const auto size = bounds().size;
    if (!spinner_) {
        return;
    }
    const auto spinner = spinner_->sizeThatFits(size);
    spinner_->setFrame(
        {std::round((size.width - spinner.width) / 2),
         std::round((controlHeight - spinner.height) / 2),
         spinner.width,
         spinner.height}
    );
    if (label_) {
        label_->setFrame({0, controlHeight - 4, size.width, titleHeight});
    }
}

void RefreshControl::beginRefreshing() {
    if (refreshing_) {
        return;
    }
    refreshing_ = true;
    armed_ = false;
    if (const auto view = scrollView(); view && !view->isDragging()) {
        view->updateRefreshInset();
    }
    update();
}

void RefreshControl::endRefreshing() {
    if (!refreshing_) {
        return;
    }
    refreshing_ = false;
    if (const auto view = scrollView(); view && !view->isDragging()) {
        view->updateRefreshInset();
        if (pulledDistance() > 0) {
            view->setContentOffset({view->contentOffset().x, -view->adjustedContentInset().top_}, true);
        }
    }
    update();
}

void RefreshControl::scrollViewWillBeginDragging(ScrollView &) {
    armed_ = !refreshing_;
    feedback_->prepare();
}

void RefreshControl::scrollViewDidScroll(ScrollView &scrollView) {
    const auto lifetime = shared_from_this();
    if (armed_ && scrollView.isDragging() && pulledDistance() >= refreshDistance) {
        beginRefreshing();
        feedback_->impactOccurred();
        sendActionsForControlEvents(ControlEvent::ValueChanged);
    }
    update();
}

void RefreshControl::update() {
    const auto view = scrollView();
    if (!view || !spinner_) {
        return;
    }
    const double pulled = pulledDistance();
    const double height = sizeThatFits(view->bounds().size).height;
    // Stays below the bars while the content goes farther down.
    const double top = view->contentOffset().y + view->adjustedContentInset().top_ - view->refreshInset();
    const auto safe = view->safeAreaInsets();
    setFrame(
        {view->contentOffset().x + safe.left,
         std::min(top, -height),
         std::max(0.0, view->bounds().size.width - safe.left - safe.right),
         height}
    );
    if (refreshing_) {
        spinner_->showSpokes(ActivityIndicatorView::kSpokeCount);
        spinner_->startAnimating();
    } else {
        spinner_->stopAnimating();
        const double progress =
            std::clamp((pulled - revealStart) / (refreshDistance - revealStart), 0.0, 1.0);
        // The last spoke completes the circle as the refresh begins.
        spinner_->showSpokes(static_cast<size_t>(progress * (ActivityIndicatorView::kSpokeCount - 1)));
    }
    if (label_) {
        label_->setAlpha(refreshing_ ? 1 : std::clamp(pulled / refreshDistance, 0.0, 1.0));
    }
}
} // namespace uiui
