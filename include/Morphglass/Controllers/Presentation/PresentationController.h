//
//  Created by ktiays on 2026/9/22.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Morphglass/Controllers/Transition/TransitionTypes.h"
#include "Morphglass/Views/View/View.h"
#include <functional>

namespace morphglass {
class ViewController;
class TransitionView;
class AnimatedTransitioning;

// Lives throughout presentation, including the interval between transitions.
class PresentationController : public std::enable_shared_from_this<PresentationController> {
    public:
    PresentationController(
        std::shared_ptr<ViewController> presented,
        std::shared_ptr<ViewController> presenting,
        PresentationStyle style = PresentationStyle::Custom
    );

    virtual ~PresentationController() = default;

    std::shared_ptr<ViewController> presentedViewController() const {
        return presented_.lock();
    }

    std::shared_ptr<ViewController> presentingViewController() const {
        return presenting_.lock();
    }

    std::shared_ptr<View> containerView() const;

    virtual std::shared_ptr<View> presentedView() const;

    virtual lightmorph::Rect frameOfPresentedViewInContainerView() const;

    virtual bool shouldRemovePresentersView() const;

    virtual void presentationTransitionWillBegin() {}

    virtual void presentationTransitionDidEnd(bool completed) {}

    virtual void dismissalTransitionWillBegin() {}

    virtual void dismissalTransitionDidEnd(bool completed) {}

    // Escape was pressed while it is in front, which means what a tap outside does. False when that is
    // nothing.
    virtual bool dismissForEscape() {
        return false;
    }

    // Makes a change to what is presented that may alter its preferredContentSize, and goes to the new size.
    // Popovers and sheets animate to it.
    virtual void changePreferredContentSize(const std::function<void()> &change);

    virtual void containerViewWillLayoutSubviews() {}

    virtual void containerViewDidLayoutSubviews() {}

    virtual std::shared_ptr<AnimatedTransitioning> preferredAnimationController(bool presenting) {
        return nullptr;
    }

    // Whether what is beneath still gets the touches outside the presented view, as beneath a popover.
    virtual bool isPassthrough() const {
        return false;
    }

    // Whether the tint of what is beneath loses its color meanwhile, as under what dims it on iOS. Views that
    // must keep theirs can have the Normal mode.
    virtual bool dimsTint() const {
        return false;
    }

    // Whether the touches held when the presentation begins continue into customViewForTouchContinuation.
    // False by default.
    bool shouldContinueTouchesOnTargetViewController() const {
        return shouldContinueTouchesOnTargetViewController_;
    }

    void setShouldContinueTouchesOnTargetViewController(bool continues) {
        shouldContinueTouchesOnTargetViewController_ = continues;
    }

    std::shared_ptr<View> customViewForTouchContinuation() const {
        return customViewForTouchContinuation_.lock();
    }

    void setCustomViewForTouchContinuation(const std::shared_ptr<View> &view) {
        customViewForTouchContinuation_ = view;
    }

    protected:
    // Takes the color of the tint beneath while it is presented and dimsTint says so, and gives it back.
    void updateTintBeneath(bool presented, bool animated);

    std::shared_ptr<View> viewBeneath() const {
        return beneath_.lock();
    }

    private:
    friend class ViewController;
    std::weak_ptr<View> beneath_;
    bool tintDimmed_ = false;
    std::weak_ptr<ViewController> presented_;
    std::weak_ptr<ViewController> presenting_;
    std::shared_ptr<TransitionView> container_;
    std::weak_ptr<View> originalSuperview_;
    size_t originalIndex_ = 0;
    // Whether the presenter's view left the window, as beneath a full screen.
    bool hidesPresenter_ = false;
    lightmorph::Rect originalPresenterFrame_;
    PresentationStyle style_;
    bool shouldContinueTouchesOnTargetViewController_ = false;
    std::weak_ptr<View> customViewForTouchContinuation_;
};
} // namespace morphglass
