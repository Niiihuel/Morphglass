//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Controllers/Transition/Internal/ZoomTransitionAnimator.h"
#include "Source/Interactions/PointerInteraction/Internal/PointerEffectPlatterView/PointerEffectPlatterView.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Application/WindowScene.h"
#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace morphglass::detail {
namespace {
// Measured from SwiftUI's zoom in iOS 27.
const Spring openingSpring = Spring::fromResponse(0.33, 1);
const Spring closingSpring = Spring::fromResponse(0.35, 0.9);
// The part of the way, either way, in which one gives way to the other.
constexpr double sourceFade = 0.65;
// What is left of the dimming with the page dragged as far as it goes.
constexpr double draggedOpenness = 0.4;
// A card that is dragged as far as the page is long is this much smaller, and has these corners.
constexpr double dragShrinking = 0.45;
constexpr double dragRadius = 38;
constexpr double longestShadow = 30;
// The part of the page a drag has to be going to take it away.
constexpr double dismissDistance = 0.18;
constexpr double decelerationTime = 0.15;

const Spring &spring(bool opens) {
    return opens ? openingSpring : closingSpring;
}

double settling(bool opens) {
    return spring(opens).settlingDuration(1.0, 0.001);
}
} // namespace

double ZoomTransitionAnimator::transitionDuration(const TransitionContext &) const {
    return settling(opens_);
}

ZoomTransitionAnimator::Placement
ZoomTransitionAnimator::interpolated(const Placement &from, const Placement &to, double fraction) {
    const auto mix = [&](double a, double b) { return a + (b - a) * fraction; };
    // The middle and the size, as the card grows about its middle.
    const auto between = [&](const lightmorph::Rect &a, const lightmorph::Rect &b) -> lightmorph::Rect {
        const double width = std::max(1.0, mix(a.size.width, b.size.width));
        const double height = std::max(1.0, mix(a.size.height, b.size.height));
        const double x = mix(a.origin.x + a.size.width / 2, b.origin.x + b.size.width / 2);
        const double y = mix(a.origin.y + a.size.height / 2, b.origin.y + b.size.height / 2);
        return {x - width / 2, y - height / 2, width, height};
    };
    return {
        between(from.rect, to.rect),
        std::max(0.0, mix(from.radius, to.radius)),
        std::clamp(mix(from.openness, to.openness), 0.0, 1.0),
        std::lerp(from.page, to.page, std::clamp(fraction / sourceFade, 0.0, 1.0)),
        between(from.aligned, to.aligned)
    };
}

ZoomTransitionAnimator::Placement ZoomTransitionAnimator::closed() const {
    return {sourceRect_, sourceRadius_, 0, 0, sourceRect_};
}

ZoomTransitionAnimator::Placement ZoomTransitionAnimator::opened() const {
    const auto context = context_.lock();
    const auto window = page_->window();
    const auto scene = window ? window->windowScene() : nullptr;
    const auto controller = context->viewControllerForKey(opens_ ? TransitionKey::To : TransitionKey::From);
    const auto frame = context->finalFrameForViewController(controller);
    auto aligned = alignment_.value_or(lightmorph::Rect{});
    aligned.origin.x += frame.origin.x;
    aligned.origin.y += frame.origin.y;
    return {frame, scene ? scene->displayCornerRadius() : 0, 1, 1, aligned};
}

