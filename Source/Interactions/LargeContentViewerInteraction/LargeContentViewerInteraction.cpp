//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Interactions/LargeContentViewerInteraction/LargeContentViewerInteraction.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Gestures/LongPressGestureRecognizer/LongPressGestureRecognizer.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include "Morphglass/VisualEffects/BlurEffect.h"
#include <algorithm>
#include <cmath>

namespace morphglass {
namespace {
constexpr double panelSide = 220;
constexpr double panelRadius = 32;
constexpr double padding = 20;
constexpr double imageSide = 88;
constexpr double imageGap = 12;
constexpr double closedScale = 0.9;
} // namespace

LargeContentViewerInteraction::~LargeContentViewerInteraction() {
    show(std::nullopt);
}

void LargeContentViewerInteraction::setContent(LargeContent content) {
    content_ = std::move(content);
}

bool LargeContentViewerInteraction::isEnabled() const {
    const auto owner = view();
    return owner && isAccessibilityCategory(owner->traitCollection().preferredContentSizeCategory);
}

void LargeContentViewerInteraction::willMoveToView(const std::shared_ptr<View> &) {
    show(std::nullopt);
    if (const auto previous = view(); previous && press_) {
        previous->removeGestureRecognizer(press_);
    }
    press_.reset();
}

void LargeContentViewerInteraction::didMoveToView(const std::shared_ptr<View> &view) {
    if (!view) {
        return;
    }
    const auto self = std::static_pointer_cast<LargeContentViewerInteraction>(shared_from_this());
    press_ = std::make_shared<LongPressGestureRecognizer>();
    press_->setCancelsTouchesInView(false);
    press_->addTarget(self, &LargeContentViewerInteraction::pressed);
    press_->setDelegate(self);
    view->addGestureRecognizer(press_);
}

void LargeContentViewerInteraction::didMoveToWindow(
    const std::shared_ptr<Window> &, const std::shared_ptr<Window> &
) {
    show(std::nullopt);
}

std::optional<LargeContent> LargeContentViewerInteraction::contentAt(lightmorph::Point point) {
    if (const auto delegate = delegate_.lock()) {
        return delegate->largeContentAt(*this, point);
    }
    const auto owner = view();
    if (!owner || !owner->pointInside(point) || content_ == LargeContent{}) {
        return std::nullopt;
    }
    return content_;
}

bool LargeContentViewerInteraction::gestureRecognizerShouldBegin(const GestureRecognizer &gesture) {
    const auto point = gesture.locationInView(view());
    return isEnabled() && point && contentAt(*point);
}

void LargeContentViewerInteraction::pressed(LongPressGestureRecognizer &gesture) {
    const auto point = gesture.locationInView(view());
    const bool follows = gesture.state() == GestureState::Began || gesture.state() == GestureState::Changed;
    show(follows && point ? contentAt(*point) : std::nullopt);
}

void LargeContentViewerInteraction::show(std::optional<LargeContent> content) {
    if (content == visible_) {
        return;
    }
    const bool appears = !visible_;
    visible_ = std::move(content);
    const auto window = view() ? view()->window() : nullptr;
    if (!visible_ || !window) {
        visible_.reset();
        if (const auto panel = std::exchange(panel_, nullptr)) {
            View::animate(
                0.2,
                0,
                {},
                [&] {
                    panel->setAlpha(0);
                    panel->setTransform(lightmorph::Transform3D::scale(closedScale, closedScale));
                },
                [panel](bool) { panel->removeFromSuperview(); }
            );
        }
        return;
    }
    View::performWithoutAnimation([&] {
        if (!panel_) {
            panel_ = std::make_shared<VisualEffectView>(
                BlurEffect::effectWithStyle(BlurEffectStyle::SystemThickMaterial)
            );
            panel_->layer()->setName("LargeContentViewer");
            panel_->setUserInteractionEnabled(false);
            panel_->setClipsToBounds(true);
            panel_->setContinuousCornerRadius(panelRadius);
            window->addSubview(panel_);
        }
        const auto &body = panel_->contentView();
        while (!body->subviews().empty()) {
            body->subviews().back()->removeFromSuperview();
        }
        const auto label = std::make_shared<Label>();
        label->setText(visible_->title);
        label->setFont(Font::systemFont(24, FontWeight::Semibold));
        label->setTextAlignment(TextAlignment::Center);
        label->setNumberOfLines(0);
        const double height =
            visible_->title.empty() ? 0 : std::ceil(label->sizeThatFits({panelSide - 2 * padding, 0}).height);
        const double picture = visible_->image ? imageSide : 0;
        const double content = picture + height + (picture > 0 && height > 0 ? imageGap : 0);
        const double side = std::max(panelSide, content + 2 * padding);
        double y = (side - content) / 2;
        if (visible_->image) {
            // A symbol is drawn at its new size, and a picture grows to it.
            const auto image =
                visible_->image->isSymbolImage()
                    ? visible_->image->withConfiguration(ImageSymbolConfiguration::withPointSize(64))
                    : visible_->image;
            const auto large = std::make_shared<ImageView>(image);
            large->setTintColor(Color::label());
            large->setContentGravity(
                image->isSymbolImage() ? lightmorph::ContentGravity::Center
                                       : lightmorph::ContentGravity::ResizeAspect
            );
            large->setFrame({(panelSide - imageSide) / 2, y, imageSide, imageSide});
            body->addSubview(large);
            y += imageSide + imageGap;
        }
        label->setFrame({padding, y, panelSide - 2 * padding, height});
        body->addSubview(label);
        const auto bounds = window->bounds();
        panel_->setBounds({0, 0, panelSide, side});
        panel_->setCenter({bounds.size.width / 2, bounds.size.height / 2});
        if (appears) {
            panel_->setAlpha(0);
            panel_->setTransform(lightmorph::Transform3D::scale(closedScale, closedScale));
        }
    });
    if (appears) {
        View::animateSpring(0.3, 0, 0, 0, {}, [this] {
            panel_->setAlpha(1);
            panel_->setTransform({});
        });
    }
}
} // namespace morphglass
