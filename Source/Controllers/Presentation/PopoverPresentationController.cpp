//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Controllers/Presentation/PopoverPresentationController.h"
#include "Source/Controllers/Presentation/Internal/PopoverArrow.h"
#include "Source/Glass/GlassMaterialProvider/GlassMaterialProvider.h"
#include "Source/Interactions/PassthroughScrollInteraction/PassthroughScrollInteraction.h"
#include "Source/Menus/ContextMenu/Internal/ContextMenuView.h"
#include "Morphglass/Animation/Spring.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Animation/ViewAnimation/ViewAnimation.h"
#include "Morphglass/Controllers/AlertController/AlertController.h"
#include "Morphglass/Controllers/Transition/AnimatedTransitioning.h"
#include "Morphglass/Controllers/Transition/TransitionContext.h"
#include "Morphglass/Controllers/ViewController.h"
#include "Morphglass/Gestures/LongPressGestureRecognizer/LongPressGestureRecognizer.h"
#include "Morphglass/Views/BarButtonItem/BarButtonItem.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include "Morphglass/Views/ShapeView/ShapeView.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include "Morphglass/VisualEffects/GlassContainerEffect.h"
#include "Morphglass/VisualEffects/GlassEffect.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <tuple>

namespace morphglass {
namespace {
// Measured from UIKit in iOS 27, and AppKit's.
constexpr double phoneCornerRadius = 34;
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
constexpr lightmorph::Size defaultSize{320, 480};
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

// A Mac's leaves in the same way, but nothing waits for its spring to rest: it cannot be seen by now.
constexpr double macClosingDuration = 0.28;

std::optional<lightmorph::Rect>
frameIn(const std::shared_ptr<View> &container, const View &view, const lightmorph::Rect &rect) {
    const auto start = view.convertPointToView(rect.origin, container);
    const auto end = view.convertPointToView(
        {rect.origin.x + rect.size.width, rect.origin.y + rect.size.height}, container
    );
    if (!start || !end) {
        return std::nullopt;
    }
    return lightmorph::Rect{
        std::min(start->x, end->x),
        std::min(start->y, end->y),
        std::abs(end->x - start->x),
        std::abs(end->y - start->y)
    };
}

bool isOnMac(const std::shared_ptr<View> &view) {
    return view && view->traitCollection().userInterfaceIdiom == UserInterfaceIdiom::Mac;
}

// That panel's.
constexpr double panelCornerRadius = 28;
constexpr double panelGap = 6;

// Of one in line with its source, as those of the menu bar of macOS 26, where it is there at once and fades
// away.
constexpr double alignedPanelGap = 6;
constexpr double alignedPanelCornerRadius = 14;
constexpr double alignedPanelFading = 0.21;

// Of what goes back into a bar's glass, as a menu's: how small it gets, and how long until the glass rests.
constexpr double morphClosedScale = 0.2;
constexpr double morphClosingDuration = 0.8;

std::shared_ptr<AlertController> actionSheet(const std::shared_ptr<ViewController> &controller) {
    auto alert = std::dynamic_pointer_cast<AlertController>(controller);
    return alert && alert->preferredStyle() == AlertController::Style::ActionSheet ? alert : nullptr;
}
} // namespace

namespace detail::popover {
// Is behind the popover, and sees the touches on their way to what is beneath it. It takes those itself
// beneath a modal one.
class BackdropView final : public View {
    public:
    // Closes the popover, if it may.
    std::function<bool()> pressed;
    // On a Mac a press closes it and goes on. Elsewhere a tap only closes it, and what is beneath scrolls
    // with the finger that closes it by moving.
    std::shared_ptr<LongPressGestureRecognizer> press = std::make_shared<LongPressGestureRecognizer>(0);
    std::shared_ptr<PassthroughScrollInteraction> passthrough =
        std::make_shared<PassthroughScrollInteraction>();

    BackdropView() {
        layer()->setName("PopoverBackdropView");
        press->setSimultaneousRecognition([](const auto &) { return true; });
        passthrough->setDidRecognize([this](PassthroughEndReason, lightmorph::Point) { return pressed(); });
    }

    void install() {
        press->addTarget(
            std::static_pointer_cast<BackdropView>(shared_from_this()), &BackdropView::handlePress
        );
        addInteraction(passthrough);
    }

    void handlePress() {
        if (press->state() == GestureState::Began) {
            pressed();
        }
    }

    protected:
    void didMoveToWindow() override {
        if (const auto previous = press->view()) {
            previous->removeGestureRecognizer(press);
        }
        if (const auto current = window()) {
            current->addGestureRecognizer(press);
        }
    }
};

class SourceObserver final : public ScrollViewDelegate {
    public:
    explicit SourceObserver(PopoverPresentationController &owner) : owner_(owner) {}

