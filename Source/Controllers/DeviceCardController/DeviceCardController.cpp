//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Controllers/DeviceCardController/DeviceCardController.h"
#include "Morphglass/Animation/Animation.h"
#include "Morphglass/Controllers/Presentation/PresentationController.h"
#include "Morphglass/Controllers/Transition/TransitioningDelegate.h"
#include "Morphglass/Gestures/PanGestureRecognizer/PanGestureRecognizer.h"
#include "Morphglass/Gestures/TapGestureRecognizer/TapGestureRecognizer.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/ShapeView/ShapeView.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace morphglass {
namespace detail::deviceCard {
namespace {
// Measured on iOS 27 with AirPods to connect, and on iOS 15 with their batteries, in points.
constexpr double margin = 6;
constexpr double maximumWidth = 390;
// In the middle of a tablet.
constexpr double centeredWidth = 400;
constexpr double centeredCornerRadius = 13;
// Of a screen without round corners.
constexpr double cornerRadius = 56;
constexpr double titleTop = 36;
// So that a title does not reach the close button.
constexpr double titleInset = 60;
constexpr double closeInset = 28;
constexpr double closeSide = 30;
constexpr double contentInset = 33;
// All of these are below the title.
constexpr double pictureCenter = 110;
constexpr lightmorph::Size pictureSize{207, 178};
constexpr double pictureCenterAboveBatteries = 86;
constexpr double pictureHeightAboveBatteries = 148;
constexpr lightmorph::Size partPictureSize{142, 107};
constexpr double partPictureSpacing = 10;
constexpr double batteryCenter = 190;
constexpr double percentCenter = 213;
constexpr double nameCenter = 235;
constexpr double textTop = 223;
constexpr double textTopBelowBatteries = 254;
constexpr double bottomBelowPicture = 233;
constexpr double bottomBelowBatteries = 294;
constexpr double textSpacing = 7.5;
constexpr double buttonHeight = 51;
constexpr double bottomInset = 34;

constexpr double dimming = 0.6;
constexpr double movingDuration = 0.5;

lightmorph::Rect centered(double x, double y, lightmorph::Size size) {
    return {x - size.width / 2, y - size.height / 2, size.width, size.height};
}

lightmorph::Size fitted(const View &view, lightmorph::Size room) {
    const auto size = view.sizeThatFits(room);
    if (size.width <= 0 || size.height <= 0) {
        return room;
    }
    const double scale = std::min(room.width / size.width, room.height / size.height);
    return {size.width * scale, size.height * scale};
}

Color background() {
    return Color::dynamic([](const TraitCollection &traits) {
        auto elevated = traits;
        elevated.userInterfaceLevel = UserInterfaceLevel::Elevated;
        return Color::systemBackground().resolvedColor(elevated);
    });
}

std::shared_ptr<Label> makeLabel(std::string text, const Font &font, const Color &color, size_t lines = 1) {
    const auto label = std::make_shared<Label>();
    label->setText(std::move(text));
    label->setFont(font);
    label->setTextColor(color);
    label->setTextAlignment(TextAlignment::Center);
    label->setNumberOfLines(lines);
    return label;
}
} // namespace

// Green up to its level, or red when little is left.
class BatteryView final : public View {
    public:
    static constexpr lightmorph::Size size{36, 14.6};

