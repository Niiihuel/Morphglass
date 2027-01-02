//
//  Created by ktiays on 2026/9/22.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Source/Application/Internal/TelevisionMeasures.h"
#include "Source/Events/FocusSystem/Internal/FocusLift.h"
#include "Source/Views/Control/Internal/ArrowStep.h"
#include "Morphglass/Text/Localization/Localization.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/Switch/Switch.h"
#include "Source/Views/Switch/Internal/CheckboxVisualElement.h"
#include "Source/Views/Switch/Internal/SwitchModernVisualElement.h"

namespace morphglass {
Switch::Switch() {
    layer()->setName("Switch");
}

Switch::~Switch() = default;

bool Switch::isOn() const {
    return on_;
}

const std::optional<Color> &Switch::onTintColor() const {
    return onTintColor_;
}

void Switch::setOnTintColor(std::optional<Color> color) {
    onTintColor_ = std::move(color);
    if (visualElement_) {
        visualElement_->setOnTintColor(onTintColor_);
    }
    if (checkbox_) {
        checkbox_->setOnTintColor(onTintColor_);
    }
}

void Switch::setOffTintColor(std::optional<Color> color) {
    offTintColor_ = std::move(color);
    if (visualElement_) {
        visualElement_->setOffTintColor(offTintColor_);
    }
}

void Switch::setPreferredStyle(SwitchStyle style) {
    preferredStyle_ = style;
    const bool boxed = style == SwitchStyle::Checkbox;
    if (boxed == (checkbox_ != nullptr)) {
        return;
    }
    if (boxed) {
        if (visualElement_) {
            visualElement_->removeFromSuperview();
            visualElement_.reset();
        }
        checkbox_ = detail::CheckboxVisualElement::create();
        checkbox_->setTitle(title_);
        checkbox_->setOnTintColor(onTintColor_);
        checkbox_->setAlpha(isEnabled() ? 1 : 0.5);
        addSubview(checkbox_);
        updateCheckbox(false);
    } else {
        checkbox_->removeFromSuperview();
        checkbox_.reset();
    }
    setNeedsLayout();
}

void Switch::setTitle(std::string title) {
    title_ = std::move(title);
    if (checkbox_) {
        checkbox_->setTitle(title_);
        setNeedsLayout();
    }
}

void Switch::setMixed(bool mixed, bool animated) {
    mixed_ = mixed;
    updateCheckbox(animated);
}

void Switch::updateCheckbox(bool animated) {
    using Mark = detail::CheckboxVisualElement::Mark;
    if (checkbox_) {
        checkbox_->setMark(mixed_ ? Mark::Dash : on_ ? Mark::Check : Mark::None, animated);
    }
}

std::shared_ptr<LiquidLensView> Switch::liquidLensView() const {
    if (checkbox_) {
        return nullptr;
    }
    const_cast<Switch *>(this)->ensureVisualElement();
    return visualElement_->knobView();
}

void Switch::ensureVisualElement() {
    if (visualElement_) {
        return;
    }
    visualElement_ = detail::SwitchModernVisualElement::create();
    visualElement_->setSwitchControl(std::static_pointer_cast<Switch>(shared_from_this()));
    addSubview(visualElement_);
    visualElement_->setOnTintColor(onTintColor_);
    visualElement_->setOffTintColor(offTintColor_);
    visualElement_->setOn(on_, false);
    visualElement_->setEnabled(isEnabled());
    visualElement_->setSemanticContentAttribute(semanticContentAttribute());
}

bool Switch::isWord() const {
    return !checkbox_ && detail::isTelevision(traitCollection());
}

lightmorph::Size Switch::sizeThatFits(lightmorph::Size availableSize) const {
    if (checkbox_) {
        return checkbox_->sizeThatFits(availableSize);
    }
    if (isWord()) {
        Label label;
        label.setFont(Font::preferredFont(FontTextStyle::Body, traitCollection()));
        double width = 0;
        for (const char *text : {"On", "Off"}) {
            label.setText(Localization::text(text));
            width = std::max(width, std::ceil(label.sizeThatFits({}).width));
        }
        return {width, label.sizeThatFits({}).height};
    }
    return {63, 28};
}

void Switch::setOn(bool on, bool animated) {
    setOn(on, animated, true);
}

void Switch::setOn(bool on, bool animated, bool notifyingVisualElement) {
    if (checkbox_) {
        on_ = on;
        mixed_ = false;
        updateCheckbox(animated);
        return;
    }
    mixed_ = false;
    if (on_ == on) {
        return;
    }
    on_ = on;
    if (notifyingVisualElement && visualElement_) {
        visualElement_->setOn(on, animated);
    }
    if (word_) {
        setNeedsLayout();
    }
}

void Switch::visualElement(detail::SwitchModernVisualElement &, bool transitionedToOn) {
    setOn(transitionedToOn, false, false);
    // Send ValueChanged (which also dispatches PrimaryActionTriggered for Switch).
    sendActionsForEvents(ControlEvent::ValueChanged, nullptr);
}

void Switch::visualElementHadTouchUpInside(detail::SwitchModernVisualElement &) {
    sendActionsForEvents(ControlEvent::TouchUpInside, nullptr);
}

void Switch::setSemanticContentAttribute(SemanticContentAttribute attribute) {
    Control::setSemanticContentAttribute(attribute);
    if (checkbox_) {
        setNeedsLayout();
    } else if (visualElement_) {
        visualElement_->setSemanticContentAttribute(attribute);
    } else {
        ensureVisualElement();
    }
}

void Switch::layoutSubviews() {
    if (checkbox_) {
        const auto size = bounds().size;
        checkbox_->setFrame({0, 0, size.width, size.height});
        return;
    }
    ensureVisualElement();
    const auto rect = bounds();
    const bool isWord = this->isWord();
    if (isWord && !word_) {
        word_ = std::make_shared<Label>();
        word_->setUserInteractionEnabled(false);
        word_->setTextColor(Color::secondaryLabel());
        addSubview(word_);
    }
    visualElement_->setHidden(isWord);
    if (word_) {
        word_->setHidden(!isWord);
        word_->setFont(Font::preferredFont(FontTextStyle::Body, traitCollection()));
        word_->setText(Localization::text(on_ ? "On" : "Off"));
        word_->setTextAlignment(
            effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft
                ? TextAlignment::Left
                : TextAlignment::Right
        );
        word_->setAlpha(isEnabled() ? 1 : 0.5);
        word_->setFrame(rect);
    }
    visualElement_->setFrame(
        {rect.origin.x + (rect.size.width - 63) / 2, rect.origin.y + (rect.size.height - 28) / 2, 63, 28}
    );
}

void Switch::stateDidChange() {
    Control::stateDidChange();
    // The element's own alpha 1 or 0.5 and its user interaction. The track and the knob keep alpha 1, so
    // the knob covers the track before the group is dimmed.
    if (visualElement_ && visualElement_->isEnabled() != isEnabled()) {
        visualElement_->setEnabled(isEnabled());
    }
    if (checkbox_) {
        checkbox_->setAlpha(isEnabled() ? 1 : 0.5);
        checkbox_->setPressed(isHighlighted());
    }
    if (word_) {
        setNeedsLayout();
    }
}

void Switch::traitCollectionDidChange(const TraitCollection &previous) {
    Control::traitCollectionDidChange(previous);
    if (isWord() || word_) {
        invalidateIntrinsicContentSize();
        setNeedsLayout();
    }
}

std::optional<FocusEffect> Switch::focusEffect() const {
    if (checkbox_) {
        const auto box = checkbox_->boxFrame();
        return FocusEffect{box, box.size.width * 0.26};
    }
    if (const auto row = detail::rowFocusEffect(*this)) {
        return row;
    }
    return detail::capsuleFocusEffect(*this);
}

void Switch::performPress() {
    setOn(mixed_ || !on_, true);
    sendActionsForEvents(ControlEvent::ValueChanged, nullptr);
}

void Switch::sendActionsForEvents(ControlEvent events, const Event *event) {
    const auto lifetime = shared_from_this();
    // The knob tells of its own taps; the box is a plain control.
    const bool pressed = (checkbox_ || isWord()) &&
                         (static_cast<unsigned>(events) & static_cast<unsigned>(ControlEvent::TouchUpInside));
    if (pressed) {
        setOn(mixed_ || !on_, true);
    }
    Control::sendActionsForEvents(events, event);
    if (pressed) {
        Control::sendActionsForEvents(ControlEvent::ValueChanged, event);
    }
}

std::string Switch::defaultAccessibilityLabel() const {
    return title_.empty() ? Control::defaultAccessibilityLabel() : title_;
}

std::string Switch::defaultAccessibilityValue() const {
    return mixed_ ? "mixed" : isOn() ? "1" : "0";
}

} // namespace morphglass
