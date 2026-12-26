//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "UiUi/Controllers/Presentation/PopoverPresentationController.h"
#include "Source/Controllers/Presentation/Internal/PopoverArrow.h"
#include "UiUi/Animation/Spring.h"
#include "UiUi/Animation/ViewAnimation/ViewAnimation.h"
#include "UiUi/Controllers/AlertController/AlertController.h"
#include "UiUi/Controllers/Transition/AnimatedTransitioning.h"
#include "UiUi/Controllers/Transition/TransitionContext.h"
#include "UiUi/Controllers/ViewController.h"
#include "UiUi/Gestures/TapGestureRecognizer/TapGestureRecognizer.h"
#include "UiUi/Views/VisualEffectView/VisualEffectView.h"
#include "UiUi/VisualEffects/GlassContainerEffect.h"
#include "UiUi/VisualEffects/GlassEffect.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace uiui {
namespace {
// Measured from UIKit in iOS 27, and AppKit's.
constexpr double cornerRadius = 34;
constexpr double macCornerRadius = 26;
// Of the square whose corner is the arrow, and how far the popover's glass joins it.
constexpr double arrowSide = 31;
constexpr double arrowJoint = 8;
// Half of what the arrow takes from the popover's edge. A corner has no more than what the arrow leaves it,
// down to where its middle is this far from the end of the edge.
constexpr double arrowRoom = 14;
constexpr double arrowInset = 22;
// A context menu's when a submenu opens.
constexpr double resizeDuration = 0.4;
constexpr double resizeBounce = 0.15;
constexpr ipr::Size defaultSize{320, 480};
using detail::popover::arrowLength;

// Measured from UIKit in iOS 26.2: a popover grows out of the source's edge from almost nothing, and from
// the same length whatever its own, while it appears.
struct Transition {
    double closedScale;
    double closedLength;
    double openingDuration;
    double closingDuration;
    Spring opening;
    Spring closing;
};

const Transition &transitionOf(bool panel) {
    static const Transition popover{
        0.01,
        100,
        0.4937,
        0.51566,
        Spring::fromPhysical(331.901, 29.149),
        Spring::fromPhysical(283.973, 28.648)
    };
    // The panel of a compact date picker in iOS 27.
    static const Transition opened{0.2, 50, 0.45, 0.5, Spring(0.32, 0.2), Spring(0.35, 0.15)};
    return panel ? opened : popover;
}

// That panel's.
constexpr double panelCornerRadius = 28;
constexpr double panelGap = 6;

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
    explicit PopoverView(std::shared_ptr<View> content) : content_(std::move(content)) {
        layer()->setName("PopoverView");
        const auto material = GlassEffect::effectWithStyle(GlassEffectStyle::Regular);
        glass_ = std::make_shared<VisualEffectView>(GlassContainerEffect::effectWithSpacing(arrowJoint));
        balloon_ = std::make_shared<VisualEffectView>(material);
        arrow_ = std::make_shared<VisualEffectView>(material);
        for (const auto &square : {std::static_pointer_cast<View>(arrow_), arrow_->contentView()}) {
            square->layer()->setCornerRadius(arrowRadius);
        }
        clip_->setClipsToBounds(true);
        clip_->layer()->setCornerCurve(ipr::CornerCurve::Continuous);
        // What is above other content has the lighter backgrounds in dark mode.
        TraitCollection elevated;
        elevated.userInterfaceLevel = UserInterfaceLevel::Elevated;
        clip_->setTraitOverrides(elevated);
        auto surface = arrow_->contentView()->traitOverrides();
        surface.userInterfaceLevel = UserInterfaceLevel::Elevated;
        arrow_->contentView()->setTraitOverrides(surface);
    }

    void install() {
        addSubview(glass_);
        glass_->contentView()->addSubview(arrow_);
        glass_->contentView()->addSubview(balloon_);
        balloon_->contentView()->addSubview(clip_);
        clip_->addSubview(content_);
    }

    void setCornerRadius(double radius) {
        cornerRadius_ = radius;
    }

    // The arrow ends at a point of the superview, whatever the popover's size on its way to another. While it
    // grows out of its source it has a scale, and its content the size it will have.
    void point(
        PopoverArrowDirection direction, ipr::Point anchor, double scale, std::optional<ipr::Size> content
    ) {
        direction_ = direction;
        anchor_ = anchor;
        scale_ = scale;
        contentSize_ = content;
        setNeedsLayout();
    }