    void install() {
        const auto gray = Color::label().withAlphaComponent(0.35);
        outline_ = ShapeView::create(Shape::roundedRectangle(4.5), std::nullopt);
        outline_->setStroke(gray);
        outline_->setStrokeStyle({.lineWidth = 1.2, .isInside = true});
        // The end of an ellipse.
        end_ = ShapeView::create(
            Shape::custom(
                "BatteryEnd",
                [](lightmorph::Rect rect, const std::vector<double> &) {
                    lightmorph::Path path;
                    const double right = rect.origin.x + rect.size.width;
                    const double bottom = rect.origin.y + rect.size.height;
                    path.moveToPoint({rect.origin.x, rect.origin.y});
                    path.addCurveToPoint(
                        {rect.origin.x, bottom},
                        {right, rect.origin.y + rect.size.height * 0.1},
                        {right, bottom - rect.size.height * 0.1}
                    );
                    path.closeSubpath();
                    return path;
                }
            ),
            gray
        );
        level_ = ShapeView::create(Shape::roundedRectangle(2.5), Color::systemGreen());
        const auto bolt = Shape::custom("Bolt", [](lightmorph::Rect rect, const std::vector<double> &) {
            constexpr double points[][2] = {
                {0.72, 0}, {0, 0.56}, {0.42, 0.58}, {0.27, 1}, {1, 0.43}, {0.58, 0.41}
            };
            lightmorph::Path path;
            for (const auto &point : points) {
                const lightmorph::path::Vec2 place{
                    rect.origin.x + rect.size.width * point[0], rect.origin.y + rect.size.height * point[1]
                };
                &point == &points[0] ? path.moveToPoint(place) : path.addLineToPoint(place);
            }
            path.closeSubpath();
            return path;
        });
        // Around it there is some of the card.
        halo_ = ShapeView::create(bolt, background());
        halo_->setStroke(background());
        halo_->setStrokeStyle({.lineWidth = 2.6, .lineJoin = lightmorph::path::LineJoin::Round});
        bolt_ = ShapeView::create(bolt, Color::label());
        for (const auto &view : {outline_, end_, level_, halo_, bolt_}) {
            addSubview(view);
        }
        setUserInteractionEnabled(false);
    }

    void set(double level, bool charging) {
        value_ = std::clamp(level, 0.0, 1.0);
        level_->setFill(value_ > 0.2 || charging ? Color::systemGreen() : Color::systemRed());
        halo_->setAlpha(charging ? 1 : 0);
        bolt_->setAlpha(charging ? 1 : 0);
        setNeedsLayout();
    }

    lightmorph::Size sizeThatFits(lightmorph::Size) const override {
        return size;
    }

    protected:
    void layoutSubviews() override {
        constexpr double body = 32.2;
        constexpr double inset = 2;
        outline_->setFrame({0, 0, body, size.height});
        end_->setFrame({body + 1.4, (size.height - 5) / 2, 2.4, 5});
        // What is almost empty is still a round mark.
        const double width = std::max(value_ * (body - 2 * inset), value_ > 0 ? 3.0 : 0.0);
        level_->setFrame({inset, inset, width, size.height - 2 * inset});
        const auto bolt = centered(body / 2, size.height / 2, {10, 14.6});
        halo_->setFrame(bolt);
        bolt_->setFrame(bolt);
    }

    private:
    double value_ = 0;
    std::shared_ptr<ShapeView> outline_;
    std::shared_ptr<ShapeView> end_;
    std::shared_ptr<ShapeView> level_;
    std::shared_ptr<ShapeView> halo_;
    std::shared_ptr<ShapeView> bolt_;
};

class CardView final : public View {
    public:
    std::function<void()> closed;
    std::function<void(PanGestureRecognizer &)> dragged;

    void install() {
        setBackgroundColor(background());
        layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
        setClipsToBounds(true);
        const auto self = std::static_pointer_cast<CardView>(shared_from_this());
        const std::weak_ptr<CardView> weak = self;
        close_ = std::make_shared<Button>(ButtonType::Close);
        close_->setBackgroundColor(Color::tertiarySystemFill());
        close_->layer()->setCornerRadius(closeSide / 2);
        close_->setImage(
            Image::systemNamed(
                "xmark", ImageSymbolConfiguration::withPointSize(14, ImageSymbolWeight::Semibold)
            )
        );
        close_->setTintColor(Color::label());
        close_->setAction([weak](auto) {
            if (const auto view = weak.lock(); view && view->closed) {
                view->closed();
            }
        });
        addSubview(close_);
        const auto pan = std::make_shared<PanGestureRecognizer>();
        pan->addTarget(self, &CardView::handlePan);
        addGestureRecognizer(pan);
    }