void ZoomTransitionAnimator::animateTransition(const std::shared_ptr<TransitionContext> &context) {
    context_ = context;
    page_ = context->viewForKey(opens_ ? TransitionKey::To : TransitionKey::From);
    under_ = context->viewForKey(opens_ ? TransitionKey::From : TransitionKey::To);
    const auto container = context->containerView();
    const auto underController =
        context->viewControllerForKey(opens_ ? TransitionKey::From : TransitionKey::To);
    const bool navigates =
        context->operation() == TransitionOperation::Push || context->operation() == TransitionOperation::Pop;
    if (navigates) {
        under_->setFrame(context->finalFrameForViewController(underController));
        container->insertSubview(under_, 0);
    }
    container->layoutIfNeeded();
    if (!navigates) {
        held_ = context->viewControllerForKey(opens_ ? TransitionKey::To : TransitionKey::From);
        held_->setContentOverlayInsets(container->safeAreaInsets());
    }

    const auto bounds = container->bounds();
    dimming_ = std::make_shared<View>();
    dimming_->setBackgroundColor(transition_.dimmingColor);
    dimming_->setFrame(bounds);
    dimming_->setUserInteractionEnabled(false);
    container->addSubview(dimming_);

    // Without the view in sight the card goes to the middle.
    const double width = bounds.size.width * 0.4;
    const double height = bounds.size.height * 0.4;
    sourceRect_ = {(bounds.size.width - width) / 2, (bounds.size.height - height) / 2, width, height};
    sourceRadius_ = 20;
    const auto window = source_->window();
    const auto size = source_->bounds().size;
    card_ = std::make_shared<View>();
    card_->setClipsToBounds(true);
    container->addSubview(card_);
    card_->addSubview(page_);
    if (window && window == container->window() && size.width > 0 && size.height > 0) {
        const auto start = source_->convertPointToView({0, 0}, container);
        const auto end = source_->convertPointToView({size.width, size.height}, container);
        if (start && end) {
            sourceRect_ = {
                std::min(start->x, end->x),
                std::min(start->y, end->y),
                std::abs(end->x - start->x),
                std::abs(end->y - start->y)
            };
            sourceRadius_ = source_->layer()->cornerRadii().topLeft;
            thumbnail_ = std::make_shared<PointerEffectPlatterView>(TargetedPreview(source_));
            thumbnail_->setUp();
            card_->addSubview(thumbnail_);
        }
    }
    if (thumbnail_ && transition_.alignmentRect) {
        const auto controller =
            context->viewControllerForKey(opens_ ? TransitionKey::To : TransitionKey::From);
        const auto frame = context->finalFrameForViewController(controller);
        page_->setBounds(
            {page_->bounds().origin.x, page_->bounds().origin.y, frame.size.width, frame.size.height}
        );
        page_->layoutIfNeeded();
        alignment_ = transition_.alignmentRect(*controller);
        if (alignment_ && (alignment_->size.width <= 0 || alignment_->size.height <= 0)) {
            alignment_.reset();
        }
    }
    from_ = opens_ ? closed() : opened();
    to_ = opens_ ? opened() : closed();
    context->animatorCompletion_ =
        [weak = std::weak_ptr(std::static_pointer_cast<ZoomTransitionAnimator>(context->animator_.lock()))](
            bool completed
        ) {
            if (const auto self = weak.lock()) {
                self->finish(completed);
            }
        };
    context->animate(transitionDuration(*context), [this](double progress) { animate(progress); });
}

void ZoomTransitionAnimator::animate(double progress) {
    if (dragging_) {
        return;
    }
    const double part = (progress - startProgress_) / (endProgress_ - startProgress_);
    const double fraction =
        part >= 1 ? 1 : spring(opens_).value(1.0, velocity_, std::max(part, 0.0) * settling(opens_));
    apply(interpolated(from_, to_, fraction));
}

void ZoomTransitionAnimator::apply(const Placement &placement) {
    shown_ = placement;
    const auto size = placement.rect.size;
    card_->setBounds({0, 0, size.width, size.height});
    card_->setCenter({placement.rect.origin.x + size.width / 2, placement.rect.origin.y + size.height / 2});
    const double radius = std::min({placement.radius, size.width / 2, size.height / 2});
    card_->layer()->setCornerRadii({radius, radius, radius, radius});
    dimming_->setAlpha(placement.openness);
    // The page and the thumbnail cover the card and hold on to its top, or cover what they have in common.
    const auto cover = [&](View &view, lightmorph::Size full, std::optional<lightmorph::Rect> part) {
        if (!part) {
            const double scale = std::max(size.width / full.width, size.height / full.height);
            view.setTransform(lightmorph::Transform3D::scale(scale, scale));
            view.setCenter({size.width / 2, full.height * scale / 2});
            return;
        }
        const auto &aligned = placement.aligned;
        const double scale =
            std::max(aligned.size.width / part->size.width, aligned.size.height / part->size.height);
        const double x = aligned.origin.x - placement.rect.origin.x + aligned.size.width / 2;
        const double y = aligned.origin.y - placement.rect.origin.y + aligned.size.height / 2;
        view.setTransform(lightmorph::Transform3D::scale(scale, scale));
        view.setCenter(
            {x + (full.width / 2 - part->origin.x - part->size.width / 2) * scale,
             y + (full.height / 2 - part->origin.y - part->size.height / 2) * scale}
        );
    };
    const auto page = opened().rect.size;
    if (page.width > 0 && page.height > 0) {
        page_->setBounds({page_->bounds().origin.x, page_->bounds().origin.y, page.width, page.height});
        cover(*page_, page, alignment_);
    }
    if (thumbnail_) {
        const auto whole = source_->bounds().size;
        cover(
            *thumbnail_,
            whole,
            alignment_ ? std::optional(lightmorph::Rect{0, 0, whole.width, whole.height}) : std::nullopt
        );
        thumbnail_->setAlpha(1 - placement.page);
    }
}