    protected:
    void layoutSubviews() override {
        const auto size = bounds().size;
        ipr::Rect body{0, 0, size.width, size.height};
        glass_->setFrame(body);
        layoutArrow(body);
        balloon_->setFrame(body);
        clip_->setFrame({0, 0, body.size.width, body.size.height});
        const auto content = contentSize_.value_or(body.size);
        content_->setFrame({0, 0, content.width, content.height});
    }

    private:
    // Takes its room from the body.
    void layoutArrow(ipr::Rect &body) {
        const auto whole = body.size;
        arrow_->setHidden(direction_ == PopoverArrowDirection::None);
        const double radius = cornerRadius_.value_or(
            traitCollection().userInterfaceIdiom == UserInterfaceIdiom::Mac ? macCornerRadius : cornerRadius
        );
        if (arrow_->isHidden()) {
            setCorners({radius, radius, radius, radius});
            return;
        }
        const ipr::Point end{
            whole.width / 2 + (anchor_.x - center().x) / scale_,
            whole.height / 2 + (anchor_.y - center().y) / scale_
        };
        const auto along = [](double position, double length) {
            return length > 2 * arrowInset ? std::clamp(position, arrowInset, length - arrowInset)
                                           : length / 2;
        };
        // From the end of the arrow to the middle of the square: half its diagonal, less what its corner's
        // radius takes from the point.
        const double depth = arrowSide / std::numbers::sqrt2 - arrowRadius * (std::numbers::sqrt2 - 1);
        const bool vertical =
            direction_ == PopoverArrowDirection::Up || direction_ == PopoverArrowDirection::Down;
        ipr::Point middle{along(end.x, whole.width), along(end.y, whole.height)};
        const double position = vertical ? middle.x : middle.y;
        const double before = std::clamp(position - arrowRoom, 0.0, radius);
        const double after =
            std::clamp((vertical ? whole.width : whole.height) - position - arrowRoom, 0.0, radius);
        auto &length = vertical ? body.size.height : body.size.width;
        length = std::max(0.0, length - popover::arrowLength);
        switch (direction_) {
            case PopoverArrowDirection::Down:
                setCorners({radius, radius, before, after});
                middle.y = whole.height - depth;
                break;
            case PopoverArrowDirection::Left:
                setCorners({before, radius, after, radius});
                middle.x = depth;
                body.origin.x = popover::arrowLength;
                break;
            case PopoverArrowDirection::Right:
                setCorners({radius, before, radius, after});
                middle.x = whole.width - depth;
                break;
            default:
                setCorners({before, after, radius, radius});
                middle.y = depth;
                body.origin.y = popover::arrowLength;
                break;
        }
        // The content's background goes on in the arrow.
        arrow_->contentView()->setBackgroundColor(content_->backgroundColor());
        arrow_->setBounds({0, 0, arrowSide, arrowSide});
        arrow_->setCenter(middle);
        arrow_->setTransform(
            ipr::concat(
                ipr::Transform3D::rotation(std::numbers::pi / 4, 0, 0, 1),
                ipr::Transform3D::scale(vertical ? arrowNarrowing : 1, vertical ? 1 : arrowNarrowing)
            )
        );
    }

    void setCorners(const std::array<double, 4> &radii) {
        const auto corners = CornerConfiguration::corners(radii[0], radii[1], radii[2], radii[3]);
        for (const auto &view : {std::static_pointer_cast<View>(balloon_), clip_}) {
            view->setCornerConfiguration(corners);
        }
    }

    std::shared_ptr<View> content_;
    std::shared_ptr<View> clip_ = std::make_shared<View>();
    std::optional<ipr::Size> contentSize_;
    std::optional<double> cornerRadius_;
    // The body and its arrow are one piece of glass.
    std::shared_ptr<VisualEffectView> glass_;
    std::shared_ptr<VisualEffectView> balloon_;
    std::shared_ptr<VisualEffectView> arrow_;
    PopoverArrowDirection direction_ = PopoverArrowDirection::None;
    ipr::Point anchor_;
    double scale_ = 1;
};

