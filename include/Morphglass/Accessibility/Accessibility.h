//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Scene/Layer.h"
#include <cstdint>
#include <functional>
#include <string>

namespace morphglass {
// What an accessibility element is and how it is now. The last two are private in UIKit.
enum class AccessibilityTraits : uint32_t {
    None = 0,
    Button = 1 << 0,
    Link = 1 << 1,
    Image = 1 << 2,
    Selected = 1 << 3,
    StaticText = 1 << 4,
    Header = 1 << 5,
    SearchField = 1 << 6,
    // Its value moves within View::accessibilityRange.
    Adjustable = 1 << 7,
    NotEnabled = 1 << 8,
    // On or off: its value is "1" or "0". With Button too, a button that stays pressed instead of a switch.
    ToggleButton = 1 << 9,
    TextEntry = 1 << 10,
    SecureTextEntry = 1 << 11
};

constexpr AccessibilityTraits operator|(AccessibilityTraits a, AccessibilityTraits b) {
    return static_cast<AccessibilityTraits>(static_cast<uint32_t>(a) | static_cast<uint32_t>(b));
}

constexpr AccessibilityTraits operator&(AccessibilityTraits a, AccessibilityTraits b) {
    return static_cast<AccessibilityTraits>(static_cast<uint32_t>(a) & static_cast<uint32_t>(b));
}

constexpr bool hasAny(AccessibilityTraits traits, AccessibilityTraits any) {
    return (traits & any) != AccessibilityTraits::None;
}

// What a view that is not an element holds.
enum class AccessibilityContainerType { None, List, TabBar, Menu };

struct AccessibilityRange {
    double value = 0;
    double minimum = 0;
    double maximum = 1;
    double step = 0;
};

// What an element does besides its activation, which a reader lists or shows as a button within it.
struct AccessibilityCustomAction {
    std::string name;
    std::function<void()> actionHandler;
};

// A part of a view that is not a view, such as a segment.
struct AccessibilityElement {
    std::string label;
    std::string value;
    AccessibilityTraits traits = AccessibilityTraits::None;
    // In the view's coordinates.
    lightmorph::Rect frame;
    // Whether it is the one the keyboard acts on.
    bool focused = false;
    std::function<void()> activate;
};
} // namespace morphglass
