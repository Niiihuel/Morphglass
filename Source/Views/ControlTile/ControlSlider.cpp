//
//  ControlSlider.cpp
//
//  Created by niihuel on 2027/1/1.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Morphglass/Views/ControlTile/ControlSlider.h"
#include "Morphglass/Animation/Animation.h"
#include "Morphglass/Events/Touch.h"
#include "Morphglass/Views/ControlTile/ControlTile.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include "Morphglass/VisualEffects/GlassEffect.h"
#include "Source/Accessibility/AccessibilityTree.h"
#include "Source/Views/Control/Internal/ArrowStep.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace morphglass {
namespace {
constexpr double tileSide = 64;
constexpr double symbolSize = 20;
constexpr double imageSide = 28;
// Of the middle of the symbol, in parts of the width and from the lower edge.
constexpr double markMiddle = 0.5;
constexpr double stretchLimit = 0.06;
constexpr double stretchReach = 160;
constexpr double slop = 4;
constexpr float trackAlpha = 0.1F;
constexpr float fillAlpha = 0.94F;
constexpr float filledMarkAlpha = 0.6F;
constexpr float disabledAlpha = 0.4F;
constexpr double changeDuration = 0.3;
} // namespace

std::shared_ptr<ControlSlider> ControlSlider::create(std::string symbol, std::string title) {
    const auto slider = std::make_shared<ControlSlider>();
    slider->symbol_ = std::move(symbol);
    slider->title_ = std::move(title);
    slider->install();
    return slider;
}

void ControlSlider::install() {
    layer()->setName("ControlSlider");
    glass_ =
        std::make_shared<VisualEffectView>(GlassEffect::effectWithStyle(GlassEffectStyle::Regular));
    track_ = std::make_shared<View>();
    track_->setClipsToBounds(true);
    track_->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
    track_->setBackgroundColor(Color::label().withAlphaComponent(trackAlpha));
    fill_ = std::make_shared<View>();
    fill_->layer()->setName("ControlSliderFill");
    fill_->setClipsToBounds(true);
    fill_->setBackgroundColor(Color::white().withAlphaComponent(fillAlpha));
    mark_ = std::make_shared<ImageView>();
    mark_->setTintColor(Color::label());
    filledMark_ = std::make_shared<ImageView>();
    filledMark_->setTintColor(Color::black().withAlphaComponent(filledMarkAlpha));
    for (const auto &mark : {mark_, filledMark_}) {
        mark->setContentGravity(lightmorph::ContentGravity::ResizeAspect);
    }
    addSubview(glass_);
    glass_->contentView()->addSubview(track_);
    track_->addSubview(mark_);
    track_->addSubview(fill_);
    fill_->addSubview(filledMark_);
    updateMark();
}

void ControlSlider::updateMark() {
    const auto image =
        image_ ? image_ : Image::systemNamed(symbol_, ImageSymbolConfiguration::withPointSize(symbolSize));
    mark_->setImage(image);
    filledMark_->setImage(image);
    setNeedsLayout();
}

void ControlSlider::setSymbol(std::string symbol) {
    if (symbol_ != symbol) {
        symbol_ = std::move(symbol);
        updateMark();
    }
}

void ControlSlider::setImage(std::shared_ptr<const Image> image) {
    if (image_ != image) {
        image_ = std::move(image);
        updateMark();
    }
}

void ControlSlider::setShowsGlass(bool shows) {
    if (showsGlass_ != shows) {
        showsGlass_ = shows;
        glass_->setEffect(shows ? GlassEffect::effectWithStyle(GlassEffectStyle::Regular) : nullptr);
    }
}

void ControlSlider::setValue(float value, bool animated) {
    value = std::clamp(value, 0.0F, 1.0F);
    if (hold_ || value_ == value) {
        return;
    }
    value_ = value;
    setNeedsLayout();
    if (animated && window()) {
        Animation::smooth(changeDuration).perform([&] { layoutIfNeeded(); });
    }
}

lightmorph::Size ControlSlider::sizeThatFits(lightmorph::Size) const {
    return {tileSide, 2 * tileSide + ControlTile::spacing};
}

