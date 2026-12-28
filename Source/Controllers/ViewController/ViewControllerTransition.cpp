//
//  Created by ktiays on 2026/9/22.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Morphglass/Controllers/ViewController.h"
#include "Morphglass/Controllers/AlertController/AlertController.h"
#include "Morphglass/Controllers/Presentation/PopoverPresentationController.h"
#include "Morphglass/Controllers/Presentation/SheetPresentationController.h"
#include "Morphglass/Controllers/Transition/TransitioningDelegate.h"
#include "Morphglass/Controllers/Transition/TransitionCoordinator.h"
#include "Source/Application/Internal/TelevisionMeasures.h"
#include "Source/Menus/ContextMenu/Internal/ContextMenuView.h"
#include "Source/Controllers/Transition/Internal/TransitionView.h"
#include "Source/Controllers/Transition/Internal/DefaultTransitionAnimator.h"
#include "Source/Controllers/Transition/Internal/ZoomTransitionAnimator.h"
#include "Morphglass/Application/Window.h"
#include <algorithm>
#include "Source/Controllers/Transition/Internal/TransitionRequest.h"
#include <cmath>
#include <stdexcept>

namespace morphglass {
namespace {
class PreparationScope {
    public:
    explicit PreparationScope(bool &busy) : busy_(busy) {
        busy_ = true;
    }

    ~PreparationScope() {
        if (active_) {
            busy_ = false;
        }
    }

    void release() {
        busy_ = false;
        active_ = false;
    }

    private:
    bool &busy_;
    bool active_ = true;
};

struct ViewState {
    std::shared_ptr<View> view_;
    lightmorph::Rect bounds_;
    lightmorph::Point center_;
    std::weak_ptr<View> superview_;
    lightmorph::Size room_;
    lightmorph::Transform3D transform_;
    double alpha_;
    bool interaction_;

    explicit ViewState(std::shared_ptr<View> value)
        : view_(std::move(value)), bounds_(view_->bounds()), center_(view_->center()),
          superview_(view_->superview()), transform_(view_->transform()), alpha_(view_->alpha()),
          interaction_(view_->isUserInteractionEnabled()) {
        if (const auto superview = superview_.lock()) {
            room_ = superview->bounds().size;
        }
    }