    // Those that the view is in.
    void observe(const std::shared_ptr<View> &source) {
        std::vector<std::shared_ptr<ScrollView>> found;
        for (auto view = source ? source->superview() : nullptr; view; view = view->superview()) {
            if (auto scrollView = std::dynamic_pointer_cast<ScrollView>(view)) {
                found.push_back(std::move(scrollView));
            }
        }
        if (std::ranges::equal(found, scrollViews_, {}, {}, [](const auto &view) { return view.lock(); })) {
            return;
        }
        for (const auto &previous : scrollViews_) {
            if (const auto scrollView = previous.lock()) {
                scrollView->removeScrollObserver(self());
            }
        }
        scrollViews_.assign(found.begin(), found.end());
        for (const auto &scrollView : found) {
            scrollView->addScrollObserver(self());
        }
        last_.reset();
        remember();
    }

    const std::vector<std::weak_ptr<ScrollView>> &scrollViews() const {
        return scrollViews_;
    }

    void scrollViewDidScroll(ScrollView &) override {
        remember();
        owner_.sourceDidMove();
    }

    // Where the source is in a list that removed its row, which it does out of sight.
    std::optional<lightmorph::Rect> lastFrameIn(const std::shared_ptr<View> &container) const {
        const auto scrollView = scrollViews_.empty() ? nullptr : scrollViews_.front().lock();
        return scrollView && last_ ? frameIn(container, *scrollView, *last_) : std::nullopt;
    }

    private:
    std::shared_ptr<ScrollViewDelegate> self() {
        return owner_.observer_;
    }

    void remember() {
        const auto source = owner_.sourceView();
        const auto scrollView = scrollViews_.empty() ? nullptr : scrollViews_.front().lock();
        if (scrollView && source && source->isDescendantOfView(scrollView)) {
            last_ = frameIn(scrollView, *source, owner_.sourceRect_.value_or(source->bounds()));
        }
    }

    PopoverPresentationController &owner_;
    std::vector<std::weak_ptr<ScrollView>> scrollViews_;
    // In the first of them.
    std::optional<lightmorph::Rect> last_;
};

class PopoverView final : public View {
    public:
    PopoverView(std::shared_ptr<View> content, const std::optional<std::string> &backdropGroupName)
        : content_(std::move(content)),
          background_(std::make_shared<VisualEffectView>(nullptr, backdropGroupName)) {
        layer()->setName("PopoverView");
        glass_ = std::make_shared<VisualEffectView>(
            GlassContainerEffect::effectWithSpacing(arrowJoint), backdropGroupName
        );
        balloon_ = std::make_shared<VisualEffectView>(material_);
        arrow_ = std::make_shared<VisualEffectView>(material_);
        for (const auto &square : {std::static_pointer_cast<View>(arrow_), arrow_->contentView()}) {
            square->layer()->setCornerRadius(arrowRadius);
        }
        clip_->setClipsToBounds(true);
        clip_->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
        // What is above other content has the lighter backgrounds in dark mode.
        TraitCollection elevated;
        elevated.userInterfaceLevel = UserInterfaceLevel::Elevated;
        clip_->setTraitOverrides(elevated);
        auto surface = arrow_->contentView()->traitOverrides();
        surface.userInterfaceLevel = UserInterfaceLevel::Elevated;
        arrow_->contentView()->setTraitOverrides(surface);
        surface_->setTraitOverrides(elevated);
        backgroundMask_->setFill(Color::black());
        background_->setMask(backgroundMask_);
        background_->setHidden(true);
        surface_->setHidden(true);
        // About the glass's.
        surface_->layer()->setShadowColor(lightmorph::Color{0, 0, 0, 1});
        surface_->layer()->setShadowOpacity(0.15F);
        surface_->layer()->setShadowRadius(12);
        surface_->layer()->setShadowOffset({0, 8});
    }

    void install() {
        addSubview(glass_);
        glass_->contentView()->addSubview(surface_);
        glass_->contentView()->addSubview(background_);
        glass_->contentView()->addSubview(arrow_);
        glass_->contentView()->addSubview(balloon_);
        balloon_->contentView()->addSubview(clip_);
        clip_->addSubview(content_);
    }

    // The system's without one.
    void setCornerRadius(std::optional<double> radius) {
        cornerRadius_ = radius;
        setNeedsLayout();
    }

    void setBackgroundEffect(const std::shared_ptr<const VisualEffect> &effect) {
        background_->setEffect(effect);
        hasBackground_ = effect != nullptr;
        setNeedsLayout();
    }

    void setShowsBackground(bool shows) {
        material_ = shows ? GlassEffect::effectWithStyle(GlassEffectStyle::Regular) : nullptr;
        background_->setAlpha(shows ? 1 : 0);
        surface_->setAlpha(shows ? 1 : 0);
        if (surface_->isHidden()) {
            balloon_->setEffect(material_);
        }
        arrow_->setEffect(material_);
    }

    // It comes out of the source and goes back into it, or stands on its own without one.
    void setMorphSource(std::optional<contextMenu::ContextMenuSource> source) {
        morph_.reset();
        glass_->setHidden(false);
        if (source) {
            morph_ = std::make_unique<Morph>(*std::move(source));
            morph_->morph.installIn(shared_from_this());
            // Beside its glass, which is not there while the morph's is.
            auto traits = balloon_->contentView()->traitOverrides();
            traits.userInterfaceLevel = UserInterfaceLevel::Elevated;
            clip_->setTraitOverrides(traits);
            addSubview(clip_);
        }
    }