void ControlSlider::layoutSubviews() {
    const auto size = bounds().size;
    const double radius = std::min(size.width, size.height) / 2;
    layer()->setCornerRadius(radius);
    glass_->setContinuousCornerRadius(radius);
    glass_->setFrame({0, 0, size.width, size.height});
    track_->setFrame({0, 0, size.width, size.height});
    track_->layer()->setCornerRadius(radius);
    const double top = size.height * (1 - value_);
    fill_->setFrame({0, top, size.width, size.height - top});
    const auto symbol = mark_->sizeThatFits(size);
    const double side = image_ ? std::min(imageSide, size.width / 2) : 0;
    const double width = image_ ? side : symbol.width;
    const double height = image_ ? side : symbol.height;
    const double middle = size.height - size.width * markMiddle;
    mark_->setFrame({(size.width - width) / 2, middle - height / 2, width, height});
    filledMark_->setFrame({(size.width - width) / 2, middle - height / 2 - top, width, height});
}

std::shared_ptr<View> ControlSlider::hitTest(lightmorph::Point point) {
    return Control::hitTest(point) ? shared_from_this() : nullptr;
}

void ControlSlider::stateDidChange() {
    Control::stateDidChange();
    if (track_) {
        track_->setAlpha(isEnabled() ? 1 : disabledAlpha);
    }
}

void ControlSlider::change(float value) {
    value = std::clamp(value, 0.0F, 1.0F);
    if (value_ != value) {
        value_ = value;
        setNeedsLayout();
        sendActionsForControlEvents(ControlEvent::ValueChanged);
    }
}

bool ControlSlider::beginTracking(const std::shared_ptr<Touch> &touch, const Event &) {
    const auto place = touch->locationInView(superview());
    if (!place) {
        return false;
    }
    hold_ = {place->y, value_, false};
    return true;
}

bool ControlSlider::continueTracking(const std::shared_ptr<Touch> &touch, const Event &) {
    // Of what it is in: it is itself what stretches.
    const auto place = touch->locationInView(superview());
    const double height = bounds().size.height;
    if (!hold_ || !place || height <= 0) {
        return false;
    }
    const double moved = hold_->y - place->y;
    if (!hold_->moves) {
        if (std::abs(moved) < slop) {
            return true;
        }
        hold_->moves = true;
        hold_->y = place->y;
        return true;
    }
    const double wanted = hold_->value + moved / height;
    change(static_cast<float>(wanted));
    stretch((wanted - std::clamp(wanted, 0.0, 1.0)) * height);
    return true;
}

void ControlSlider::endTracking(const std::shared_ptr<Touch> &touch, const Event &event) {
    const auto lifetime = shared_from_this();
    const auto place = touch->locationInView(superview());
    const bool isPress = hold_ && !hold_->moves;
    letGo();
    if (const double height = bounds().size.height; isPress && place && height > 0) {
        const double part = (frame().origin.y + height - place->y) / height;
        change(static_cast<float>(part));
        Animation::smooth(changeDuration).perform([&] { layoutIfNeeded(); });
    }
    Control::endTracking(touch, event);
}

void ControlSlider::cancelTracking(const Event *event) {
    letGo();
    Control::cancelTracking(event);
}

void ControlSlider::letGo() {
    hold_.reset();
    Animation::smooth(changeDuration).perform([&] { setTransform({}); });
}

void ControlSlider::stretch(double beyond) {
    const double part = stretchLimit * (1 - std::exp(-std::abs(beyond) / stretchReach));
    const double height = bounds().size.height;
    auto transform = lightmorph::Transform3D::scale(1 - part / 2, 1 + part);
    // From the end that stays.
    transform.m42 = (beyond > 0 ? -1 : 1) * part * height / 2;
    setTransform(transform);
}

bool ControlSlider::handleKeyEvent(const KeyEvent &event) {
    const int step = detail::arrowStep(*this, event, true);
    if (step == 0) {
        return Control::handleKeyEvent(event);
    }
    adjustAccessibilityValue(value_ + step * accessibilityRange()->step);
    return true;
}

std::optional<AccessibilityRange> ControlSlider::accessibilityRange() const {
    return AccessibilityRange{value_, 0, 1, 1.0 / 20};
}

void ControlSlider::adjustAccessibilityValue(double value) {
    const auto lifetime = shared_from_this();
    change(static_cast<float>(value));
    Animation::smooth(changeDuration).perform([&] { layoutIfNeeded(); });
}

std::string ControlSlider::defaultAccessibilityValue() const {
    return detail::percentage(value_, 0, 1);
}

std::optional<FocusEffect> ControlSlider::focusEffect() const {
    const auto size = bounds().size;
    return FocusEffect{{0, 0, size.width, size.height}, std::min(size.width, size.height) / 2};
}
} // namespace morphglass