    // On screen what it no longer has fades away, and what is new appears in its place.
    void show(const DeviceCard &card) {
        const auto before = parts();
        update(card);
        const auto now = parts();
        const auto has = [](const auto &views, const auto &view) {
            return std::find(views.begin(), views.end(), view) != views.end();
        };
        const bool animated = window() && bounds().size.width > 0;
        std::vector<std::shared_ptr<View>> arriving;
        for (const auto &view : now) {
            if (view->superview().get() != this) {
                addSubview(view);
                arriving.push_back(view);
            }
        }
        if (!animated) {
            for (const auto &view : before) {
                if (!has(now, view)) {
                    view->removeFromSuperview();
                }
            }
            setNeedsLayout();
            return;
        }
        View::performWithoutAnimation([&] {
            for (const auto &[view, frame] : arrangement(bounds().size.width).frames) {
                if (has(arriving, view)) {
                    view->setFrame(frame);
                    view->layoutIfNeeded();
                    view->setAlpha(0);
                }
            }
        });
        const std::weak_ptr<CardView> weak = std::static_pointer_cast<CardView>(shared_from_this());
        // After what leaves its place, so that they are not read one over the other.
        const bool replaces =
            !std::all_of(before.begin(), before.end(), [&](const auto &view) { return has(now, view); });
        Animation::easeInOut(0.25).delay(replaces ? 0.12 : 0).perform([&] {
            for (const auto &view : now) {
                view->setAlpha(1);
            }
        });
        for (const auto &view : before) {
            if (has(now, view)) {
                continue;
            }
            Animation::easeInOut(0.2).perform(
                [&] { view->setAlpha(0); },
                [weak, view, has](bool) {
                    // Unless it came back meanwhile.
                    const auto card = weak.lock();
                    if (!card || !has(card->parts(), view)) {
                        view->removeFromSuperview();
                        view->setAlpha(1);
                    }
                }
            );
        }
        setNeedsLayout();
    }

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override {
        return {size.width, arrangement(size.width).height};
    }

    protected:
    void layoutSubviews() override {
        const double width = bounds().size.width;
        const bool mirrored =
            effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
        close_->setFrame(
            {mirrored ? closeInset : width - closeInset - closeSide, closeInset, closeSide, closeSide}
        );
        for (const auto &[view, frame] : arrangement(width).frames) {
            view->setFrame(frame);
        }
    }

    private:
    struct Column {
        std::shared_ptr<View> picture;
        std::shared_ptr<BatteryView> battery;
        std::shared_ptr<Label> percent;
        std::shared_ptr<Label> name;
    };

    struct Arrangement {
        std::vector<std::pair<std::shared_ptr<View>, lightmorph::Rect>> frames;
        double height = 0;
    };

    void handlePan(PanGestureRecognizer &recognizer) {
        if (dragged) {
            dragged(recognizer);
        }
    }

    // Keeps what says the same.
    static void setText(
        std::shared_ptr<Label> &label,
        const std::string &text,
        const Font &font,
        const Color &color,
        size_t lines = 1
    ) {
        if (text.empty()) {
            label = nullptr;
        } else if (!label || label->text() != text) {
            label = makeLabel(text, font, color, lines);
        }
    }

    void update(const DeviceCard &card) {
        setText(title_, card.name, Font::systemFont(28, FontWeight::Bold), Color::label(), 2);
        picture_ = card.picture;
        columns_.resize(card.parts.size());
        for (size_t index = 0; index < columns_.size(); ++index) {
            const auto &part = card.parts[index];
            auto &column = columns_[index];
            column.picture = card.picture ? nullptr : part.picture;
            if (!part.batteryLevel) {
                column = {column.picture, nullptr, nullptr, nullptr};
                continue;
            }
            const double level = std::clamp(*part.batteryLevel, 0.0, 1.0);
            if (!column.battery) {
                column.battery = std::make_shared<BatteryView>();
                column.battery->install();
                // It arrives as it is, and only what changes later is seen to change.
                View::performWithoutAnimation([&] { column.battery->set(level, part.isCharging); });
                column.percent = makeLabel("", Font::systemFont(17), Color::label());
            }
            column.battery->set(level, part.isCharging);
            column.percent->setText(std::to_string(std::lround(level * 100)) + "%");
            setText(column.name, part.name, Font::systemFont(13), Color::secondaryLabel());
        }
        setText(message_, card.message, Font::systemFont(11), Color::secondaryLabel(), 0);
        if (card.actionTitle.empty()) {
            action_ = nullptr;
            return;
        }
        if (!action_) {
            action_ = std::make_shared<Button>();
        }
        ButtonConfiguration configuration;
        configuration.style = ButtonConfiguration::Style::Filled;
        configuration.title = card.actionTitle;
        configuration.titleFont = Font::systemFont(17, FontWeight::Semibold);
        configuration.cornerRadius = ButtonConfiguration::capsule;
        action_->setConfiguration(configuration);
        action_->setEnabled(card.action != nullptr);
        action_->setAction([action = card.action](auto) {
            if (action) {
                action();
            }
        });
    }