    contextMenu::ContextMenuSource *morphSource() const {
        return morph_ ? &morph_->source : nullptr;
    }

    // Its frame is the one it has when it is open. It goes on opening by itself, so that it can go back at
    // any time.
    void open(bool animated) {
        morph_->morph.hideSource();
        if (animated) {
            startMorph(true);
        }
    }

    void close(const std::function<void()> &recede) {
        morph_->morph.updateSourceLayout();
        morph_->morph.endSourceHiding();
        startMorph(false);
        morph_->morph.animateReturn(recede);
    }

    void didClose() {
        morph_->morph.finish();
    }

    bool isClosing() const {
        return morph_ && !morph_->opening;
    }

    // The source may have moved in its bar.
    void updateMorphSource() {
        if (morph_ && morph_->opening) {
            morph_->morph.updateSourceLayout();
        }
    }

    // The arrow ends at a point of the superview, whatever the popover's size on its way to another. While it
    // grows out of its source it has a scale, and its content the size it will have.
    void point(
        PopoverArrowDirection direction,
        lightmorph::Point anchor,
        double scale,
        std::optional<lightmorph::Size> content
    ) {
        direction_ = direction;
        anchor_ = anchor;
        scale_ = scale;
        contentSize_ = content;
        setNeedsLayout();
    }

    protected:
    bool advanceAnimations(double timestamp) override {
        if (!morph_ || !morph_->morph.isRunning()) {
            return false;
        }
        const double delta = morph_->timestamp < 0 ? 0 : std::clamp(timestamp - morph_->timestamp, 0.0, 0.1);
        morph_->timestamp = timestamp;
        const bool moves = morph_->morph.advance(delta);
        updateMorphGlass();
        if (!moves && morph_->opening) {
            morph_->morph.rest();
            glass_->setHidden(false);
        }
        return moves;
    }

    void layoutSubviews() override {
        const auto size = bounds().size;
        if (morph_ && morph_->morph.isRunning() && size != morph_->size) {
            startMorph(morph_->opening);
        }
        lightmorph::Rect body{0, 0, size.width, size.height};
        glass_->setFrame(body);
        layoutArrow(body);
        balloon_->setFrame(body);
        clip_->setFrame({0, 0, body.size.width, body.size.height});
        const auto content = contentSize_.value_or(body.size);
        content_->setFrame({0, 0, content.width, content.height});
    }

    private:
    struct Morph {
        explicit Morph(contextMenu::ContextMenuSource origin) : source(std::move(origin)) {}

        contextMenu::ContextMenuSource source;
        contextMenu::SourceMorph morph{source};
        lightmorph::Size size;
        double timestamp = -1;
        bool opening = true;
    };

    double radius() const {
        return cornerRadius_.value_or(
            traitCollection().userInterfaceIdiom == UserInterfaceIdiom::Mac ? macCornerRadius
                                                                            : phoneCornerRadius
        );
    }

    void startMorph(bool opening) {
        const auto window = this->window();
        const auto size = bounds().size;
        const auto origin = superview()->convertPointToView(
            {center().x - size.width / 2, center().y - size.height / 2}, window
        );
        morph_->opening = opening;
        morph_->size = size;
        morph_->timestamp = -1;
        morph_->morph.start(
            {clip_,
             shared_from_this(),
             {origin->x, origin->y, size.width, size.height},
             window->bounds().size,
             radius(),
             origin->y + size.height / 2 >=
                 morph_->source.groupRect.origin.y + morph_->source.groupRect.size.height / 2},
            opening
        );
        glass_->setHidden(morph_->morph.replacesGlass());
        updateMorphGlass();
        setNeedsAnimationUpdate();
    }

    void updateMorphGlass() {
        const auto &traits = traitCollection();
        morph_->morph.updateGlass(
            glass::GlassMaterialProvider::resolve(
                {glass::GlassVariant::Regular,
                 morph_->size,
                 traits.userInterfaceStyle,
                 std::nullopt,
                 traits.displayScale,
                 std::nullopt,
                 traits.accessibilityReduceTransparency,
                 traits.accessibilityContrast == AccessibilityContrast::High}
            ),
            traits
        );
    }

