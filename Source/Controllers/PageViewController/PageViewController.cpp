//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Controllers/PageViewController/PageViewController.h"
#include "Source/Animation/ViewAnimation/Internal/ViewAnimationState.h"
#include "Source/Colors/Internal/ControlColors.h"
#include "Morphglass/Views/PageControl/PageControl.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace morphglass {
class PageViewController::PageScrollView final : public ScrollView {
    public:
    using ScrollView::setInterpageSpacing;
};

PageViewController::PageViewController(Axis navigationOrientation, double interPageSpacing)
    : orientation_(navigationOrientation), spacing_(interPageSpacing) {
    if (orientation_ != Axis::Horizontal && orientation_ != Axis::Vertical) {
        throw std::invalid_argument("Pages follow one axis");
    }
}

PageViewController::~PageViewController() = default;

void PageViewController::loadView() {
    auto view = std::make_shared<View>();
    view->setBackgroundColor(detail::surfaceColor());
    setView(view);
}

void PageViewController::viewDidLoad() {
    ViewController::viewDidLoad();
    scrollView_ = std::make_shared<PageScrollView>();
    scrollView_->setPagingEnabled(true);
    scrollView_->setInterpageSpacing({spacing_, spacing_});
    scrollView_->setShowsHorizontalScrollIndicator(false);
    scrollView_->setShowsVerticalScrollIndicator(false);
    scrollView_->setContentInsetAdjustmentBehavior(ScrollViewContentInsetAdjustmentBehavior::Never);
    scrollView_->setScrollsToTop(false);
    scrollView_->setDirectionalLockEnabled(true);
    // A bar over the pages has the edge of what scrolls in them, and none of what turns them.
    scrollView_->topEdgeEffect().setHidden(true);
    scrollView_->bottomEdgeEffect().setHidden(true);
    (orientation_ == Axis::Horizontal ? scrollView_->setAlwaysBounceHorizontal(true)
                                      : scrollView_->setAlwaysBounceVertical(true));
    scrollView_->setDelegate(std::shared_ptr<ScrollViewDelegate>(shared_from_this(), this));
    view()->addSubview(scrollView_);
    for (const auto &page : {before_, current_, after_}) {
        if (page) {
            scrollView_->addSubview(page->view());
        }
    }
    loadNeighbors();
}

double PageViewController::step() const {
    const auto size = scrollView_->bounds().size;
    return (orientation_ == Axis::Horizontal ? size.width : size.height) + spacing_;
}

double PageViewController::position() const {
    const auto offset = scrollView_->contentOffset();
    return orientation_ == Axis::Horizontal ? offset.x : offset.y;
}

void PageViewController::setPosition(double position) {
    auto bounds = detail::ViewAnimationState::finalBounds(*scrollView_);
    (orientation_ == Axis::Horizontal ? bounds.origin.x : bounds.origin.y) = position;
    // Unlike a new content offset, a new bounds origin carries a drag or a deceleration along.
    scrollView_->setBounds(bounds);
}

void PageViewController::addPage(const std::shared_ptr<ViewController> &controller) {
    if (!controller || controller->parentViewController().get() == this) {
        return;
    }
    addChild(controller);
    if (scrollView_) {
        scrollView_->addSubview(controller->view());
    }
    controller->didMoveToParent(std::static_pointer_cast<ViewController>(shared_from_this()));
}

void PageViewController::removePage(const std::shared_ptr<ViewController> &controller) {
    if (!controller || controller == current_ || controller == before_ || controller == after_) {
        return;
    }
    controller->willMoveToParent(nullptr);
    if (controller->isViewLoaded()) {
        controller->view()->removeFromSuperview();
    }
    controller->removeFromParent();
}

std::vector<std::shared_ptr<ViewController>> PageViewController::childrenForAppearanceForwarding() const {
    return current_ ? std::vector{current_} : std::vector<std::shared_ptr<ViewController>>{};
}

void PageViewController::viewWillLayoutSubviews() {
    ViewController::viewWillLayoutSubviews();
    const auto size = view()->bounds().size;
    const auto control = pageControl_ ? pageControl_->sizeThatFits(size) : lightmorph::Size{};
    const double footer = pageControl_ ? control.height + view()->safeAreaInsets().bottom : 0;
    const lightmorph::Rect frame{0, 0, size.width, std::max(0.0, size.height - footer)};
    if (pageControl_) {
        const auto safe = view()->safeAreaInsets();
        pageControl_->setFrame(
            {(size.width + safe.left - safe.right - control.width) / 2,
             frame.size.height,
             control.width,
             control.height}
        );
    }
    if (scrollView_->bounds().size != frame.size) {
        placing_ = true;
        scrollView_->setFrame(frame);
        placing_ = false;
        layoutPages(0);
    }
}

