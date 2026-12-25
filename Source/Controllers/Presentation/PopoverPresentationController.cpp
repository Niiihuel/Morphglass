//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "UiUi/Controllers/Presentation/PopoverPresentationController.h"
#include "UiUi/Animation/Spring.h"
#include "UiUi/Animation/ViewAnimation/ViewAnimation.h"
#include "UiUi/Controllers/AlertController/AlertController.h"
#include "UiUi/Controllers/Transition/AnimatedTransitioning.h"
#include "UiUi/Controllers/Transition/TransitionContext.h"
#include "UiUi/Controllers/ViewController.h"
#include "UiUi/Gestures/TapGestureRecognizer/TapGestureRecognizer.h"
#include "UiUi/Views/VisualEffectView/VisualEffectView.h"
#include "UiUi/VisualEffects/GlassEffect.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace uiui {
namespace {
constexpr double cornerRadius = 26;
// Between the source and the popover.
constexpr double sourceGap = 8;
constexpr ipr::Size defaultSize{320, 480};
// Measured from UIKit in iOS 26.2: the popover grows out of the source's edge from almost nothing, and from
// the same length whatever its own, while it appears.
constexpr double closedScale = 0.01;
constexpr double closedLength = 100;
constexpr double openingDuration = 0.4937;
constexpr double closingDuration = 0.51566;

const Spring &transitionSpring(bool presenting) {
    static const Spring opening = Spring::fromPhysical(331.901, 29.149);
    static const Spring closing = Spring::fromPhysical(283.973, 28.648);
    return presenting ? opening : closing;
}

std::shared_ptr<AlertController> actionSheet(const std::shared_ptr<ViewController> &controller) {
    auto alert = std::dynamic_pointer_cast<AlertController>(controller);
    return alert && alert->preferredStyle() == AlertController::Style::ActionSheet ? alert : nullptr;
}
} // namespace

namespace detail::popover {
// Takes the touches outside the popover.
class BackdropView final : public View {
    public:
    std::function<void()> tapped;

    BackdropView() {
        layer()->setName("PopoverBackdropView");
    }

    void handleTap() {
        if (tapped) {
            tapped();
        }
    }
};

class PopoverView final : public View {
    public:
    // An action sheet brings its own glass.
    PopoverView(std::shared_ptr<View> content, bool glass)
        : content_(std::move(content)), glass_(glass ? std::make_shared<VisualEffectView>() : nullptr) {
        layer()->setName("PopoverView");
        if (!glass_) {
            return;
        }
        glass_->setEffect(GlassEffect::effectWithStyle(GlassEffectStyle::Regular));
        glass_->setContinuousCornerRadius(cornerRadius);
        clip_->setClipsToBounds(true);
        clip_->layer()->setCornerRadius(cornerRadius);
        clip_->layer()->setCornerCurve(ipr::CornerCurve::Continuous);
    }

    void install() {
        if (!glass_) {
            addSubview(content_);
            return;
        }
        addSubview(glass_);
        glass_->contentView()->addSubview(clip_);
        clip_->addSubview(content_);
    }

    // The content keeps its size while the popover grows, and shows as much as there is room for.
    void setContentSize(ipr::Size size) {
        contentSize_ = size;
        setNeedsLayout();
    }

    protected:
    void layoutSubviews() override {
        content_->setFrame({0, 0, contentSize_.width, contentSize_.height});
        clip_->setFrame(bounds());
        if (glass_) {
            glass_->setFrame(bounds());
        }
    }

    private:
    std::shared_ptr<View> content_;
    std::shared_ptr<View> clip_ = std::make_shared<View>();
    ipr::Size contentSize_;
    std::shared_ptr<VisualEffectView> glass_;
};

class TransitionAnimator final : public AnimatedTransitioning {
    public:
    TransitionAnimator(const std::shared_ptr<PopoverPresentationController> &presentation, bool presenting)
        : presentation_(presentation), presenting_(presenting) {}

    double transitionDuration(const TransitionContext &) const override {
        return presenting_ ? openingDuration : closingDuration;
    }

    void animateTransition(const std::shared_ptr<TransitionContext> &context) override {
        context->animate(
            transitionDuration(*context), [weak = presentation_, presenting = presenting_](double progress) {
                const auto presentation = weak.lock();
                if (!presentation) {
                    return;
                }
                const double time = progress * (presenting ? openingDuration : closingDuration);
                const double fraction = progress >= 1 ? 1 : transitionSpring(presenting).value(1.0, time);
                presentation->apply(presenting ? fraction : 1 - fraction);
            }
        );
    }

    private:
    std::weak_ptr<PopoverPresentationController> presentation_;
    bool presenting_;
};
} // namespace detail::popover

PopoverPresentationController::PopoverPresentationController(
    std::shared_ptr<ViewController> presented, std::shared_ptr<ViewController> presenting
)
    : PresentationController(std::move(presented), std::move(presenting), PresentationStyle::Popover) {}

PopoverPresentationController::~PopoverPresentationController() = default;