    // Takes its room from the body.
    void layoutArrow(lightmorph::Rect &body) {
        const auto whole = body.size;
        arrow_->setHidden(direction_ == PopoverArrowDirection::None);
        const double radius = this->radius();
        // Nothing of the glass is seen behind an opaque background, which has to follow its outline.
        const Color background = content_->backgroundColor();
        const bool hasArrow = !arrow_->isHidden();
        const bool isOutlined =
            hasBackground_ || (hasArrow && background.components(surface_->traitCollection()).alpha >= 1);
        background_->setHidden(!hasBackground_);
        if (surface_->isHidden() == isOutlined) {
            surface_->setHidden(!isOutlined);
            balloon_->setEffect(isOutlined ? nullptr : material_);
        }
        const auto outline = [&](const Shape &shape) {
            const lightmorph::Rect frame{0, 0, whole.width, whole.height};
            arrow_->setHidden(true);
            surface_->setFill(background);
            surface_->setFrame(frame);
            surface_->setShape(shape);
            surface_->layer()->setShadowPath(shape.path(frame).data());
            background_->setFrame(frame);
            backgroundMask_->setFrame(frame);
            backgroundMask_->setShape(shape);
        };
        if (!hasArrow) {
            setCorners({radius, radius, radius, radius});
            if (isOutlined) {
                outline(Shape::unevenRoundedRectangle({radius, radius, radius, radius}));
            }
            return;
        }
        const lightmorph::Point end{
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
        lightmorph::Point middle{along(end.x, whole.width), along(end.y, whole.height)};
        const double position = vertical ? middle.x : middle.y;
        const double room = isOutlined ? popover::half + popover::joint : arrowRoom;
        const double before = std::clamp(position - room, 0.0, radius);
        const double after =
            std::clamp((vertical ? whole.width : whole.height) - position - room, 0.0, radius);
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
        if (isOutlined) {
            const auto edge = direction_ == PopoverArrowDirection::Up     ? ScreenEdge::Top
                              : direction_ == PopoverArrowDirection::Down ? ScreenEdge::Bottom
                              : direction_ == PopoverArrowDirection::Left ? ScreenEdge::Left
                                                                          : ScreenEdge::Right;
            outline(popover::balloon(edge, {corners_[0], corners_[2], corners_[3], corners_[1]}, position));
            return;
        }
        // The content's background goes on in the arrow.
        arrow_->contentView()->setBackgroundColor(content_->backgroundColor());
        arrow_->setBounds({0, 0, arrowSide, arrowSide});
        arrow_->setCenter(middle);
        arrow_->setTransform(
            lightmorph::concat(
                lightmorph::Transform3D::rotation(std::numbers::pi / 4, 0, 0, 1),
                lightmorph::Transform3D::scale(vertical ? arrowNarrowing : 1, vertical ? 1 : arrowNarrowing)
            )
        );
    }

    // At the top left, the top right, the bottom left and the bottom right.
    void setCorners(const std::array<double, 4> &radii) {
        corners_ = radii;
        const auto corners = CornerConfiguration::corners(radii[0], radii[1], radii[2], radii[3]);
        for (const auto &view : {std::static_pointer_cast<View>(balloon_), clip_}) {
            view->setCornerConfiguration(corners);
        }
    }

    std::shared_ptr<View> content_;
    std::shared_ptr<View> clip_ = std::make_shared<View>();
    std::optional<lightmorph::Size> contentSize_;
    std::optional<double> cornerRadius_;
    // The body and its arrow are one piece of glass.
    std::shared_ptr<VisualEffectView> glass_;
    std::shared_ptr<VisualEffectView> balloon_;
    std::shared_ptr<VisualEffectView> arrow_;
    std::shared_ptr<const VisualEffect> material_ = GlassEffect::effectWithStyle(GlassEffectStyle::Regular);
    // The two in one outline, in place of the glass.
    std::shared_ptr<ShapeView> surface_ = ShapeView::create(Shape::rectangle());
    // The material that was asked for, in that outline.
    std::shared_ptr<VisualEffectView> background_;
    std::shared_ptr<ShapeView> backgroundMask_ = ShapeView::create(Shape::rectangle());
    bool hasBackground_ = false;
    PopoverArrowDirection direction_ = PopoverArrowDirection::None;
    lightmorph::Point anchor_;
    std::array<double, 4> corners_{};
    double scale_ = 1;
    std::unique_ptr<Morph> morph_;
};

class MorphAnimator final : public AnimatedTransitioning {
    public:
    MorphAnimator(std::shared_ptr<PopoverView> view, std::function<void()> recede)
        : view_(std::move(view)), recede_(std::move(recede)) {}

    double transitionDuration(const TransitionContext &) const override {
        return recede_ ? morphClosingDuration : transitionOf(false).openingDuration;
    }

    void animateTransition(const std::shared_ptr<TransitionContext> &context) override {
        if (recede_) {
            view_->close(recede_);
        } else {
            view_->open(context->isAnimated());
        }
        context->animate(
            transitionDuration(*context), [view = view_, closes = bool(recede_)](double progress) {
                if (closes && progress >= 1) {
                    view->didClose();
                }
            }
        );
    }

    private:
    std::shared_ptr<PopoverView> view_;
    // Set when it closes.
    std::function<void()> recede_;
};

class TransitionAnimator final : public AnimatedTransitioning {
    public:
    TransitionAnimator(const std::shared_ptr<PopoverPresentationController> &presentation, bool presenting)
        : presentation_(presentation), transition_(transitionOf(presentation->panel_)),
          presenting_(presenting) {}