void PageViewController::layoutPages(double offset) {
    if (!scrollView_ || !current_) {
        return;
    }
    const auto size = scrollView_->bounds().size;
    const bool horizontal = orientation_ == Axis::Horizontal;
    double origin = 0;
    double resting = 0;
    placing_ = true;
    for (const auto &page : {before_, current_, after_}) {
        if (!page) {
            continue;
        }
        if (page == current_) {
            resting = origin;
        }
        page->view()->setFrame({horizontal ? origin : 0, horizontal ? 0 : origin, size.width, size.height});
        origin += step();
    }
    const double length = std::max(0.0, origin - spacing_);
    scrollView_->setContentSize(
        horizontal ? lightmorph::Size{length, size.height} : lightmorph::Size{size.width, length}
    );
    setPosition(resting + offset);
    placing_ = false;
}

void PageViewController::loadNeighbors() {
    const auto source = dataSource_.lock();
    if (!scrollView_ || !current_) {
        return;
    }
    const auto previousBefore = before_;
    const auto previousAfter = after_;
    before_ = source ? source->viewControllerBefore(*this, current_) : nullptr;
    after_ = source ? source->viewControllerAfter(*this, current_) : nullptr;
    if (after_ == before_) {
        // Two pages that follow each other in a loop: the one page is after the other.
        before_ = nullptr;
    }
    removePage(previousBefore);
    if (previousAfter != previousBefore) {
        removePage(previousAfter);
    }
    addPage(before_);
    addPage(after_);
}

void PageViewController::setDataSource(const std::shared_ptr<PageViewControllerDataSource> &source) {
    dataSource_ = source;
    reloadData();
}

void PageViewController::reloadData() {
    if (!scrollView_ || animating_) {
        return;
    }
    const double rest = before_ ? step() : 0;
    const double offset = position() - rest;
    loadNeighbors();
    layoutPages(offset);
    updatePageControl();
}

void PageViewController::updatePageControl() {
    const auto source = dataSource_.lock();
    const size_t count = source && orientation_ == Axis::Horizontal ? source->presentationCount(*this) : 0;
    if (count == 0) {
        if (pageControl_) {
            pageControl_->removeFromSuperview();
            pageControl_.reset();
            view()->setNeedsLayout();
        }
        return;
    }
    if (!pageControl_) {
        pageControl_ = std::make_shared<PageControl>();
        const auto weak = std::weak_ptr<Responder>(weak_from_this());
        pageControl_->addAction(
            [weak](const auto &) {
                const auto self = std::static_pointer_cast<PageViewController>(weak.lock());
                if (!self || !self->pageControl_) {
                    return;
                }
                const auto source = self->dataSource_.lock();
                const int shown = source ? static_cast<int>(source->presentationIndex(*self)) : 0;
                const int wanted = self->pageControl_->currentPage();
                const auto page = wanted > shown ? self->after_ : wanted < shown ? self->before_ : nullptr;
                if (page) {
                    self->setViewController(
                        page,
                        wanted > shown ? PageViewControllerNavigationDirection::Forward
                                       : PageViewControllerNavigationDirection::Reverse,
                        true
                    );
                }
            },
            ControlEvent::ValueChanged
        );
        view()->addSubview(pageControl_);
        view()->setNeedsLayout();
    }
    pageControl_->setNumberOfPages(static_cast<int>(count));
    pageControl_->setCurrentPage(static_cast<int>(source->presentationIndex(*this)));
}

