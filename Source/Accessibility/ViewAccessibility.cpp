//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Accessibility/AccessibilityTree.h"
#include "Morphglass/Interactions/ToolTipInteraction/ToolTipInteraction.h"
#include "Morphglass/Views/View/View.h"
#include <algorithm>

namespace morphglass {
namespace {
std::string toolTipOf(const View &view) {
    for (const auto &interaction : view.interactions()) {
        if (const auto toolTip = std::dynamic_pointer_cast<ToolTipInteraction>(interaction)) {
            return toolTip->toolTip();
        }
    }
    return {};
}
} // namespace

View::AccessibilityProperties &View::accessibilityProperties() {
    if (!accessibility_) {
        accessibility_ = std::make_unique<AccessibilityProperties>();
    }
    return *accessibility_;
}

template <typename Value>
void View::changeAccessibility(Value AccessibilityProperties::*property, Value value) {
    auto &current = accessibilityProperties().*property;
    // Only a change asks for a frame, as a view may set it at every layout.
    if (current != value) {
        current = std::move(value);
        setNeedsLayout();
    }
}

bool View::isAccessibilityElement() const {
    return accessibility_ && accessibility_->isElement ? *accessibility_->isElement
                                                       : isAccessibilityElementByDefault();
}

void View::setIsAccessibilityElement(std::optional<bool> isElement) {
    changeAccessibility(&AccessibilityProperties::isElement, isElement);
}

std::string View::accessibilityLabel() const {
    if (accessibility_ && accessibility_->label) {
        return *accessibility_->label;
    }
    return isAccessibilityElement() ? defaultAccessibilityLabel() : std::string();
}

std::string View::defaultAccessibilityLabel() const {
    const auto text = detail::accessibilityText(*this);
    return text.empty() ? toolTipOf(*this) : text;
}

void View::setAccessibilityLabel(std::optional<std::string> label) {
    changeAccessibility(&AccessibilityProperties::label, std::move(label));
}

std::string View::accessibilityValue() const {
    return accessibility_ && accessibility_->value ? *accessibility_->value : defaultAccessibilityValue();
}

void View::setAccessibilityValue(std::optional<std::string> value) {
    changeAccessibility(&AccessibilityProperties::value, std::move(value));
}

std::string View::accessibilityHint() const {
    if (accessibility_ && accessibility_->hint) {
        return *accessibility_->hint;
    }
    const auto toolTip = toolTipOf(*this);
    // Not twice.
    return toolTip.empty() || toolTip == accessibilityLabel() ? std::string() : toolTip;
}

void View::setAccessibilityHint(std::optional<std::string> hint) {
    changeAccessibility(&AccessibilityProperties::hint, std::move(hint));
}

AccessibilityTraits View::accessibilityTraits() const {
    const auto traits = defaultAccessibilityTraits();
    if (!accessibility_ || !accessibility_->traits) {
        return traits;
    }
    return *accessibility_->traits |
           (traits & (AccessibilityTraits::Selected | AccessibilityTraits::NotEnabled));
}

void View::setAccessibilityTraits(std::optional<AccessibilityTraits> traits) {
    changeAccessibility(&AccessibilityProperties::traits, traits);
}

std::vector<AccessibilityCustomAction> View::accessibilityCustomActions() const {
    return accessibility_ && accessibility_->customActions ? *accessibility_->customActions
                                                           : defaultAccessibilityCustomActions();
}

void View::setAccessibilityCustomActions(std::optional<std::vector<AccessibilityCustomAction>> actions) {
    const auto before = accessibilityCustomActions();
    accessibilityProperties().customActions = std::move(actions);
    if (!std::ranges::equal(
            before,
            accessibilityCustomActions(),
            {},
            &AccessibilityCustomAction::name,
            &AccessibilityCustomAction::name
        )) {
        setNeedsLayout();
    }
}

void View::setAccessibilityElementsHidden(bool hidden) {
    changeAccessibility(&AccessibilityProperties::elementsHidden, hidden);
}

void View::setAccessibilityViewIsModal(bool modal) {
    changeAccessibility(&AccessibilityProperties::modal, modal);
}
} // namespace morphglass