class TransitionAnimator final : public AnimatedTransitioning {
    public:
    TransitionAnimator(const std::shared_ptr<PopoverPresentationController> &presentation, bool presenting)
        : presentation_(presentation), transition_(transitionOf(presentation->panel_)),
          presenting_(presenting) {}

    double transitionDuration(const TransitionContext &) const override {
        return presenting_ ? transition_.openingDuration : transition_.closingDuration;
    }

    void animateTransition(const std::shared_ptr<TransitionContext> &context) override {
        const double duration = transitionDuration(*context);
        context->animate(
            duration,
            [weak = presentation_,
             presenting = presenting_,
             duration,
             &spring = presenting_ ? transition_.opening : transition_.closing](double progress) {
                const auto presentation = weak.lock();
                if (!presentation) {
                    return;
                }
                const double fraction = progress >= 1 ? 1 : spring.value(1.0, progress * duration);
                presentation->apply(presenting ? fraction : 1 - fraction);
            }
        );
    }

    private:
    std::weak_ptr<PopoverPresentationController> presentation_;
    const Transition &transition_;
    bool presenting_;
};

void openAsPanel(PopoverPresentationController &popover) {
    popover.panel_ = true;
    popover.setPopoverLayoutMargins({16, 16, 16, 16});
}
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
        view_ = std::make_shared<detail::popover::PopoverView>(controller->view());
        view_->install();
        if (panel_) {
            view_->setCornerRadius(panelCornerRadius);
        }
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
    // Without a source it is in the middle.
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
    if (panel_) {
        return panelPlacement(size, {top, left, bottom, right});
    }
    const auto source = sourceFrame();
    const double sourceRight = source.origin.x + source.size.width;
    const double sourceBottom = source.origin.y + source.size.height;

    struct Side {
        PopoverArrowDirection direction;
        ipr::Size room;
    };

    const std::array sides{
        Side{PopoverArrowDirection::Up, {right - left, bottom - sourceBottom - arrowLength}},
        Side{PopoverArrowDirection::Down, {right - left, source.origin.y - arrowLength - top}},
        Side{PopoverArrowDirection::Left, {right - sourceRight - arrowLength, bottom - top}},
        Side{PopoverArrowDirection::Right, {source.origin.x - arrowLength - left, bottom - top}},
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
    const Side none{PopoverArrowDirection::None, {right - left, bottom - top}};
    if (!chosen || !sourceView()) {
        chosen = &none;
    }
    size = {
        std::clamp(size.width, 0.0, std::max(0.0, chosen->room.width)),
        std::clamp(size.height, 0.0, std::max(0.0, chosen->room.height))
    };
    const bool vertical =
        chosen->direction == PopoverArrowDirection::Up || chosen->direction == PopoverArrowDirection::Down;
    if (chosen != &none) {
        (vertical ? size.height : size.width) += arrowLength;
    }
    // Up to the source, which the arrow touches.
    ipr::Point anchor{source.origin.x + source.size.width / 2, source.origin.y + source.size.height / 2};
    ipr::Point origin{anchor.x - size.width / 2, anchor.y - size.height / 2};
    switch (chosen->direction) {
        case PopoverArrowDirection::Up:
            anchor.y = sourceBottom;
            origin.y = sourceBottom;
            break;
        case PopoverArrowDirection::Down:
            anchor.y = source.origin.y;
            origin.y = source.origin.y - size.height;
            break;
        case PopoverArrowDirection::Left:
            anchor.x = sourceRight;
            origin.x = sourceRight;
            break;
        case PopoverArrowDirection::Right:
            anchor.x = source.origin.x;
            origin.x = source.origin.x - size.width;
            break;
        default:
            break;
    }
    origin.x = std::round(std::clamp(origin.x, left, std::max(left, right - size.width)));
    origin.y = std::round(std::clamp(origin.y, top, std::max(top, bottom - size.height)));
    // Out of the edge at the source, as near its middle as the popover is.
    if (vertical || chosen == &none) {
        anchor.x = std::clamp(anchor.x, origin.x, origin.x + size.width);
    }
    if (!vertical) {
        anchor.y = std::clamp(anchor.y, origin.y, origin.y + size.height);
    }
    return {{origin.x, origin.y, size.width, size.height}, chosen->direction, anchor};
}

