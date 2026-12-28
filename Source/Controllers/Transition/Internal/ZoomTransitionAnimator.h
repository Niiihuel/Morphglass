//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Animation/Spring.h"
#include "Morphglass/Controllers/Transition/AnimatedTransitioning.h"
#include "Morphglass/Controllers/Transition/PercentDrivenInteractiveTransition.h"
#include "Morphglass/Controllers/Transition/ZoomTransition.h"
#include "Morphglass/Gestures/PanGestureRecognizer/PanGestureRecognizer.h"
#include <memory>
#include <optional>

namespace morphglass::detail {
class PointerEffectPlatterView;

// The page travels in a card between the frame of its source and its own. The source is seen on the card
// while it is small.
class ZoomTransitionAnimator final : public AnimatedTransitioning {
    public:
    ZoomTransitionAnimator(ZoomTransition transition, std::shared_ptr<View> source, bool opens)
        : transition_(std::move(transition)), source_(std::move(source)), opens_(opens) {}

    double transitionDuration(const TransitionContext &context) const override;

    void animateTransition(const std::shared_ptr<TransitionContext> &context) override;

    // The card goes with a finger.
    void drag(lightmorph::Point translation, bool shrinks = true);

    // It goes on from there. Returns the speed that takes the spring's time from the progress of the context.
    double release(bool finishes, double progress, lightmorph::Point velocity);

    private:
    // Where the card is, from the source at 0 to the whole page at 1.
    struct Placement {
        lightmorph::Rect rect;
        double radius = 0;
        double openness = 0;
        // How much of the page shows in place of the source.
        double page = 0;
        // Where the part of the page that is aligned with the source is.
        lightmorph::Rect aligned;
    };

    static Placement interpolated(const Placement &from, const Placement &to, double fraction);

    Placement closed() const;

    Placement opened() const;

    void apply(const Placement &placement);

    void animate(double progress);

    void finish(bool completed);

    ZoomTransition transition_;
    std::shared_ptr<View> source_;
    // The controller whose safe area is held as it is at the end, as the card moves all over the container.
    std::shared_ptr<ViewController> held_;
    bool opens_;
    std::weak_ptr<TransitionContext> context_;
    std::shared_ptr<View> page_;
    std::shared_ptr<View> under_;
    std::shared_ptr<View> dimming_;
    std::shared_ptr<View> card_;
    std::shared_ptr<PointerEffectPlatterView> thumbnail_;
    lightmorph::Rect sourceRect_;
    // In the page.
    std::optional<lightmorph::Rect> alignment_;
    double sourceRadius_ = 0;
    // What plays: between two places, while the progress of the context goes between two values.
    Placement from_;
    Placement to_;
    Placement shown_;
    double startProgress_ = 0;
    double endProgress_ = 1;
    double velocity_ = 0;
    bool dragging_ = false;
};

// The drag that takes a zoomed controller back.
class ZoomInteraction final : public PercentDrivenInteractiveTransition,
                              public GestureRecognizerDelegate,
                              public std::enable_shared_from_this<ZoomInteraction> {
    public:
    explicit ZoomInteraction(std::weak_ptr<ViewController> controller) : controller_(std::move(controller)) {}

    ~ZoomInteraction() override;

    void attach(const std::shared_ptr<View> &view);

    void detach();

    // Whether the transition that is being prepared is the one of the drag.
    bool isStarting() const {
        return starting_;
    }

    void setAnimator(const std::shared_ptr<ZoomTransitionAnimator> &animator) {
        animator_ = animator;
    }

    void startInteractiveTransition(const std::shared_ptr<TransitionContext> &context) override;

    bool gestureRecognizerShouldBegin(const GestureRecognizer &recognizer) override;

    // Scrolling waits until the drag is known not to be this one.
    bool
    shouldBeRequiredToFailBy(const GestureRecognizer &recognizer, const GestureRecognizer &other) override;

    private:
    void handlePan(PanGestureRecognizer &pan);

    // How far a drag takes the controller away, in its view.
    double distance(lightmorph::Point translation) const;

    std::weak_ptr<ViewController> controller_;
    std::shared_ptr<PanGestureRecognizer> pan_;
    std::weak_ptr<ZoomTransitionAnimator> animator_;
    std::weak_ptr<TransitionContext> context_;
    bool starting_ = false;
};
} // namespace morphglass::detail