void PopoverPresentationController::setSourceView(const std::shared_ptr<View> &view) {
    sourceView_ = view;
    invalidateLayout();
}

void PopoverPresentationController::setSourceRect(std::optional<ipr::Rect> rect) {
    sourceRect_ = rect;
    invalidateLayout();
}

void PopoverPresentationController::setPermittedArrowDirections(PopoverArrowDirection directions) {
    permitted_ = directions;
    invalidateLayout();
}

void PopoverPresentationController::setPopoverLayoutMargins(EdgeInsets margins) {
    margins_ = margins;
    invalidateLayout();
}

void PopoverPresentationController::invalidateLayout() {
    if (const auto container = containerView()) {
        container->setNeedsLayout();
    }
}

PopoverArrowDirection PopoverPresentationController::arrowDirection() const {
    return containerView() ? placement().direction : PopoverArrowDirection::None;
}

std::shared_ptr<View> PopoverPresentationController::presentedView() const {
    if (!view_) {
        const auto controller = presentedViewController();
        if (!controller) {
            return nullptr;
        }
        view_ = std::make_shared<detail::popover::PopoverView>(controller->view(), !actionSheet(controller));
        view_->install();
    }
    return view_;
}

ipr::Rect PopoverPresentationController::sourceFrame() const {
    const auto container = containerView();
    const auto source = sourceView();
    if (source && container) {
        const auto rect = sourceRect_.value_or(source->bounds());
        const auto start = source->convertPointToView(rect.origin, container);
        const auto end = source->convertPointToView(
            {rect.origin.x + rect.size.width, rect.origin.y + rect.size.height}, container
        );
        if (start && end) {
            return {
                std::min(start->x, end->x),
                std::min(start->y, end->y),
                std::abs(end->x - start->x),
                std::abs(end->y - start->y)
            };
        }
    }
    // Without a source it opens in the middle.
    const auto bounds = container ? container->bounds() : ipr::Rect{};
    return {bounds.size.width / 2, bounds.size.height / 2, 0, 0};
}

PopoverPresentationController::Placement PopoverPresentationController::placement() const {
    const auto container = containerView();
    const auto controller = presentedViewController();
    if (!container || !controller) {
        return {};
    }
    const auto safe = container->safeAreaInsets();
    const auto bounds = container->bounds().size;
    const double left = safe.left + margins_.left;
    const double top = safe.top + margins_.top;
    const double right = std::max(left, bounds.width - safe.right - margins_.right);
    const double bottom = std::max(top, bounds.height - safe.bottom - margins_.bottom);

    auto size = controller->preferredContentSize();
    if (size.width <= 0 || size.height <= 0) {
        const auto fitting = controller->view()->sizeThatFits(defaultSize);
        size = {
            size.width > 0      ? size.width
            : fitting.width > 0 ? fitting.width
                                : defaultSize.width,
            size.height > 0      ? size.height
            : fitting.height > 0 ? fitting.height
                                 : defaultSize.height
        };
    }
    const auto source = sourceFrame();
    const double sourceRight = source.origin.x + source.size.width;
    const double sourceBottom = source.origin.y + source.size.height;

    struct Side {
        PopoverArrowDirection direction;
        ipr::Size room;
    };

    const std::array sides{
        Side{PopoverArrowDirection::Up, {right - left, bottom - sourceBottom - sourceGap}},
        Side{PopoverArrowDirection::Down, {right - left, source.origin.y - sourceGap - top}},
        Side{PopoverArrowDirection::Left, {right - sourceRight - sourceGap, bottom - top}},
        Side{PopoverArrowDirection::Right, {source.origin.x - sourceGap - left, bottom - top}},
    };
    // The first side with room for all of it, or the one that shows the most.
    const Side *chosen = nullptr;
    double most = -1;
    for (const auto &side : sides) {
        if ((static_cast<unsigned>(permitted_) & static_cast<unsigned>(side.direction)) == 0) {
            continue;
        }
        const double shown =
            std::clamp(side.room.width, 0.0, size.width) * std::clamp(side.room.height, 0.0, size.height);
        if (shown > most) {
            chosen = &side;
            most = shown;
        }
    }
    if (!chosen) {
        chosen = &sides[0];
    }
    size = {
        std::clamp(size.width, 0.0, std::max(0.0, chosen->room.width)),
        std::clamp(size.height, 0.0, std::max(0.0, chosen->room.height))
    };
    ipr::Point origin{
        source.origin.x + (source.size.width - size.width) / 2,
        source.origin.y + (source.size.height - size.height) / 2
    };
    switch (chosen->direction) {
        case PopoverArrowDirection::Down:
            origin.y = source.origin.y - sourceGap - size.height;
            break;
        case PopoverArrowDirection::Left:
            origin.x = sourceRight + sourceGap;
            break;
        case PopoverArrowDirection::Right:
            origin.x = source.origin.x - sourceGap - size.width;
            break;
        default:
            origin.y = sourceBottom + sourceGap;
            break;
    }
    origin.x = std::clamp(origin.x, left, std::max(left, right - size.width));
    origin.y = std::clamp(origin.y, top, std::max(top, bottom - size.height));
    return {{std::round(origin.x), std::round(origin.y), size.width, size.height}, chosen->direction};
}