    std::vector<std::shared_ptr<View>> parts() const {
        std::vector<std::shared_ptr<View>> all{title_, picture_};
        for (const auto &column : columns_) {
            all.insert(all.end(), {column.picture, column.battery, column.percent, column.name});
        }
        all.insert(all.end(), {message_, action_});
        std::erase(all, nullptr);
        return all;
    }

    // The pictures give what a phone on its side does not have.
    Arrangement arrangement(double width) const {
        const auto natural = arrangement(width, 0);
        const auto container = superview();
        const double excess = container ? natural.height + 2 * margin - container->bounds().size.height : 0;
        return excess > 0 ? arrangement(width, std::min(excess, partPictureSize.height / 2)) : natural;
    }

    Arrangement arrangement(double width, double excess) const {
        Arrangement result;
        const double middle = width / 2;
        const double room = std::max(0.0, width - 2 * contentInset);
        const auto put = [&](const std::shared_ptr<View> &view, lightmorph::Rect frame) {
            if (view) {
                result.frames.emplace_back(view, frame);
            }
        };
        double top = titleTop;
        if (title_) {
            const double titleRoom = std::max(0.0, width - 2 * titleInset);
            const double height = title_->sizeThatFits({titleRoom, 1000}).height;
            put(title_, {titleInset, top, titleRoom, height});
            top += height;
        }
        const bool levels = std::any_of(columns_.begin(), columns_.end(), [](const Column &column) {
            return column.battery != nullptr;
        });
        if (picture_) {
            const double height = (levels ? pictureHeightAboveBatteries : pictureSize.height) - excess;
            const lightmorph::Size size{std::min(room, levels ? room : pictureSize.width), height};
            put(picture_,
                centered(
                    middle,
                    top + (levels ? pictureCenterAboveBatteries : pictureCenter) - excess / 2,
                    fitted(*picture_, size)
                ));
        }
        const double below = top - excess;
        const double pitch = columns_.empty() ? 0 : room / static_cast<double>(columns_.size());
        for (size_t index = 0; index < columns_.size(); ++index) {
            const auto &column = columns_[index];
            const double x = contentInset + pitch * (static_cast<double>(index) + 0.5);
            const auto line = [&](const std::shared_ptr<Label> &label, double y) {
                if (label) {
                    put(label, centered(x, below + y, {pitch, label->font().lineHeight()}));
                }
            };
            if (column.picture) {
                const double side = std::max(0.0, pitch - 2 * partPictureSpacing);
                const lightmorph::Size size{
                    std::min(side, partPictureSize.width), partPictureSize.height - excess
                };
                put(column.picture,
                    centered(x, top + pictureCenter - excess / 2, fitted(*column.picture, size)));
            }
            if (column.battery) {
                put(column.battery, centered(x, below + batteryCenter, BatteryView::size));
            }
            line(column.percent, percentCenter);
            line(column.name, nameCenter);
        }
        if (!message_ && !action_) {
            result.height = below + (levels ? bottomBelowBatteries : bottomBelowPicture);
            return result;
        }
        double y = below + (levels ? textTopBelowBatteries : textTop);
        if (message_) {
            const double height = message_->sizeThatFits({room, 1000}).height;
            put(message_, {contentInset, y, room, height});
            y += height + (action_ ? textSpacing : 0);
        }
        if (action_) {
            put(action_, {contentInset, y, room, buttonHeight});
            y += buttonHeight;
        }
        result.height = y + bottomInset;
        return result;
    }

    std::shared_ptr<Button> close_;
    std::shared_ptr<Label> title_;
    std::shared_ptr<View> picture_;
    std::vector<Column> columns_;
    std::shared_ptr<Label> message_;
    std::shared_ptr<Button> action_;
};

namespace {
class DimmingView final : public View {
    public:
    std::function<void()> tapped;

    void handleTap() {
        tapped();
    }
};

// The card at the bottom of a phone, with corners that follow those of the screen, and in the middle where
// the width is regular.
class CardPresentationController final : public PresentationController {
    public:
    using PresentationController::PresentationController;

    lightmorph::Rect frameOfPresentedViewInContainerView() const override {
        const auto container = containerView();
        const auto view = presentedView();
        if (!container || !view) {
            return {};
        }
        const auto bounds = container->bounds().size;
        const auto safe = container->safeAreaInsets();
        const double left = std::max(margin, safe.left);
        const double right = std::max(margin, safe.right);
        const double width =
            std::clamp(bounds.width - left - right, 0.0, isCentered() ? centeredWidth : maximumWidth);
        const double height = view->sizeThatFits({width, bounds.height}).height;
        const double x = (left + bounds.width - right - width) / 2;
        return {
            x, isCentered() ? (bounds.height - height) / 2 : bounds.height - margin - height, width, height
        };
    }

