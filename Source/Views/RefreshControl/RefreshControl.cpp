//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Views/RefreshControl/RefreshControl.h"
#include "Morphglass/Animation/ViewAnimation/ViewAnimation.h"
#include "Morphglass/Feedback/ImpactFeedbackGenerator/ImpactFeedbackGenerator.h"
#include "Morphglass/Views/ActivityIndicatorView/ActivityIndicatorView.h"
#include "Morphglass/Views/Label/Label.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace morphglass {
namespace {
constexpr double controlHeight = 60;
constexpr double titleHeight = 43.0 / 3;
constexpr double titleSpacing = 7;
constexpr double titleBottom = 47.0 / 6;
// The pull that refreshes, of the height of the scroll view.
constexpr double refreshFraction = 0.2;
constexpr double minimumRefreshDistance = 75;
constexpr double titleRefreshDistance = 25;
constexpr double leavingDuration = 0.25;

using Spokes = std::array<double, ActivityIndicatorView::kSpokeCount>;

double easeInOut(double progress) {
    return ViewAnimation::progress(AnimationCurve::EaseInOut, std::clamp(progress, 0.0, 1.0));
}

// As in iOS, the spokes show one after another as the content goes down.
Spokes spokesWhenPulled(double fraction) {
    const double progress = easeInOut(fraction);
    Spokes spokes;
    for (size_t index = 0; index < spokes.size(); ++index) {
        spokes[index] = progress * std::max(0.0, 1 - (1 - 0.81 * progress) * static_cast<double>(index));
    }
    return spokes;
}

// They turn as they were pulled, and become a trail within a second.
Spokes spokesWhenRefreshing(const Spokes &pulled, double elapsed) {
    const double progress = easeInOut(elapsed);
    Spokes spokes;
    for (size_t index = 0; index < spokes.size(); ++index) {
        const double trail = 0.1 * static_cast<double>((index + spokes.size() - 1) % spokes.size());
        spokes[index] = std::lerp(pulled[index], trail, progress);
    }
    return spokes;
}

// Eight steps a second, over a slow turn.
double turnWhenRefreshing(double elapsed) {
    return std::floor(elapsed * 8) * std::numbers::pi / 4 + elapsed * std::numbers::pi / 2;
}
} // namespace

RefreshControl::RefreshControl() {
    setUserInteractionEnabled(false);
}

RefreshControl::~RefreshControl() = default;

void RefreshControl::attach(ScrollView *scrollView) {
    if (!spinner_) {
        spinner_ = std::make_shared<ActivityIndicatorView>();
        spinner_->setGear({.diameter = 30, .spokeLength = 10, .spokeThickness = 11.0 / 3});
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

double RefreshControl::refreshDistance() const {
    const auto view = scrollView();
    const double height = view ? view->bounds().size.height : 0;
    return std::max(refreshFraction * height, minimumRefreshDistance) + (title_ ? titleRefreshDistance : 0);
}

lightmorph::Size RefreshControl::sizeThatFits(lightmorph::Size available) const {
    return {available.width, controlHeight + (title_ ? titleSpacing + titleHeight : 0)};
}

void RefreshControl::setAttributedTitle(std::optional<AttributedString> title) {
    title_ = std::move(title);
    if (title_ && !label_) {
        label_ = std::make_shared<Label>();
        label_->setFont(Font::systemFont(12));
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
    spinner_->setBounds({0, 0, spinner.width, spinner.height});
    spinner_->setCenter({size.width / 2, size.height / 2});
    if (label_) {
        label_->setFrame({0, size.height - titleBottom - titleHeight, size.width, titleHeight});
    }
}

void RefreshControl::beginRefreshing() {
    if (refreshing_) {
        return;
    }
    refreshing_ = true;
    armed_ = false;
    pulled_ = spokesWhenPulled(1);
    changedAt_.reset();
    setNeedsAnimationUpdate();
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
    leaving_ = true;
    leavingTurn_ = turn_;
    changedAt_.reset();
    setNeedsAnimationUpdate();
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
    if (armed_ && scrollView.isDragging() && pulledDistance() >= refreshDistance()) {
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
    const double pulled = std::clamp(pulledDistance() / refreshDistance(), 0.0, 1.0);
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
    if (!refreshing_ && !leaving_) {
        spinner_->showSpokes(spokesWhenPulled(pulled));
    }
    if (label_) {
        label_->setAlpha(refreshing_ ? 1 : pulled);
    }
}

void RefreshControl::turnSpinner(double angle, double scale) {
    turn_ = angle;
    auto transform = lightmorph::Transform3D::rotation(angle, 0, 0, 1);
    for (auto *value : {&transform.m11, &transform.m12, &transform.m21, &transform.m22}) {
        *value *= scale;
    }
    spinner_->setTransform(transform);
}

void RefreshControl::didMoveToWindow() {
    Control::didMoveToWindow();
    if (window() && (refreshing_ || leaving_)) {
        setNeedsAnimationUpdate();
    }
}

bool RefreshControl::advanceAnimations(double timestamp) {
    const bool more = Control::advanceAnimations(timestamp);
    if (!spinner_ || (!refreshing_ && !leaving_)) {
        return more;
    }
    const double elapsed = timestamp - changedAt_.value_or(timestamp);
    changedAt_ = timestamp - elapsed;
    if (refreshing_) {
        leaving_ = false;
        spinner_->showSpokes(spokesWhenRefreshing(pulled_, elapsed));
        turnSpinner(turnWhenRefreshing(elapsed), 1);
        return true;
    }
    const double progress = easeInOut(elapsed / leavingDuration);
    if (progress < 1) {
        turnSpinner(leavingTurn_ + progress * std::numbers::pi, 1 - progress);
        return true;
    }
    leaving_ = false;
    turnSpinner(0, 1);
    update();
    return more;
}
} // namespace morphglass
