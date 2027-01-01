//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Interactions/ToolTipInteraction/ToolTipInteraction.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Events/EventDispatcher.h"
#include "Morphglass/Events/Timer/Timer.h"
#include "Morphglass/Gestures/HoverGestureRecognizer/HoverGestureRecognizer.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/ShapeView/ShapeView.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include "Morphglass/VisualEffects/BlurEffect.h"
#include <algorithm>
#include <cmath>

namespace morphglass {
namespace {
// From when the pointer comes in, which may move meanwhile.
constexpr double showDelay = 1.5;
constexpr double hideDelay = 10;
constexpr double maximumWidth = 264;
constexpr double horizontalPadding = 7;
constexpr double verticalPadding = 3;
constexpr double cornerRadius = 5;
constexpr double lineWidth = 0.5;
// Clear of an arrow.
constexpr double pointerGap = 20;
constexpr double margin = 4;
constexpr double blurRadius = 30;
constexpr double fadeDelay = 0.3;
constexpr double fadeDuration = 0.45;
} // namespace

ToolTipInteraction::~ToolTipInteraction() {
    hide();
}

void ToolTipInteraction::setToolTip(std::string toolTip) {
    if (toolTip != toolTip_) {
        toolTip_ = std::move(toolTip);
        hide();
    }
}

void ToolTipInteraction::willMoveToView(const std::shared_ptr<View> &) {
    hide();
    if (const auto previous = view(); previous && hover_) {
        previous->removeGestureRecognizer(hover_);
    }
    hover_.reset();
}

void ToolTipInteraction::didMoveToView(const std::shared_ptr<View> &view) {
    if (view) {
        hover_ = std::make_shared<HoverGestureRecognizer>();
        hover_->addTarget(
            std::static_pointer_cast<ToolTipInteraction>(shared_from_this()), &ToolTipInteraction::hovered
        );
        view->addGestureRecognizer(hover_);
    }
}

void ToolTipInteraction::didMoveToWindow(const std::shared_ptr<Window> &, const std::shared_ptr<Window> &) {
    hide();
}

void ToolTipInteraction::hovered(HoverGestureRecognizer &gesture) {
    const auto window = view() ? view()->window() : nullptr;
    if (!window || (gesture.state() != GestureState::Began && gesture.state() != GestureState::Changed)) {
        hide();
        return;
    }
    pointer_ = gesture.locationInView(window).value_or(pointer_);
    if (tip_ || timer_ || toolTip_.empty()) {
        return;
    }
    timer_ = Timer::create(showDelay, false, [weak = weak_from_this()](Timer &) {
        if (const auto self = std::static_pointer_cast<ToolTipInteraction>(weak.lock())) {
            self->show();
        }
    });
    window->eventDispatcher()->addTimer(timer_);
}

void ToolTipInteraction::show() {
    timer_.reset();
    const auto window = view() ? view()->window() : nullptr;
    // The view may have left a pointer that rests, which tells nothing until it moves.
    const auto place = window ? window->convertPointToView(pointer_, view()) : std::nullopt;
    if (!place || !view()->pointInside(*place)) {
        return;
    }
    const bool isDark = view()->traitCollection().userInterfaceStyle == UserInterfaceStyle::Dark;
    auto label = std::make_shared<Label>();
    label->setText(toolTip_);
    label->setTextColor(Color(isDark ? lightmorph::Color{1, 1, 1, 0.9F} : lightmorph::Color{0, 0, 0, 0.7F}));
    label->setFont(Font::systemFont(11));
    label->setNumberOfLines(0);
    const auto text = label->sizeThatFits({maximumWidth - 2 * horizontalPadding, 0});
    const lightmorph::Size size{
        std::ceil(text.width) + 2 * horizontalPadding, std::ceil(text.height) + 2 * verticalPadding
    };
    label->setFrame({horizontalPadding, verticalPadding, std::ceil(text.width), std::ceil(text.height)});
    auto material = std::make_shared<VisualEffectView>(BlurEffect::effectWithBlurRadius(blurRadius));
    material->setFrame({0, 0, size.width, size.height});
    material->setClipsToBounds(true);
    material->setContinuousCornerRadius(cornerRadius);
    // shortcut: a flat color, up to 4 levels of 255 from Apple's over middle grays, until a blur takes a
    // curve.
    const float white = isDark ? 0.167F : 0.87F;
    material->contentView()->setBackgroundColor(
        Color(lightmorph::Color{white, white, white, isDark ? 0.824F : 0.902F})
    );
    material->contentView()->addSubview(label);
    tip_ = std::make_shared<View>();
    tip_->layer()->setName("ToolTip");
    tip_->setUserInteractionEnabled(false);
    tip_->layer()->setShadowColor({0, 0, 0, 1});
    tip_->layer()->setShadowOpacity(0.2f);
    tip_->layer()->setShadowRadius(6);
    tip_->layer()->setShadowOffset({0, 2});
    tip_->addSubview(material);
    const auto line = [&](double outset, float white, float light, float dark) {
        const auto view = ShapeView::create(Shape::roundedRectangle(cornerRadius + outset), std::nullopt);
        view->setStroke(Color(lightmorph::Color{white, white, white, isDark ? dark : light}));
        view->setStrokeStyle({.lineWidth = lineWidth, .isInside = true});
        view->setFrame({-outset, -outset, size.width + 2 * outset, size.height + 2 * outset});
        tip_->addSubview(view);
    };
    line(lineWidth, 0, 0.38F, 0.92F);
    line(0, 1, 0.19F, 0.16F);
    const auto bounds = window->bounds();
    const double below = pointer_.y + pointerGap;
    const double y =
        below + size.height + margin > bounds.size.height ? pointer_.y - size.height - margin : below;
    const double x =
        std::clamp(pointer_.x, margin, std::max(margin, bounds.size.width - size.width - margin));
    tip_->setFrame({x, y, size.width, size.height});
    window->addSubview(tip_);
    timer_ = Timer::create(hideDelay, false, [weak = weak_from_this()](Timer &) {
        if (const auto self = std::static_pointer_cast<ToolTipInteraction>(weak.lock())) {
            self->hide();
        }
    });
    window->eventDispatcher()->addTimer(timer_);
}

void ToolTipInteraction::hide() {
    if (timer_) {
        timer_->invalidate();
        timer_.reset();
    }
    if (const auto tip = std::exchange(tip_, nullptr)) {
        View::animate(
            fadeDuration,
            fadeDelay,
            AnimationOptions(AnimationCurve::Linear),
            [&] { tip->setAlpha(0); },
            [tip](bool) { tip->removeFromSuperview(); }
        );
    }
}
} // namespace morphglass