void PageViewController::setViewController(
    const std::shared_ptr<ViewController> &controller,
    PageViewControllerNavigationDirection direction,
    bool animated,
    Completion completion
) {
    if (!controller) {
        throw std::invalid_argument("A page view controller shows a controller");
    }
    view();
    if (animating_) {
        // Ends the scroll where it was going.
        setIncoming(after_ ? after_ : before_);
        const double target = after_ ? step() : 0;
        placing_ = true;
        scrollView_->setContentOffset(
            orientation_ == Axis::Horizontal ? lightmorph::Point{target, 0} : lightmorph::Point{0, target}
        );
        placing_ = false;
        settle(true);
    }
    if (controller == current_) {
        if (completion) {
            completion(true);
        }
        return;
    }
    const bool forward = direction == PageViewControllerNavigationDirection::Forward;
    if (animated && current_ && step() > spacing_) {
        auto &side = forward ? after_ : before_;
        auto &other = forward ? before_ : after_;
        const auto previousSide = std::exchange(side, controller);
        const auto previousOther = std::exchange(other, nullptr);
        removePage(previousSide);
        removePage(previousOther);
        addPage(controller);
        layoutPages(0);
        animating_ = true;
        completion_ = std::move(completion);
        const double target = forward ? step() : 0;
        scrollView_->setContentOffset(
            orientation_ == Axis::Horizontal ? lightmorph::Point{target, 0} : lightmorph::Point{0, target},
            true
        );
        return;
    }
    const auto previous = std::exchange(current_, controller);
    const auto state = appearanceState();
    const bool visible = state == AppearanceState::Appeared;
    if (previous && visible) {
        previous->beginAppearanceTransition(false, false);
    }
    if (before_ == controller) {
        before_.reset();
    }
    if (after_ == controller) {
        after_.reset();
    }
    addPage(controller);
    if (visible) {
        controller->beginAppearanceTransition(true, false);
    }
    removePage(previous);
    if (previous && visible) {
        previous->endAppearanceTransition();
    }
    loadNeighbors();
    layoutPages(0);
    updatePageControl();
    if (visible) {
        controller->endAppearanceTransition();
    }
    if (completion) {
        completion(true);
    }
}

void PageViewController::setIncoming(const std::shared_ptr<ViewController> &controller) {
    if (incoming_ == controller) {
        return;
    }
    const auto previous = std::exchange(incoming_, controller);
    const auto delegate = delegate_.lock();
    if (dragged_ && controller && delegate) {
        delegate->willTransitionTo(*this, controller);
    }
    if (appearanceState() != AppearanceState::Appeared) {
        return;
    }
    if (previous && previous != current_) {
        previous->beginAppearanceTransition(false, true);
        previous->endAppearanceTransition();
    }
    if (controller) {
        controller->beginAppearanceTransition(true, true);
        if (!previous) {
            current_->beginAppearanceTransition(false, true);
        }
    }
}

void PageViewController::scrollViewDidScroll(ScrollView &) {
    if (placing_ || !current_) {
        return;
    }
    const double offset = position() - (before_ ? step() : 0);
    if (std::abs(offset) < 0.5) {
        return;
    }
    if (const auto &page = offset > 0 ? after_ : before_) {
        setIncoming(page);
    }
}

void PageViewController::scrollViewWillBeginDragging(ScrollView &) {
    // A page that a drag catches on its way in becomes the current one, so that the next can follow.
    if (incoming_) {
        settle();
    }
    dragged_ = true;
}

void PageViewController::scrollViewDidEndDragging(ScrollView &, bool willDecelerate) {
    if (!willDecelerate) {
        settle();
    }
}

void PageViewController::scrollViewDidEndDecelerating(ScrollView &) {
    settle();
}

void PageViewController::scrollViewDidEndScrollingAnimation(ScrollView &) {
    settle();
}

void PageViewController::settle(bool interrupted) {
    if (placing_) {
        return;
    }
    const bool animated = std::exchange(animating_, false);
    const bool dragged = std::exchange(dragged_, false);
    const auto previous = current_;
    double offset = position() - (before_ ? step() : 0);
    const bool completed = incoming_ && std::abs(offset) > step() / 2;
    const auto incoming = std::exchange(incoming_, nullptr);
    std::shared_ptr<ViewController> outOfReach;
    if (completed) {
        const bool forward = incoming == after_;
        current_ = incoming;
        (forward ? after_ : before_).reset();
        outOfReach = std::exchange(forward ? before_ : after_, previous);
        offset += forward ? -step() : step();
    }
    if (incoming && appearanceState() == AppearanceState::Appeared) {
        if (!completed) {
            incoming->beginAppearanceTransition(false, true);
            previous->beginAppearanceTransition(true, true);
        }
        previous->endAppearanceTransition();
        incoming->endAppearanceTransition();
    }
    if (completed || animated) {
        removePage(outOfReach);
        loadNeighbors();
        layoutPages(offset);
        updatePageControl();
    }
    if (incoming && dragged) {
        if (const auto delegate = delegate_.lock()) {
            delegate->didFinishTransitionFrom(*this, previous, completed);
        }
    }
    if (const auto completion = std::exchange(completion_, nullptr)) {
        completion(completed && !interrupted);
    }
}
} // namespace morphglass