ipr::Rect PopoverPresentationController::frameOfPresentedViewInContainerView() const {
    return placement().frame;
}

void PopoverPresentationController::presentationTransitionWillBegin() {
    if (!backdrop_) {
        backdrop_ = std::make_shared<detail::popover::BackdropView>();
        backdrop_->tapped = [weak = std::weak_ptr(shared_from_this())] {
            if (const auto self = std::static_pointer_cast<PopoverPresentationController>(weak.lock())) {
                self->dismissFromOutside();
            }
        };
        auto tap = std::make_shared<TapGestureRecognizer>();
        tap->addTarget(backdrop_, &detail::popover::BackdropView::handleTap);
        backdrop_->addGestureRecognizer(tap);
    }
    containerView()->insertSubview(backdrop_, 0);
    backdrop_->setFrame(containerView()->bounds());
    apply(0);
}

void PopoverPresentationController::presentationTransitionDidEnd(bool completed) {
    apply(1);
    if (!completed && backdrop_) {
        backdrop_->removeFromSuperview();
    }
}

void PopoverPresentationController::dismissalTransitionDidEnd(bool completed) {
    apply(1);
    if (completed && backdrop_) {
        backdrop_->removeFromSuperview();
    }
}

void PopoverPresentationController::containerViewWillLayoutSubviews() {
    const auto container = containerView();
    if (backdrop_) {
        backdrop_->setFrame(container->bounds());
    }
    if (view_ && view_->superview() == container) {
        apply(progress_);
    }
}

void PopoverPresentationController::apply(double progress) {
    progress_ = progress;
    if (!view_ || !containerView()) {
        return;
    }
    const auto source = sourceFrame();
    const auto &[frame, direction] = placement();
    const double right = frame.origin.x + frame.size.width;
    const double bottom = frame.origin.y + frame.size.height;
    // The point of the source's edge that the popover comes out of.
    ipr::Point anchor{
        std::clamp(source.origin.x + source.size.width / 2, frame.origin.x, right),
        std::clamp(source.origin.y + source.size.height / 2, frame.origin.y, bottom)
    };
    // The edge at the source stays, and the opposite one goes out with the length.
    auto shown = frame;
    const auto length = [&](double full) { return std::max(0.0, std::lerp(closedLength, full, progress)); };
    switch (direction) {
        case PopoverArrowDirection::Down:
            anchor.y = source.origin.y;
            shown.size.height = length(frame.size.height);
            shown.origin.y = bottom - shown.size.height;
            break;
        case PopoverArrowDirection::Left:
            anchor.x = source.origin.x + source.size.width;
            shown.size.width = length(frame.size.width);
            break;
        case PopoverArrowDirection::Right:
            anchor.x = source.origin.x;
            shown.size.width = length(frame.size.width);
            shown.origin.x = right - shown.size.width;
            break;
        default:
            anchor.y = source.origin.y + source.size.height;
            shown.size.height = length(frame.size.height);
            break;
    }
    const double scale = std::lerp(closedScale, 1.0, progress);
    View::performWithoutAnimation([&] {
        view_->setContentSize(frame.size);
        view_->setBounds({0, 0, shown.size.width, shown.size.height});
        view_->setCenter(
            {std::lerp(anchor.x, shown.origin.x + shown.size.width / 2, scale),
             std::lerp(anchor.y, shown.origin.y + shown.size.height / 2, scale)}
        );
        view_->setTransform(progress == 1 ? ipr::Transform3D{} : ipr::Transform3D::scale(scale, scale));
        view_->setAlpha(static_cast<float>(std::clamp(progress, 0.0, 1.0)));
    });
}

std::shared_ptr<AnimatedTransitioning>
PopoverPresentationController::preferredAnimationController(bool presenting) {
    return std::make_shared<detail::popover::TransitionAnimator>(
        std::static_pointer_cast<PopoverPresentationController>(shared_from_this()), presenting
    );
}

bool PopoverPresentationController::dismissForEscape() {
    dismissFromOutside();
    return true;
}

void PopoverPresentationController::dismissFromOutside() {
    const auto controller = presentedViewController();
    const auto lifetime = shared_from_this();
    const auto observer = delegate();
    if (!controller || controller->isTransitioning() || controller->isModalInPresentation() ||
        (observer && !observer->popoverPresentationControllerShouldDismiss(*this))) {
        return;
    }
    if (const auto sheet = actionSheet(controller)) {
        sheet->cancel();
        return;
    }
    controller->dismiss(true, [weak = std::weak_ptr(lifetime)](bool completed) {
        const auto self = std::static_pointer_cast<PopoverPresentationController>(weak.lock());
        const auto observer = self ? self->delegate() : nullptr;
        if (completed && observer) {
            observer->popoverPresentationControllerDidDismiss(*self);
        }
    });
}
} // namespace uiui