    bool shouldRemovePresentersView() const override {
        return false;
    }

    bool dimsTint() const override {
        return true;
    }

    bool dismissForEscape() override {
        dismiss();
        return true;
    }

    void presentationTransitionWillBegin() override {
        const std::weak_ptr<CardPresentationController> weak =
            std::static_pointer_cast<CardPresentationController>(shared_from_this());
        if (!dimming_) {
            dimming_ = std::make_shared<DimmingView>();
            dimming_->setBackgroundColor(Color::black().withAlphaComponent(static_cast<float>(dimming)));
            dimming_->tapped = [weak] {
                if (const auto self = weak.lock()) {
                    self->dismiss();
                }
            };
            const auto tap = std::make_shared<TapGestureRecognizer>();
            tap->addTarget(dimming_, &DimmingView::handleTap);
            dimming_->addGestureRecognizer(tap);
        }
        const auto card = cardView();
        card->closed = dimming_->tapped;
        card->dragged = [weak](PanGestureRecognizer &recognizer) {
            if (const auto self = weak.lock()) {
                self->drag(recognizer);
            }
        };
        containerView()->insertSubview(dimming_, 0);
        updateTintBeneath(true, true);
        moveTo(travel());
    }

    void presentationTransitionDidEnd(bool completed) override {
        if (completed) {
            moveTo(0);
        }
    }

    void dismissalTransitionWillBegin() override {
        updateTintBeneath(false, true);
    }

    void dismissalTransitionDidEnd(bool completed) override {
        if (completed) {
            dimming_->removeFromSuperview();
        } else {
            updateTintBeneath(true, true);
        }
        moveTo(0);
    }

    void containerViewWillLayoutSubviews() override {
        View::performWithoutAnimation([&] { place(); });
    }

    void changePreferredContentSize(const std::function<void()> &change) override {
        Animation::smooth(0.4).perform([&] {
            change();
            place();
            cardView()->layoutIfNeeded();
        });
    }

    // How far below its place it is.
    double offset() const {
        return offset_;
    }

    void moveTo(double offset) {
        const auto view = presentedView();
        if (!view) {
            return;
        }
        offset_ = offset;
        view->setTransform(lightmorph::Transform3D::translation(0, offset));
        dimming_->setAlpha(1 - std::clamp(offset / std::max(1.0, travel()), 0.0, 1.0));
    }

    // It comes from further than the edge, and goes as far: as high as the screen.
    double travel() const {
        return containerView()->bounds().size.height;
    }

    // From its place to below the edge.
    double distance() const {
        return containerView()->bounds().size.height - frameOfPresentedViewInContainerView().origin.y;
    }

    private:
    std::shared_ptr<CardView> cardView() const {
        return std::static_pointer_cast<CardView>(presentedView());
    }

    bool isCentered() const {
        return containerView()->traitCollection().horizontalSizeClass == UserInterfaceSizeClass::Regular;
    }

    void dismiss() {
        const auto controller = presentedViewController();
        if (controller && !controller->isTransitioning()) {
            controller->dismiss(true);
        }
    }

    void place() {
        const auto container = containerView();
        const auto view = presentedView();
        if (!container || !view || view->superview() != container) {
            return;
        }
        dimming_->setFrame(container->bounds());
        const auto frame = frameOfPresentedViewInContainerView();
        const lightmorph::Point center{
            frame.origin.x + frame.size.width / 2, frame.origin.y + frame.size.height / 2
        };
        // The same one again would end the animation towards it.
        if (view->bounds().size != frame.size || view->center() != center) {
            view->setBounds({0, 0, frame.size.width, frame.size.height});
            view->setCenter(center);
        }
        const double screen = container->containerConcentricRadiusForCorner(CornerMask::MinXMaxY);
        view->layer()->setCornerRadius(
            isCentered() ? centeredCornerRadius
            : screen > 0 ? std::max(20.0, screen - margin)
                         : cornerRadius
        );
    }

