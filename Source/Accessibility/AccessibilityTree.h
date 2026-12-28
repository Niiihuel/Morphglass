//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Accessibility/Accessibility.h"
#include "Morphglass/Text/TextInput/TextInput.h"
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace morphglass {
class View;
class WindowScene;
} // namespace morphglass

namespace morphglass::detail {
// What each system calls in its own way.
enum class AccessibilityRole {
    Window,
    Group,
    Dialog,
    List,
    ListItem,
    TabBar,
    Tab,
    Menu,
    MenuItem,
    PasswordField,
    SearchField,
    TextField,
    TextArea,
    Button,
    // A button that stays pressed.
    ToggleButton,
    Switch,
    Slider,
    Link,
    Header,
    Image,
    ProgressIndicator,
    Text
};

struct AccessibilityNode {
    // The same one for as long as its view lives. Never one of those that `part` makes.
    uint64_t identifier = 0;
    // Null for the scene itself.
    std::weak_ptr<View> view;
    AccessibilityRole role = AccessibilityRole::Window;
    // Whether it is an element, and not a group of them.
    bool isElement = false;
    // A presented controller.
    bool isDialog = false;
    AccessibilityContainerType container = AccessibilityContainerType::None;
    std::string label;
    std::string value;
    std::string hint;
    AccessibilityTraits traits = AccessibilityTraits::None;
    std::optional<AccessibilityRange> range;
    // Of a view that takes text, in its value.
    std::optional<TextRange> selection;
    // In the scene. None for a view that is turned in space.
    std::optional<lightmorph::Rect> frame;
    bool canBecomeFocused = false;
    // Of a part of a view.
    std::function<void()> activate;
    // Its place among the tree's nodes. The scene is its own.
    size_t parent = 0;
    std::vector<uint64_t> children;

    // What a reader asks of it, which it may no longer be able to do.
    void click() const;
    void takeFocus() const;
    void setValue(double value) const;
    // By as many steps.
    void adjust(double steps) const;
    void select(TextRange range) const;
    // Instead of what the field has, as if it were typed.
    void setText(const std::string &text) const;
    // A page of it.
    void scroll(bool forward) const;
    // Within what scrolls around it.
    void reveal() const;

    // The identifier of a part of the node: there is room for 65,535, the last of which are its actions.
    static constexpr size_t maximumParts = 0xFF00;
    static constexpr size_t maximumActions = 0xFF;

    static uint64_t part(uint64_t identifier, size_t index) {
        return identifier | (static_cast<uint64_t>(index + 1) << 48);
    }
};

// What an assistive technology gets of a scene, which each host tells its system in its own way. It is taken
// on the UI thread and refers to views only weakly.
struct AccessibilityTree {
    static constexpr uint64_t root = 0;

    // `includesScrollViews` is for the systems whose readers scroll by themselves.
    explicit AccessibilityTree(WindowScene &scene, bool includesScrollViews = false);

    // Null without it.
    const AccessibilityNode *node(uint64_t identifier) const;

    // The scene comes first, and each node before those within it.
    std::vector<AccessibilityNode> nodes;
    // The element the keyboard acts on, or the closest thing to it.
    uint64_t focus = root;
};

// Whether the user can do something with an element of these traits.
constexpr bool isOperable(AccessibilityTraits traits) {
    using enum AccessibilityTraits;
    return hasAny(
        traits, Button | Link | SearchField | Adjustable | ToggleButton | TextEntry | SecureTextEntry
    );
}

// Whether its text can be another.
inline bool takesText(const AccessibilityNode &node) {
    using enum AccessibilityTraits;
    return node.selection && hasAny(node.traits, SearchField | TextEntry | SecureTextEntry) &&
           !hasAny(node.traits, NotEnabled);
}

// A value of a range, as "50%".
std::string percentage(double value, double minimum, double maximum);

// `text` as JSON has it, with its quotes.
std::string quoted(std::string_view text);

// The shortest text of a number, for JSON too.
std::string numberText(double value);

// The texts within a view, but not those of its controls.
std::string accessibilityText(const View &view);
} // namespace morphglass::detail