    void restore() const {
        view_->setTransform(transform_);
        view_->setAlpha(alpha_);
        view_->setUserInteractionEnabled(interaction_);
        // What is around it was resized meanwhile, as a window is, and gave it a new place.
        const auto superview = view_->superview();
        if (superview && superview == superview_.lock() && superview->bounds().size != room_) {
            return;
        }
        // The bounds' origin is the view's own state (a scroll view's content offset, which its inset
        // changes move while it is off screen), not something a transition animates; only the size
        // returns.
        auto bounds = view_->bounds();
        bounds.size = bounds_.size;
        view_->setBounds(bounds);
        view_->setCenter(center_);
    }
};

lightmorph::Rect frameOf(const std::shared_ptr<View> &view) {
    const auto bounds = view->bounds();

    const auto anchor = view->outermostLayer()->anchorPoint();

    const auto position = view->center();

    return {
        position.x - bounds.size.width * anchor.x,
        position.y - bounds.size.height * anchor.y,
        bounds.size.width,
        bounds.size.height
    };
}

size_t indexOf(const std::shared_ptr<View> &parent, const std::shared_ptr<View> &view) {
    const auto children = parent->subviews();

    return std::distance(children.begin(), std::find(children.begin(), children.end(), view));
}
} // namespace

std::shared_ptr<TransitionContext> ViewController::prepareTransition(
    const std::shared_ptr<ViewController> &from,
    const std::shared_ptr<ViewController> &to,
    const std::shared_ptr<TransitionView> &container,
    const std::shared_ptr<View> &fromView,
    const std::shared_ptr<View> &toView,
    bool animated,
    TransitionOperation operation,
    std::shared_ptr<AnimatedTransitioning> animator,
    std::shared_ptr<InteractiveTransitioning> interactor
) {
    auto context = std::shared_ptr<TransitionContext>(new TransitionContext());

    context->from_ = from;
    context->to_ = to;
    context->fromView_ = fromView;
    context->toView_ = toView;
    context->container_ = container;
    context->containerBounds_ = container->bounds();

    context->fromInitial_ = frameOf(fromView);

    context->toInitial_ = frameOf(toView);

    context->fromFinal_ = context->fromInitial_;
    context->toFinal_ = context->toInitial_;
    context->operation_ = operation;
    context->animated_ = animated;
    auto request = std::make_shared<TransitionRequest>();

    request->animator_ = animator ? std::move(animator) : std::make_shared<DefaultTransitionAnimator>();

    request->interactor_ = animated ? std::move(interactor) : nullptr;
    context->animator_ = request->animator_;
    context->interactor_ = request->interactor_;

    context->coordinator_ = std::make_shared<TransitionCoordinator>();

    context->coordinator_->context_ = context;
    container->context_ = context;
    request->context_ = context;
    transitionRequest_ = request;
    from->coordinator_ = context->coordinator_;
    to->coordinator_ = context->coordinator_;
    return context;
}

void ViewController::runTransition(
    const std::shared_ptr<TransitionContext> &context,
    bool fromAppearance,
    bool toAppearance,
    Completion hierarchyCompletion,
    Completion completion,
    std::function<void()> willBegin
) {
    const auto from = context->from_.lock();

    const auto to = context->to_.lock();

    transitionBusy_ = true;
    from->transitionBusy_ = true;
    to->transitionBusy_ = true;
    context->didComplete_ = std::move(completion);

    const ViewState fromState(context->fromView_);

    const ViewState toState(context->toView_);

    const auto owner =
        std::weak_ptr<ViewController>(std::static_pointer_cast<ViewController>(shared_from_this()));
    context->completion_ = [owner,
                            weakFrom = std::weak_ptr(from),
                            weakTo = std::weak_ptr(to),
                            weakContext = std::weak_ptr(context),
                            fromState,
                            toState,
                            fromAppearance,
                            toAppearance,
                            hierarchyCompletion = std::move(hierarchyCompletion)](bool success) {
        auto ownerController = owner.lock();
        auto fromController = weakFrom.lock();
        auto toController = weakTo.lock();
        auto current = weakContext.lock();
        fromState.restore();
        toState.restore();
        if (!ownerController || !fromController || !toController) {
            return;
        }
        hierarchyCompletion(success);
        ownerController->viewControllerTransitionWillComplete(*current, success);
        if (!success) {
            if (fromAppearance && fromController->appearanceDepth_) {
                fromController->beginAppearanceTransition(true, current->isAnimated());
            }
            if (toAppearance && toController->appearanceDepth_) {
                toController->beginAppearanceTransition(false, current->isAnimated());
            }
        }
        if (fromAppearance && fromController->appearanceDepth_) {
            fromController->endAppearanceTransition();
        }
        if (toAppearance && toController->appearanceDepth_) {
            toController->endAppearanceTransition();
        }
        fromController->beingDismissed_ = false;
        toController->beingPresented_ = false;
        fromController->coordinator_.reset();
        toController->coordinator_.reset();
        ownerController->transitionRequest_.reset();
        ownerController->coordinator_.reset();
        ownerController->transitionBusy_ = false;
        fromController->transitionBusy_ = false;
        toController->transitionBusy_ = false;
    };
    context->fromInteraction_ = context->fromView_->isUserInteractionEnabled();

    context->toInteraction_ = context->toView_->isUserInteractionEnabled();

    try {
        context->initiallyInteractive_ =
            transitionRequest_->interactor_ && transitionRequest_->interactor_->wantsInteractiveStart();
        if (!context->initiallyInteractive()) {
            context->fromView_->setUserInteractionEnabled(false);
            context->toView_->setUserInteractionEnabled(false);
        }
        context->duration_ =
            context->isAnimated() ? transitionRequest_->animator_->transitionDuration(*context) : 0;
        if (!std::isfinite(context->duration_) || context->duration_ < 0) {
            throw std::invalid_argument("Invalid transition duration");
        }
        if (willBegin) {
            willBegin();
        }
        if (context->isCompleted()) {
            return;
        }
        if (fromAppearance) {
            from->beginAppearanceTransition(false, context->isAnimated());
        }
        if (context->isCompleted()) {
            return;
        }
        if (toAppearance) {
            to->beginAppearanceTransition(true, context->isAnimated());
        }
        if (context->isCompleted()) {
            return;
        }
        context->containerView()->layoutIfNeeded();
        if (context->isCompleted()) {
            return;
        }
        viewControllerTransitionWillBegin(*context);
        context->start();
    } catch (...) {
        if (!context->isCompleted()) {
            context->completeTransition(false);
        }
        throw;
    }
}

void ViewController::setPreferredTransition(std::optional<ZoomTransition> transition) {
    if (transition && !transition->sourceView) {
        throw std::invalid_argument("A zoom needs a way to find the view it grows from");
    }
    preferredTransition_ = std::move(transition);
    if (!preferredTransition_ && zoomInteraction_) {
        zoomInteraction_->detach();
        zoomInteraction_.reset();
    }
}

std::shared_ptr<AnimatedTransitioning> ViewController::preferredAnimator(bool opens) {
    const auto source = preferredTransition_ ? preferredTransition_->sourceView(*this) : nullptr;
    if (!source) {
        return nullptr;
    }
    if (!zoomInteraction_) {
        zoomInteraction_ = std::make_shared<detail::ZoomInteraction>(
            std::static_pointer_cast<ViewController>(shared_from_this())
        );
    }
    zoomInteraction_->attach(view());
    auto animator = std::make_shared<detail::ZoomTransitionAnimator>(*preferredTransition_, source, opens);
    zoomInteraction_->setAnimator(animator);
    return animator;
}

std::shared_ptr<InteractiveTransitioning> ViewController::preferredInteractor() const {
    return zoomInteraction_ && zoomInteraction_->isStarting() ? zoomInteraction_ : nullptr;
}

void ViewController::present(
    const std::shared_ptr<ViewController> &controller, bool animated, Completion completion
) {
    const auto source = std::static_pointer_cast<ViewController>(shared_from_this());

    auto presenter = source;
    while (!presenter->definesPresentationContext()) {
        const auto parent = presenter->parentViewController();
        if (!parent) {
            break;
        }
        presenter = parent;
    }
    presenter->presentFrom(controller, animated, std::move(completion), source);
}

void ViewController::presentFrom(
    const std::shared_ptr<ViewController> &controller,
    bool animated,
    Completion completion,
    const std::shared_ptr<ViewController> &source
) {
    const auto presenter = std::static_pointer_cast<ViewController>(shared_from_this());

    const auto coordinator = coordinator_.lock();
    if (controller && coordinator && presented_ && presented_->beingDismissed_ &&
        presented_->presentation_->isPassthrough()) {
        // The press that closes one may be the one that opens the next.
        coordinator->animateAlongsideTransition(
            {},
            [weak = std::weak_ptr(presenter), controller, animated, completion, source](
                const TransitionContext &
            ) {
                if (const auto presenter = weak.lock()) {
                    presenter->presentFrom(controller, animated, completion, source);
                }
            }
        );
        return;
    }
    if (controller && (isTransitioning() || presented_ || controller->isTransitioning())) {
        if (completion) {
            completion(false);
        }
        return;
    }
    if (!controller || controller == presenter || controller->parentViewController() ||
        controller->presentingViewController() || controller->presentedViewController() ||
        controller->window() || !window() || window()->isHidden()) {
        throw std::logic_error(
            "Presentation requires an attached visible presenter and an unowned destination"
        );
    }
    PreparationScope preparingPresenter(transitionBusy_);

    controller->view();

    PreparationScope preparingDestination(controller->transitionBusy_);

    auto presentingView = view();
    // What a sheet or a popover presents covers the window, not the sheet.
    const bool floats = presentation_ && presentation_->container_ && !presentation_->hidesPresenter_;
    const auto beneath = floats ? std::static_pointer_cast<View>(presentation_->container_) : presentingView;

    auto parent = beneath->superview();

    if (!parent) {
        throw std::logic_error("Presenter view must be attached");
    }
    auto delegate = controller->delegate_.lock();

    auto style = controller->modalPresentationStyle();
    if (const auto popover = controller->popoverPresentationController();
        popover && (!popover->sourceView() || detail::isTelevision(traitCollection())) &&
        std::dynamic_pointer_cast<AlertController>(controller)) {
        // An action sheet that comes out of nothing is in the middle, as an alert. So is any of a television.
        style = PresentationStyle::Custom;
    }
    auto presentation =
        style == PresentationStyle::Custom && delegate
            ? delegate->presentationControllerForPresentedController(controller, presenter, source)
            : nullptr;
    if (!presentation) {
        // A sheet style presents with the presentation controller the presented controller made for it.
        presentation = controller->presentationController();
        if (presentation) {
            if (const auto popover = std::dynamic_pointer_cast<PopoverPresentationController>(presentation);
                popover && !std::dynamic_pointer_cast<AlertController>(controller) &&
                (detail::isTelevision(traitCollection()) ||
                 (popover->adaptsToSheet() &&
                  traitCollection().horizontalSizeClass == UserInterfaceSizeClass::Compact))) {
                auto sheet = std::make_shared<SheetPresentationController>(
                    controller, presenter, PresentationStyle::PageSheet
                );
                controller->prepareSheet(*sheet);
                if (const auto &configure = popover->sheetConfiguration()) {
                    configure(*sheet);
                }
                presentation = std::move(sheet);
            }
            presentation->presenting_ = presenter;
        } else {
            presentation = std::make_shared<PresentationController>(controller, presenter, style);
        }
    }
    if (presentation->presentedViewController() != controller ||
        presentation->presentingViewController() != presenter) {
        throw std::invalid_argument("Presentation controller endpoints do not match");
    }
    auto content = presentation->presentedView();

    if (!content || content->superview()) {
        throw std::invalid_argument("Presented view must be detached");
    }
    auto animator = delegate
                        ? delegate->animationControllerForPresentedController(controller, presenter, source)
                        : nullptr;
    auto interactor =
        delegate && animator ? delegate->interactionControllerForPresentation(animator) : nullptr;
    if (!animator && (style == PresentationStyle::FullScreen || style == PresentationStyle::OverFullScreen)) {
        animator = controller->preferredAnimator(true);
    }
    if (!animator) {
        animator = presentation->preferredAnimationController(true);
    }
    const bool hidePresenter = !floats && presentation->shouldRemovePresentersView();
    presentation->hidesPresenter_ = hidePresenter;

    const ViewState unpresentedState(content);

    auto container = std::make_shared<TransitionView>();

    presentation->container_ = container;
    presentation->beneath_ = beneath;
    presentation->originalSuperview_ = parent;
    presentation->originalIndex_ = indexOf(parent, beneath);

    presentation->originalPresenterFrame_ = frameOf(presentingView);

    container->presentation_ = presentation;
    container->setFrame(parent->bounds());

    content->setFrame(presentation->frameOfPresentedViewInContainerView());

    // Over a menu that is still closing: what is chosen in it comes out of it.
    size_t index = presentation->originalIndex_ + 1;
    for (const auto &siblings = parent->subviews(); index < siblings.size(); ++index) {
        const auto menu = std::dynamic_pointer_cast<detail::contextMenu::ContextMenuView>(siblings[index]);
        if (!menu || !menu->isDismissing()) {
            break;
        }
    }
    parent->insertSubview(container, index);

    if (hidePresenter) {
        container->addSubview(presentingView);
        presentingView->setFrame(container->bounds());
    }
    container->addSubview(content);

    presented_ = controller;
    controller->presenting_ = presenter;
    controller->presentation_ = presentation;
    controller->temporaryPresentation_.reset();
    controller->beingPresented_ = true;
    setNeedsUpdateOfHomeIndicatorAutoHidden();
    setNeedsStatusBarAppearanceUpdate();
    auto context = prepareTransition(
        presenter,
        controller,
        container,
        presentingView,
        content,
        animated,
        TransitionOperation::Present,
        animator,
        interactor
    );
    const auto weakPresenter = std::weak_ptr(presenter);

    const auto weakPresented = std::weak_ptr(controller);

    auto hierarchy = [weakPresenter,
                      weakPresented,
                      presentation,
                      container,
                      presentingView,
                      content,
                      hidePresenter,
                      unpresentedState](bool success) {
        auto presenter = weakPresenter.lock();
        auto presented = weakPresented.lock();
        if (success) {
            content->setFrame(presentation->frameOfPresentedViewInContainerView());
            if (hidePresenter) {
                presentingView->removeFromSuperview();
            }
        } else {
            if (hidePresenter) {
                if (auto parent = presentation->originalSuperview_.lock()) {
                    parent->insertSubview(
                        presentingView, std::min(presentation->originalIndex_, parent->subviews().size())
                    );
                    presentingView->setFrame(parent->bounds());
                }
            }
            content->removeFromSuperview();
            unpresentedState.restore();
            container->removeFromSuperview();
            presentation->updateTintBeneath(false, false);
            if (presenter) {
                presenter->presented_.reset();
                presenter->setNeedsUpdateOfHomeIndicatorAutoHidden();
                presenter->setNeedsStatusBarAppearanceUpdate();
            }
            if (presented) {
                presented->presenting_.reset();
                presented->presentation_.reset();
            }
        }
        presentation->presentationTransitionDidEnd(success);
    };
    preparingPresenter.release();

    preparingDestination.release();

    runTransition(
        context, hidePresenter, true, std::move(hierarchy), std::move(completion), [presentation, animated] {
            presentation->presentationTransitionWillBegin();
            presentation->updateTintBeneath(true, animated);
            if (presentation->shouldContinueTouchesOnTargetViewController()) {
                if (const auto view = presentation->customViewForTouchContinuation()) {
                    if (const auto window = view->window()) {
                        window->performTouchContinuation(view);
                    }
                }
            }
        }
    );
}

void ViewController::dismiss(bool animated, Completion completion) {
    const auto self = std::static_pointer_cast<ViewController>(shared_from_this());

    if (!presented_) {
        if (auto presenter = presenting_.lock()) {
            presenter->dismiss(animated, std::move(completion));
            return;
        }
        if (auto parent = parent_.lock()) {
            parent->dismiss(animated, std::move(completion));
            return;
        }
        if (completion) {
            completion(true);
        }
        return;
    }
    if (isTransitioning() || presented_->isTransitioning()) {
        if (completion) {
            completion(false);
        }
        return;
    }
    PreparationScope preparing(transitionBusy_);

    std::vector<std::shared_ptr<ViewController>> chain;
    for (auto current = presented_; current; current = current->presented_) {
        chain.push_back(current);
    }
    auto dismissed = chain.back();

    auto presentation = chain.front()->presentation_;
    auto originalContainer = presentation->container_;
    auto parent = presentation->originalSuperview_.lock();

    if (!parent) {
        throw std::logic_error("Presentation host no longer exists");
    }
    auto delegate = dismissed->delegate_.lock();

    auto animator = delegate ? delegate->animationControllerForDismissedController(dismissed) : nullptr;
    auto interactor = delegate && animator ? delegate->interactionControllerForDismissal(animator) : nullptr;
    const auto style = dismissed->modalPresentationStyle();
    if (!animator && chain.size() == 1 &&
        (style == PresentationStyle::FullScreen || style == PresentationStyle::OverFullScreen)) {
        animator = dismissed->preferredAnimator(false);
        interactor = animator ? dismissed->preferredInteractor() : nullptr;
    }
    if (!animator) {
        animator = presentation->preferredAnimationController(false);
    }
    const bool multiple = chain.size() > 1;
    auto container = multiple ? std::make_shared<TransitionView>() : originalContainer;
    std::shared_ptr<View> fromView = multiple ? std::make_shared<View>() : presentation->presentedView();
    auto toView = view();

    const bool revealPresenter = presentation->hidesPresenter_;

    if (multiple) {
        const auto index = indexOf(parent, originalContainer);
        container->setFrame(originalContainer->bounds());
        parent->insertSubview(container, index);
        fromView->setFrame(container->bounds());
        container->addSubview(fromView);
        // All of them leave together.
        for (const auto &controller : chain) {
            fromView->addSubview(controller->presentation_->container_);
        }
    }
    if (revealPresenter) {
        container->insertSubview(toView, 0);
        toView->setFrame(container->bounds());
    }
    auto context = prepareTransition(
        dismissed,
        self,
        container,
        fromView,
        toView,
        animated,
        TransitionOperation::Dismiss,
        animator,
        interactor
    );
    std::vector<std::shared_ptr<ViewController>> otherVisible;
    for (const auto &controller : chain) {
        controller->beingDismissed_ = true;
        controller->transitionBusy_ = true;
        controller->coordinator_ = context->coordinator_;
        if (controller != dismissed && controller->appearanceState() == AppearanceState::Appeared) {
            otherVisible.push_back(controller);
        }
    }
    const auto weakSelf = std::weak_ptr(self);

    auto hierarchy = [weakSelf,
                      chain,
                      otherVisible,
                      presentation,
                      container,
                      fromView,
                      toView,
                      revealPresenter,
                      multiple,
                      animated](bool success) {
        if (success) {
            if (revealPresenter) {
                if (auto parent = presentation->originalSuperview_.lock()) {
                    parent->insertSubview(
                        toView, std::min(presentation->originalIndex_, parent->subviews().size())
                    );
                    toView->setFrame(parent->bounds());
                }
            }
            for (auto it = chain.rbegin(); it != chain.rend(); ++it) {
                auto currentPresentation = (*it)->presentation_;
                currentPresentation->presentedView()->removeFromSuperview();
                currentPresentation->container_->removeFromSuperview();
                currentPresentation->dismissalTransitionDidEnd(true);
                (*it)->presented_.reset();
                (*it)->presenting_.reset();
                (*it)->presentation_.reset();
            }
            container->removeFromSuperview();
            if (auto presenter = weakSelf.lock()) {
                presenter->presented_.reset();
                presenter->setNeedsUpdateOfHomeIndicatorAutoHidden();
                presenter->setNeedsStatusBarAppearanceUpdate();
            }
        } else {
            if (revealPresenter) {
                toView->removeFromSuperview();
            }
            if (multiple) {
                for (const auto &controller : chain) {
                    const auto &returned = controller->presentation_;
                    if (const auto parent = returned->originalSuperview_.lock()) {
                        parent->insertSubview(
                            returned->container_,
                            std::min(returned->originalIndex_ + 1, parent->subviews().size())
                        );
                    }
                }
                container->removeFromSuperview();
            }
            for (const auto &controller : chain) {
                auto currentPresentation = controller->presentation_;
                currentPresentation->presentedView()->setFrame(
                    currentPresentation->frameOfPresentedViewInContainerView()
                );
                currentPresentation->dismissalTransitionDidEnd(false);
                currentPresentation->updateTintBeneath(true, animated);
            }
        }
        for (const auto &controller : otherVisible) {
            if (controller->appearanceDepth_) {
                if (!success) {
                    controller->beginAppearanceTransition(true, animated);
                }
                controller->endAppearanceTransition();
            }
        }
        for (const auto &controller : chain) {
            if (controller != chain.back()) {
                controller->beingDismissed_ = false;
                controller->transitionBusy_ = false;
                controller->coordinator_.reset();
            }
        }
    };
    preparing.release();

    runTransition(
        context,
        true,
        revealPresenter,
        std::move(hierarchy),
        std::move(completion),
        [chain, otherVisible, animated] {
            for (const auto &controller : chain) {
                controller->presentation_->dismissalTransitionWillBegin();
                controller->presentation_->updateTintBeneath(false, animated);
            }
            for (const auto &controller : otherVisible) {
                controller->beginAppearanceTransition(false, animated);
            }
        }
    );
}

void ViewController::transition(
    const std::shared_ptr<ViewController> &from,
    const std::shared_ptr<ViewController> &to,
    bool animated,
    std::shared_ptr<AnimatedTransitioning> animator,
    std::shared_ptr<InteractiveTransitioning> interactor,
    Completion completion,
    TransitionOperation operation
) {
    if (!from || !to || from == to || from->parentViewController().get() != this ||
        to->parentViewController().get() != this || isTransitioning() || from->isTransitioning() ||
        to->isTransitioning() || from->presented_ || to->presented_) {
        throw std::invalid_argument("A container transition requires two idle child controllers");
    }
    auto host = transitionContainerView();

    animated = animated && window() && !window()->isHidden() && appearance_ == AppearanceState::Appeared;
    auto fromView = from->view();

    auto toView = to->view();

    if (fromView->superview() != host || toView->superview()) {
        throw std::logic_error("Source must be attached to the container and destination detached");
    }
    const size_t index = indexOf(host, fromView);

    const auto originalFrame = frameOf(fromView);

    auto container = std::dynamic_pointer_cast<TransitionView>(host);

    const bool persistentContainer = bool(container);

    if (!container) {
        container = std::make_shared<TransitionView>();
        container->setFrame(originalFrame);
        host->insertSubview(container, index);
        container->addSubview(fromView);
    }
    fromView->setFrame(container->childFrame_ ? container->childFrame_(from) : container->bounds());

    toView->setFrame(container->childFrame_ ? container->childFrame_(to) : container->bounds());

    container->addSubview(toView);

    if (operation == TransitionOperation::Pop) {
        container->insertSubview(toView, 0);
    }
    auto context = prepareTransition(
        from, to, container, fromView, toView, animated, operation, std::move(animator), std::move(interactor)
    );
    coordinator_ = context->coordinator_;
    auto hierarchy = [host, container, fromView, toView, index, originalFrame, persistentContainer, from, to](
                         bool success
                     ) {
        if (persistentContainer) {
            (success ? fromView : toView)->removeFromSuperview();
            (success ? toView : fromView)
                ->setFrame(
                    container->childFrame_ ? container->childFrame_(success ? to : from) : container->bounds()
                );
            return;
        }
        fromView->removeFromSuperview();
        toView->removeFromSuperview();
        auto visible = success ? toView : fromView;
        host->insertSubview(visible, std::min(index, host->subviews().size()));
        visible->setFrame(originalFrame);
        container->removeFromSuperview();
    };
    const bool visible = appearance_ == AppearanceState::Appeared;
    runTransition(context, visible, visible, std::move(hierarchy), std::move(completion));
}
} // namespace morphglass