// The edges are where it may be. It ends a little before the middle of the source, on the side with more
// room.
PopoverPresentationController::Placement
PopoverPresentationController::panelPlacement(ipr::Size size, const EdgeInsets &edges) const {
    const auto source = sourceFrame();
    const auto container = containerView();
    const ipr::Point middle{
        source.origin.x + source.size.width / 2, source.origin.y + source.size.height / 2
    };
    const double scale = std::max(1.0, container->traitCollection().displayScale);
    const auto pixel = [&](double value) { return std::ceil(value * scale - 0.001) / scale; };
    const auto within = [](double value, double least, double most) {
        return std::clamp(value, least, std::max(least, most));
    };
    const bool below = edges.bottom - middle.y >= middle.y - edges.top;
    const bool reversed =
        container->effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    const ipr::Rect frame{
        within(
            reversed ? pixel(middle.x + panelGap) : pixel(middle.x - panelGap) - size.width,
            edges.left,
            edges.right - size.width
        ),
        within(
            below ? pixel(middle.y + panelGap) : pixel(middle.y - panelGap) - size.height,
            edges.top,
            edges.bottom - size.height
        ),
        size.width,
        size.height
    };
    return {
        frame,
        below ? PopoverArrowDirection::Up : PopoverArrowDirection::Down,
        {within(middle.x, frame.origin.x, frame.origin.x + size.width),
         below ? frame.origin.y : frame.origin.y + size.height}
    };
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
    // It may be on its way to where it goes already.
    if (view_ && view_->superview() == container && placement() != placed_) {
        apply(progress_);
    }
}

void PopoverPresentationController::changePreferredContentSize(const std::function<void()> &change) {
    change();
    const auto controller = presentedViewController();
    if (!view_ || !containerView() || view_->superview() != containerView() || progress_ != 1 ||
        !controller || controller->isTransitioning()) {
        invalidateLayout();
        return;
    }
    View::animateSpring(resizeDuration, resizeBounce, 0, 0, {}, [this] { place(placement(), 1); });
}

void PopoverPresentationController::apply(double progress) {
    progress_ = progress;
    if (view_ && containerView()) {
        View::performWithoutAnimation([&] { place(placement(), progress); });
    }
}

void PopoverPresentationController::place(const Placement &placement, double progress) {
    placed_ = placement;
    const auto &[frame, direction, anchor] = placement;
    const double right = frame.origin.x + frame.size.width;
    const double bottom = frame.origin.y + frame.size.height;
    // The edge at the source stays, and the opposite one goes out with the length.
    auto shown = frame;
    const auto &transition = transitionOf(panel_);
    const auto length = [&](double full) {
        return std::max(0.0, std::lerp(transition.closedLength, full, progress));
    };
    switch (direction) {
        case PopoverArrowDirection::Up:
            shown.size.height = length(frame.size.height);
            break;
        case PopoverArrowDirection::Down:
            shown.size.height = length(frame.size.height);
            shown.origin.y = bottom - shown.size.height;
            break;
        case PopoverArrowDirection::Left:
            shown.size.width = length(frame.size.width);
            break;
        case PopoverArrowDirection::Right:
            shown.size.width = length(frame.size.width);
            shown.origin.x = right - shown.size.width;
            break;
        default:
            break;
    }
    const double scale = std::lerp(transition.closedScale, 1.0, progress);
    // The content keeps its size while the popover opens, and shows as much as there is room for.
    std::optional<ipr::Size> content;
    if (progress != 1) {
        content = frame.size;
        if (panel_) {
            // It has no arrow.
        } else if (direction == PopoverArrowDirection::Up || direction == PopoverArrowDirection::Down) {
            content->height -= arrowLength;
        } else if (direction != PopoverArrowDirection::None) {
            content->width -= arrowLength;
        }
    }
    view_->point(panel_ ? PopoverArrowDirection::None : direction, anchor, scale, content);
    view_->setBounds({0, 0, shown.size.width, shown.size.height});
    view_->setCenter(
        {std::lerp(anchor.x, shown.origin.x + shown.size.width / 2, scale),
         std::lerp(anchor.y, shown.origin.y + shown.size.height / 2, scale)}
    );
    view_->setTransform(progress == 1 ? ipr::Transform3D{} : ipr::Transform3D::scale(scale, scale));
    view_->setAlpha(static_cast<float>(std::clamp(progress, 0.0, 1.0)));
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