void ZoomTransitionAnimator::drag(lightmorph::Point translation, bool shrinks) {
    const auto whole = opened();
    const auto size = whole.rect.size;
    const double length = std::hypot(translation.x, translation.y);
    const double part = std::min(length / std::max(size.height, 1.0), 1.0);
    const double scale = shrinks ? 1 - dragShrinking * part : 1;
    dragging_ = true;
    Placement placement;
    placement.rect = {
        whole.rect.origin.x + size.width * (1 - scale) / 2 + translation.x,
        whole.rect.origin.y + size.height * (1 - scale) / 2 + translation.y,
        size.width * scale,
        size.height * scale
    };
    // Round as soon as it leaves its place.
    placement.radius = std::max(whole.radius, dragRadius * std::min(length / longestShadow, 1.0));
    placement.openness = 1 - part * (1 - draggedOpenness);
    placement.page = 1;
    placement.aligned = {
        placement.rect.origin.x + (whole.aligned.origin.x - whole.rect.origin.x) * scale,
        placement.rect.origin.y + (whole.aligned.origin.y - whole.rect.origin.y) * scale,
        whole.aligned.size.width * scale,
        whole.aligned.size.height * scale
    };
    apply(placement);
}

double ZoomTransitionAnimator::release(bool finishes, double progress, lightmorph::Point velocity) {
    dragging_ = false;
    from_ = shown_;
    to_ = finishes ? closed() : opened();
    startProgress_ = progress;
    endProgress_ = finishes ? 1 : 0;
    // The part of the speed of the finger that goes there, in ways per second.
    const double x =
        to_.rect.origin.x + to_.rect.size.width / 2 - from_.rect.origin.x - from_.rect.size.width / 2;
    const double y =
        to_.rect.origin.y + to_.rect.size.height / 2 - from_.rect.origin.y - from_.rect.size.height / 2;
    const double square = x * x + y * y;
    velocity_ = square > 1 ? std::clamp((velocity.x * x + velocity.y * y) / square, -10.0, 10.0) : 0;
    return std::abs(endProgress_ - startProgress_);
}

void ZoomTransitionAnimator::finish(bool) {
    const auto container = card_->superview();
    page_->setTransform({});
    if (thumbnail_) {
        thumbnail_->removeFromSuperview();
    }
    if (container && page_->superview() == card_) {
        const auto children = container->subviews();
        container->insertSubview(
            page_,
            static_cast<size_t>(
                std::distance(children.begin(), std::find(children.begin(), children.end(), card_))
            )
        );
    }
    card_->removeFromSuperview();
    dimming_->removeFromSuperview();
    if (held_) {
        held_->clearContentOverlayInsets();
        held_.reset();
    }
    thumbnail_.reset();
}

ZoomInteraction::~ZoomInteraction() {
    detach();
}

void ZoomInteraction::attach(const std::shared_ptr<View> &view) {
    if (pan_ && pan_->view() == view) {
        return;
    }
    detach();
    pan_ = std::make_shared<PanGestureRecognizer>();
    pan_->setMaximumNumberOfTouches(1);
    pan_->setDelegate(shared_from_this());
    pan_->addTarget(shared_from_this(), &ZoomInteraction::handlePan);
    view->addGestureRecognizer(pan_);
}

void ZoomInteraction::detach() {
    if (pan_) {
        if (const auto view = pan_->view()) {
            view->removeGestureRecognizer(pan_);
        }
        pan_.reset();
    }
}

void ZoomInteraction::startInteractiveTransition(const std::shared_ptr<TransitionContext> &context) {
    context_ = context;
    PercentDrivenInteractiveTransition::startInteractiveTransition(context);
}

double ZoomInteraction::distance(lightmorph::Point translation) const {
    const auto view = pan_->view();
    const bool rightToLeft =
        view && view->effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    const double back = rightToLeft ? -translation.x : translation.x;
    return std::max(translation.y, back);
}