    void drag(PanGestureRecognizer &recognizer) {
        const auto controller = presentedViewController();
        if (!controller || controller->isTransitioning()) {
            return;
        }
        const double moved = recognizer.translationInView(containerView()).value_or(lightmorph::Point{}).y;
        switch (recognizer.state()) {
            case GestureState::Began:
            case GestureState::Changed: {
                // Up it only gives a little.
                const double height = std::max(1.0, distance());
                moveTo(moved >= 0 ? moved : -height * (1 - 1 / (1 - moved * 0.55 / height)) * 0.3);
                break;
            }
            case GestureState::Ended:
            case GestureState::Cancelled: {
                const double velocity =
                    recognizer.velocityInView(containerView()).value_or(lightmorph::Point{}).y;
                if (recognizer.state() == GestureState::Ended && moved + velocity * 0.2 > distance() / 2) {
                    dismiss();
                } else {
                    Animation::smooth(0.4).perform([&] { moveTo(0); });
                }
                break;
            }
            default:
                break;
        }
    }

    double offset_ = 0;
    std::shared_ptr<DimmingView> dimming_;
};

class CardTransitionAnimator final : public AnimatedTransitioning {
    public:
    explicit CardTransitionAnimator(bool presenting) : presenting_(presenting) {}

    double transitionDuration(const TransitionContext &) const override {
        return movingDuration;
    }

    void animateTransition(const std::shared_ptr<TransitionContext> &context) override {
        const auto controller =
            context->viewControllerForKey(presenting_ ? TransitionKey::To : TransitionKey::From);
        const auto presentation = std::dynamic_pointer_cast<CardPresentationController>(
            controller ? controller->presentationController() : nullptr
        );
        // It leaves from where a finger let it go.
        const double from = presentation && !presenting_ ? presentation->offset() : 0;
        context->animate(
            transitionDuration(*context), [presentation, from, presenting = presenting_](double progress) {
                if (!presentation) {
                    return;
                }
                // The system's own: a mass of 3 and a stiffness of 1000, without a bounce.
                static const Spring spring = Spring::fromResponse(0.344, 1);
                const double moved = progress >= 1 ? 1 : spring.value(1.0, progress * movingDuration);
                const double offset = presenting ? (1 - moved) * presentation->travel()
                                                 : std::lerp(from, presentation->travel(), moved);
                View::performWithoutAnimation([&] { presentation->moveTo(offset); });
            }
        );
    }

    private:
    bool presenting_;
};
} // namespace

class TransitioningDelegate final : public morphglass::TransitioningDelegate {
    public:
    std::shared_ptr<AnimatedTransitioning> animationControllerForPresentedController(
        const std::shared_ptr<ViewController> &,
        const std::shared_ptr<ViewController> &,
        const std::shared_ptr<ViewController> &
    ) override {
        return std::make_shared<CardTransitionAnimator>(true);
    }

    std::shared_ptr<AnimatedTransitioning>
    animationControllerForDismissedController(const std::shared_ptr<ViewController> &) override {
        return std::make_shared<CardTransitionAnimator>(false);
    }

    std::shared_ptr<PresentationController> presentationControllerForPresentedController(
        const std::shared_ptr<ViewController> &presented,
        const std::shared_ptr<ViewController> &presenting,
        const std::shared_ptr<ViewController> &
    ) override {
        return std::make_shared<CardPresentationController>(presented, presenting, PresentationStyle::Custom);
    }
};
} // namespace detail::deviceCard

std::shared_ptr<DeviceCardController> DeviceCardController::create(DeviceCard card) {
    return std::shared_ptr<DeviceCardController>(new DeviceCardController(std::move(card)));
}

DeviceCardController::DeviceCardController(DeviceCard card)
    : card_(std::move(card)),
      transitioningDelegate_(std::make_shared<detail::deviceCard::TransitioningDelegate>()) {
    setModalPresentationStyle(PresentationStyle::Custom);
    setTransitioningDelegate(transitioningDelegate_);
}

DeviceCardController::~DeviceCardController() = default;

void DeviceCardController::setCard(DeviceCard card) {
    card_ = std::move(card);
    const auto change = [&] { cardView_->show(card_); };
    if (const auto presentation = cardView_ ? presentationController() : nullptr) {
        presentation->changePreferredContentSize(change);
    } else if (cardView_) {
        change();
    }
}

void DeviceCardController::loadView() {
    cardView_ = std::make_shared<detail::deviceCard::CardView>();
    cardView_->install();
    cardView_->show(card_);
    setView(cardView_);
}
} // namespace morphglass