    double transitionDuration(const TransitionContext &context) const override {
        if (const auto presentation = presentation_.lock(); presentation && presentation->fades()) {
            return presenting_ ? 0 : alignedPanelFading;
        }
        return presenting_                        ? transition_.openingDuration
               : isOnMac(context.containerView()) ? macClosingDuration
                                                  : transition_.closingDuration;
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
                const double fraction = progress >= 1           ? 1
                                        : presentation->fades() ? progress
                                                                : spring.value(1.0, progress * duration);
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
    lastSource_.reset();
    invalidateLayout();
}

std::shared_ptr<View> PopoverPresentationController::sourceView() const {
    const auto item = sourceItem_.lock();
    return item ? item->view() : sourceView_.lock();
}

void PopoverPresentationController::setSourceItem(const std::shared_ptr<BarButtonItem> &item) {
    sourceItem_ = item;
    lastSource_.reset();
    invalidateLayout();
}

void PopoverPresentationController::setSourceRect(std::optional<lightmorph::Rect> rect) {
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

void PopoverPresentationController::setBackgroundEffect(std::shared_ptr<const VisualEffect> effect) {
    backgroundEffect_ = std::move(effect);
    if (view_) {
        view_->setBackgroundEffect(backgroundEffect_);
    }
}

void PopoverPresentationController::setShowsBackground(bool shows) {
    if (std::exchange(showsBackground_, shows) != shows && view_) {
        view_->setShowsBackground(shows);
    }
}

void PopoverPresentationController::invalidateLayout() {
    side_.reset();
    if (const auto container = containerView()) {
        container->setNeedsLayout();
    }
}

void PopoverPresentationController::setPanelAlignment(std::optional<PopoverPanelAlignment> alignment) {
    panelAlignment_ = alignment;
    invalidateLayout();
}

void PopoverPresentationController::setCornerRadius(std::optional<double> radius) {
    cornerRadius_ = radius;
    if (view_) {
        view_->setCornerRadius(shownCornerRadius());
    }
}

std::optional<double> PopoverPresentationController::shownCornerRadius() const {
    if (cornerRadius_ || !isPanel()) {
        return cornerRadius_;
    }
    return panelAlignment_ && isOnMac(sourceView()) ? alignedPanelCornerRadius : panelCornerRadius;
}

bool PopoverPresentationController::fades() const {
    return panelAlignment_ && isOnMac(containerView());
}

PopoverArrowDirection PopoverPresentationController::arrowDirection() const {
    return containerView() && !isPanel() ? placement().direction : PopoverArrowDirection::None;
}

std::shared_ptr<View> PopoverPresentationController::presentedView() const {
    if (!view_) {
        const auto controller = presentedViewController();
        if (!controller) {
            return nullptr;
        }
        view_ = std::make_shared<detail::popover::PopoverView>(controller->view(), backdropGroupName_);
        view_->install();
        view_->setCornerRadius(shownCornerRadius());
        view_->setBackgroundEffect(backgroundEffect_);
        if (!showsBackground_) {
            view_->setShowsBackground(false);
        }
    }
    return view_;
}

PopoverPresentationController::Source PopoverPresentationController::source() const {
    const auto container = containerView();
    const auto view = sourceView();
    std::optional<lightmorph::Rect> frame;
    if (view && container && view->window()) {
        frame = frameIn(container, *view, sourceRect_.value_or(view->bounds()));
    } else if (container && observer_) {
        frame = observer_->lastFrameIn(container);
        // One that is in no list can go too, as while the popover that it opened leaves.
        frame = frame ? frame : lastSource_;
    }
    lastSource_ = frame;
    if (!frame) {
        // Without a source it is in the middle.
        const auto bounds = container ? container->bounds() : lightmorph::Rect{};
        return {{bounds.size.width / 2, bounds.size.height / 2, 0, 0}};
    }
    bool isShown = true;
    const auto limit = [&](double &origin, double &length, double least, double extent) {
        const double end = origin + length, most = least + extent;
        isShown = isShown && end > least && origin < most;
        origin = std::clamp(origin, least, most);
        length = std::clamp(end, least, most) - origin;
    };
    for (const auto &observed :
         observer_ ? observer_->scrollViews() : std::vector<std::weak_ptr<ScrollView>>{}) {
        const auto scrollView = observed.lock();
        if (!scrollView) {
            continue;
        }
        const auto inset = scrollView->adjustedContentInset();
        auto bounds = scrollView->bounds();
        bounds.origin.x += inset.left_;
        bounds.origin.y += inset.top_;
        bounds.size.width = std::max(0.0, bounds.size.width - inset.left_ - inset.right_);
        bounds.size.height = std::max(0.0, bounds.size.height - inset.top_ - inset.bottom_);
        if (const auto shown = frameIn(container, *scrollView, bounds)) {
            limit(frame->origin.x, frame->size.width, shown->origin.x, shown->size.width);
            limit(frame->origin.y, frame->size.height, shown->origin.y, shown->size.height);
        }
    }
    return {*frame, isShown};
}

PopoverPresentationController::Placement PopoverPresentationController::placement() const {
    const auto container = containerView();
    const auto controller = presentedViewController();
    if (!container || !controller) {
        return {};
    }
    const auto safe = container->safeAreaInsets();
    const auto bounds = container->bounds().size;
    const double left = std::max(safe.left, margins_.left);
    const double top = std::max(safe.top, margins_.top);
    const double right = std::max(left, bounds.width - std::max(safe.right, margins_.right));
    const double bottom = std::max(top, bounds.height - std::max(safe.bottom, margins_.bottom));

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
    if (isPanel()) {
        return panelPlacement(size, {top, left, bottom, right});
    }
    if (view_ && view_->morphSource()) {
        return morphPlacement(size, {top, left, bottom, right});
    }
    const auto [source, isShown] = this->source();
    const double sourceRight = source.origin.x + source.size.width;
    const double sourceBottom = source.origin.y + source.size.height;

    struct Side {
        PopoverArrowDirection direction;
        bool vertical;
        lightmorph::Size room;
    };

    const std::array sides{
        Side{PopoverArrowDirection::Down, true, {right - left, source.origin.y - arrowLength - top}},
        Side{PopoverArrowDirection::Up, true, {right - left, bottom - sourceBottom - arrowLength}},
        Side{PopoverArrowDirection::Left, false, {right - sourceRight - arrowLength, bottom - top}},
        Side{PopoverArrowDirection::Right, false, {source.origin.x - arrowLength - left, bottom - top}},
    };
    // As measured in iOS 27, by what it shows, then whether its arrow is away from its corners, then how
    // far it is moved to stay within the edges, and then the closest to the source.
    const auto rank = [&](const Side &side) {
        const double shown =
            std::clamp(side.room.width, 0.0, size.width) * std::clamp(side.room.height, 0.0, size.height);
        const double length = side.vertical ? size.width : size.height;
        const double middle = side.vertical ? source.origin.x + source.size.width / 2
                                            : source.origin.y + source.size.height / 2;
        const double least = side.vertical ? left : top;
        const double start = std::clamp(
            middle - length / 2, least, std::max(least, (side.vertical ? right : bottom) - length)
        );
        return std::tuple{
            -shown,
            side_ && *side_ != side.direction,
            std::min(middle - start, start + length - middle) < phoneCornerRadius,
            std::round(std::abs(start + length / 2 - middle)),
            side.vertical ? source.size.height + size.height : source.size.width + size.width,
        };
    };
    const Side *chosen = nullptr;
    for (const auto &side : sides) {
        if ((static_cast<unsigned>(permitted_) & static_cast<unsigned>(side.direction)) != 0 &&
            (!chosen || rank(side) < rank(*chosen))) {
            chosen = &side;
        }
    }
    const Side none{PopoverArrowDirection::None, true, {right - left, bottom - top}};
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
    lightmorph::Point anchor{
        source.origin.x + source.size.width / 2, source.origin.y + source.size.height / 2
    };
    lightmorph::Point origin{anchor.x - size.width / 2, anchor.y - size.height / 2};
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
    if (!isShown && chosen != &none) {
        // The arrow has nothing to point at, and the rest stays where it is.
        (vertical ? size.height : size.width) -= arrowLength;
        origin.x += chosen->direction == PopoverArrowDirection::Left ? arrowLength : 0;
        origin.y += chosen->direction == PopoverArrowDirection::Up ? arrowLength : 0;
        return {
            {origin.x, origin.y, size.width, size.height},
            PopoverArrowDirection::None,
            {origin.x + size.width / 2, origin.y + size.height / 2}
        };
    }
    return {{origin.x, origin.y, size.width, size.height}, chosen->direction, anchor};
}

// The edges are where it may be. A date picker's ends a little before the middle of the source, on the side
// with more room, and the others are below their source if they fit there.
PopoverPresentationController::Placement
PopoverPresentationController::panelPlacement(lightmorph::Size size, const EdgeInsets &edges) const {
    const auto source = this->source().frame;
    const auto container = containerView();
    const lightmorph::Point middle{
        source.origin.x + source.size.width / 2, source.origin.y + source.size.height / 2
    };
    const double scale = std::max(1.0, container->traitCollection().displayScale);
    const auto pixel = [&](double value) { return std::ceil(value * scale - 0.001) / scale; };
    const auto within = [](double value, double least, double most) {
        return std::clamp(value, least, std::max(least, most));
    };
    const double apart = panelAlignment_ ? source.size.height / 2 + alignedPanelGap : panelGap;
    const double roomBelow = edges.bottom - middle.y - apart;
    const double roomAbove = middle.y - apart - edges.top;
    const bool below = roomBelow >= roomAbove || (panelAlignment_ && roomBelow >= size.height);
    if (panelAlignment_) {
        size.width = std::clamp(size.width, 0.0, std::max(0.0, edges.right - edges.left));
        size.height = std::clamp(size.height, 0.0, std::max(0.0, below ? roomBelow : roomAbove));
    }
    const bool reversed =
        container->effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    const bool startsAtSource = (panelAlignment_ == PopoverPanelAlignment::Leading) != reversed;
    const double start =
        !panelAlignment_ ? (reversed ? pixel(middle.x + panelGap) : pixel(middle.x - panelGap) - size.width)
        : startsAtSource ? source.origin.x
                         : source.origin.x + source.size.width - size.width;
    const lightmorph::Rect frame{
        within(start, edges.left, edges.right - size.width),
        within(
            below ? pixel(middle.y + apart) : pixel(middle.y - apart) - size.height,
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

PopoverPresentationController::Placement
PopoverPresentationController::morphPlacement(lightmorph::Size size, const EdgeInsets &edges) const {
    const auto &group = view_->morphSource()->groupRect;
    const auto &item = view_->morphSource()->itemRect;
    const auto container = containerView();
    const lightmorph::Point middle{item.origin.x + item.size.width / 2, item.origin.y + item.size.height / 2};
    const bool below = middle.y <= container->bounds().size.height / 2;
    const double bottom = std::min(
        group.origin.y + group.size.height,
        container->bounds().size.height - container->safeAreaInsets().bottom
    );
    size.width = std::clamp(size.width, 0.0, std::max(0.0, edges.right - edges.left));
    size.height = std::clamp(
        size.height, 0.0, std::max(0.0, below ? edges.bottom - group.origin.y : bottom - edges.top)
    );
    const lightmorph::Rect frame{
        std::round(std::clamp(middle.x - size.width / 2, edges.left, edges.right - size.width)),
        below ? group.origin.y : bottom - size.height,
        size.width,
        size.height
    };
    return {
        frame,
        PopoverArrowDirection::None,
        {std::clamp(middle.x, frame.origin.x, frame.origin.x + size.width),
         std::clamp(middle.y, frame.origin.y, frame.origin.y + size.height)}
    };
}

lightmorph::Rect PopoverPresentationController::frameOfPresentedViewInContainerView() const {
    return placement().frame;
}

void PopoverPresentationController::presentationTransitionWillBegin() {
    if (!backdrop_) {
        backdrop_ = std::make_shared<detail::popover::BackdropView>();
        backdrop_->pressed = [weak = std::weak_ptr(shared_from_this())] {
            const auto self = std::static_pointer_cast<PopoverPresentationController>(weak.lock());
            return self && self->dismissFromOutside();
        };
        backdrop_->passthrough->setShouldInteract([this](lightmorph::Point point) {
            return !isOnMac(containerView()) && isBeneath(point);
        });
        backdrop_->press->setShouldReceive([this](const PointerEvent &event) {
            if (!isOnMac(containerView()) || !isBeneath(event.location)) {
                return false;
            }
            // A press on the source is to close it, and not to open it again.
            const auto point = containerView()->window()->convertPointToView(event.location, containerView());
            const auto frame = source().frame;
            backdrop_->press->setCancelsTouchesInView(
                point && point->x >= frame.origin.x && point->x < frame.origin.x + frame.size.width &&
                point->y >= frame.origin.y && point->y < frame.origin.y + frame.size.height
            );
            return true;
        });
        backdrop_->install();
        observer_ = std::make_shared<detail::popover::SourceObserver>(*this);
    }
    side_.reset();
    containerView()->insertSubview(backdrop_, 0);
    backdrop_->setFrame(containerView()->bounds());
    keepBeneathInteractive();
    observer_->observe(sourceView());
    apply(0);
}

void PopoverPresentationController::dismissalTransitionWillBegin() {
    keepBeneathInteractive();
}

bool PopoverPresentationController::isPassthrough() const {
    const auto controller = presentedViewController();
    return controller && !controller->isModalInPresentation();
}

bool PopoverPresentationController::dimsTint() const {
    return !isPanel() && !isOnMac(containerView());
}

bool PopoverPresentationController::isBeneath(lightmorph::Point point) const {
    const auto controller = presentedViewController();
    const auto container = containerView();
    const auto window = container ? container->window() : nullptr;
    if (!window || !isPassthrough() || controller->presentedViewController()) {
        return false;
    }
    // Menus are in front of it.
    const auto parent = container->superview();
    auto hit = window->hitTest(point);
    while (hit && hit->superview() != parent) {
        hit = hit->superview();
    }
    const auto views = parent->subviews();
    return hit && std::ranges::find(views, hit) < std::ranges::find(views, container);
}

// A transition takes the touches of both views.
void PopoverPresentationController::keepBeneathInteractive() {
    const auto beneath = viewBeneath();
    if (beneath && isPassthrough()) {
        beneath->setUserInteractionEnabled(true);
    }
}

void PopoverPresentationController::sourceDidMove() {
    if (!placed_ || !view_ || view_->superview() != containerView() || view_->isClosing()) {
        return;
    }
    if (!side_ && placed_->direction != PopoverArrowDirection::None) {
        side_ = placed_->direction;
    }
    const auto next = placement();
    if (next == *placed_) {
        return;
    }
    if (progress_ == 1 && next.direction != placed_->direction &&
        next.direction != PopoverArrowDirection::None && next.direction != *side_) {
        side_ = next.direction;
        View::animateSpring(resizeDuration, resizeBounce, 0, 0, {}, [&] { place(next, 1); });
    } else {
        apply(progress_);
    }
}

void PopoverPresentationController::presentationTransitionDidEnd(bool completed) {
    apply(1);
    if (!completed && backdrop_) {
        backdrop_->removeFromSuperview();
    }
}

void PopoverPresentationController::dismissalTransitionDidEnd(bool completed) {
    if (completed && view_) {
        view_->setMorphSource(std::nullopt);
    }
    apply(1);
    if (completed && backdrop_) {
        backdrop_->removeFromSuperview();
        observer_->observe(nullptr);
    }
}

void PopoverPresentationController::containerViewWillLayoutSubviews() {
    const auto container = containerView();
    if (backdrop_) {
        backdrop_->setFrame(container->bounds());
    }
    if (view_ && view_->isClosing()) {
        return;
    }
    if (view_) {
        view_->updateMorphSource();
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
    if (fades()) {
        view_->point(PopoverArrowDirection::None, anchor, 1, std::nullopt);
        view_->setBounds({0, 0, frame.size.width, frame.size.height});
        view_->setCenter({frame.origin.x + frame.size.width / 2, frame.origin.y + frame.size.height / 2});
        view_->setAlpha(static_cast<float>(std::clamp(progress, 0.0, 1.0)));
        return;
    }
    const double right = frame.origin.x + frame.size.width;
    const double bottom = frame.origin.y + frame.size.height;
    // The edge at the source stays, and the opposite one goes out with the length.
    auto shown = frame;
    const auto &transition = transitionOf(panel_);
    if (view_->morphSource()) {
        progress = 1;
    }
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
    std::optional<lightmorph::Size> content;
    if (progress != 1) {
        content = frame.size;
        if (isPanel()) {
            // It has no arrow.
        } else if (direction == PopoverArrowDirection::Up || direction == PopoverArrowDirection::Down) {
            content->height -= arrowLength;
        } else if (direction != PopoverArrowDirection::None) {
            content->width -= arrowLength;
        }
    }
    view_->point(isPanel() ? PopoverArrowDirection::None : direction, anchor, scale, content);
    view_->setBounds({0, 0, shown.size.width, shown.size.height});
    view_->setCenter(
        {std::lerp(anchor.x, shown.origin.x + shown.size.width / 2, scale),
         std::lerp(anchor.y, shown.origin.y + shown.size.height / 2, scale)}
    );
    view_->setTransform(
        progress == 1 ? lightmorph::Transform3D{} : lightmorph::Transform3D::scale(scale, scale)
    );
    view_->setAlpha(static_cast<float>(std::clamp(progress, 0.0, 1.0)));
}

std::shared_ptr<AnimatedTransitioning>
PopoverPresentationController::preferredAnimationController(bool presenting) {
    const auto item = sourceItem_.lock();
    if (presenting && item && item->view() && !backgroundEffect_ &&
        item->view()->traitCollection().userInterfaceIdiom != UserInterfaceIdiom::Mac) {
        presentedView();
        view_->setMorphSource(item->glassSource());
    }
    if (view_ && view_->morphSource()) {
        std::function<void()> recede;
        if (!presenting) {
            recede = [view = view_, placement = placed_.value_or(placement())] {
                const auto &[frame, direction, anchor] = placement;
                const double x = frame.origin.x + frame.size.width / 2;
                const double y = frame.origin.y + frame.size.height / 2;
                view->setCenter(
                    {std::lerp(anchor.x, x, morphClosedScale), std::lerp(anchor.y, y, morphClosedScale)}
                );
                view->setTransform(lightmorph::Transform3D::scale(morphClosedScale, morphClosedScale));
                view->setAlpha(0);
            };
        }
        return std::make_shared<detail::popover::MorphAnimator>(view_, std::move(recede));
    }
    return std::make_shared<detail::popover::TransitionAnimator>(
        std::static_pointer_cast<PopoverPresentationController>(shared_from_this()), presenting
    );
}

bool PopoverPresentationController::dismissForEscape() {
    dismissFromOutside();
    return true;
}

bool PopoverPresentationController::dismissFromOutside() {
    const auto controller = presentedViewController();
    const auto lifetime = shared_from_this();
    const auto observer = delegate();
    if (!controller || controller->isTransitioning() || controller->isModalInPresentation() ||
        (observer && !observer->popoverPresentationControllerShouldDismiss(*this))) {
        return false;
    }
    if (const auto sheet = actionSheet(controller)) {
        sheet->cancel();
        return true;
    }
    controller->dismiss(true, [weak = std::weak_ptr(lifetime)](bool completed) {
        const auto self = std::static_pointer_cast<PopoverPresentationController>(weak.lock());
        const auto observer = self ? self->delegate() : nullptr;
        if (completed && observer) {
            observer->popoverPresentationControllerDidDismiss(*self);
        }
    });
    return true;
}
} // namespace morphglass