bool ZoomInteraction::gestureRecognizerShouldBegin(const GestureRecognizer &) {
    const auto controller = controller_.lock();
    const auto view = pan_->view();
    if (!controller || !view || controller->isTransitioning() || controller->presentedViewController()) {
        return false;
    }
    const auto &transition = controller->preferredTransition();
    // The way it goes: what it has gone is counted from here.
    auto translation = pan_->translationInView(view).value_or(lightmorph::Point{});
    if (translation == lightmorph::Point{}) {
        translation = pan_->velocityInView(view).value_or(lightmorph::Point{});
    }
    const auto location = pan_->locationInView(view).value_or(lightmorph::Point{});
    if (!transition || distance(translation) <= 0 || !transition->sourceView(*controller) ||
        (transition->interactiveDismissShouldBegin && !transition->interactiveDismissShouldBegin(location))) {
        return false;
    }
    if (controller->navigationController() ? !controller->navigationController()->canBeginInteractivePop()
                                           : !controller->presentingViewController()) {
        return false;
    }
    const bool vertical = std::abs(translation.y) >= std::abs(translation.x);
    if (vertical ? translation.y <= 0 : transition->dragsStraightDown) {
        return false;
    }
    // What scrolls under the finger goes to its start first.
    for (auto under = view->hitTest(location); under && under != view->superview();
         under = under->superview()) {
        const auto scrollView = std::dynamic_pointer_cast<ScrollView>(under);
        if (!scrollView || !scrollView->isScrollEnabled()) {
            continue;
        }
        const auto offset = scrollView->contentOffset();
        const auto start = scrollView->minimumContentOffset();
        const auto end = scrollView->maximumContentOffset();
        if (vertical ? offset.y > start.y + 0.5
                     : end.x > start.x + 0.5 &&
                           (translation.x > 0 ? offset.x > start.x + 0.5 : offset.x < end.x - 0.5)) {
            return false;
        }
    }
    return true;
}

bool ZoomInteraction::shouldBeRequiredToFailBy(const GestureRecognizer &, const GestureRecognizer &other) {
    return other.isGestureType(GestureType::Pan) &&
           std::dynamic_pointer_cast<ScrollView>(other.view()) != nullptr;
}

void ZoomInteraction::handlePan(PanGestureRecognizer &pan) {
    const auto controller = controller_.lock();
    if (!controller) {
        return;
    }
    if (pan.state() == GestureState::Began) {
        starting_ = true;
        try {
            if (const auto navigation = controller->navigationController()) {
                navigation->beginInteractivePop();
            } else {
                controller->dismiss(true);
            }
        } catch (...) {
            starting_ = false;
            throw;
        }
        starting_ = false;
    }
    const auto context = context_.lock();
    const auto animator = animator_.lock();
    if (!context || !animator || !context->isInteractive()) {
        return;
    }
    const auto container = context->containerView();
    const bool straight =
        controller->preferredTransition() && controller->preferredTransition()->dragsStraightDown;
    const auto down = [&](lightmorph::Point point) {
        return straight ? lightmorph::Point{0, point.y} : point;
    };
    auto translation = down(pan.translationInView(container).value_or(lightmorph::Point{}));
    if (straight) {
        translation.y = std::max(translation.y, 0.0);
    }
    const double height = std::max(container->bounds().size.height, 1.0);
    const double progress = std::clamp(std::hypot(translation.x, translation.y) / height * 0.5, 0.01, 0.6);
    switch (pan.state()) {
        case GestureState::Began:
        case GestureState::Changed:
            animator->drag(translation, !straight);
            context->updateInteractiveTransition(progress);
            break;
        case GestureState::Ended:
        case GestureState::Cancelled: {
            const auto velocity = down(pan.velocityInView(container).value_or(lightmorph::Point{}));
            const lightmorph::Point reached{
                translation.x + velocity.x * decelerationTime, translation.y + velocity.y * decelerationTime
            };
            const bool finishes =
                pan.state() == GestureState::Ended && distance(reached) > height * dismissDistance;
            setCompletionSpeed(animator->release(finishes, context->percentComplete(), velocity));
            if (finishes) {
                PercentDrivenInteractiveTransition::finish();
            } else {
                PercentDrivenInteractiveTransition::cancel();
            }
            break;
        }
        default:
            break;
    }
}
} // namespace morphglass::detail
