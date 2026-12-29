//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Accessibility/AccessibilityTree.h"
#include "Source/Events/FocusSystem/Internal/ReadingOrder.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Application/WindowScene.h"
#include "Morphglass/Controllers/AlertController/AlertController.h"
#include "Morphglass/Views/CollectionView/CollectionViewCell.h"
#include "Morphglass/Views/LabeledContent/LabeledContent.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include "Morphglass/Views/TextField/TextField.h"
#include "Morphglass/Views/TextView/TextView.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ranges>

namespace morphglass::detail {
namespace {
bool isExposed(const View &view) {
    return !view.isHidden() && view.alpha() >= 0.01 && !view.isLeaving() &&
           !view.accessibilityElementsHidden();
}

std::vector<std::shared_ptr<View>> exposedSubviews(const View &parent) {
    const auto subviews = parent.subviews();
    for (const auto &view : subviews | std::views::reverse) {
        if (view->accessibilityViewIsModal() && isExposed(*view)) {
            return {view};
        }
    }
    return inReadingOrder(parent, &isExposed);
}

void appendText(const View &parent, std::string &text) {
    for (const auto &view : exposedSubviews(parent)) {
        if (!view->isAccessibilityElement()) {
            appendText(*view, text);
        } else if (!isOperable(view->accessibilityTraits())) {
            for (const auto &part : {view->accessibilityLabel(), view->accessibilityValue()}) {
                text += (text.empty() || part.empty() ? "" : ", ") + part;
            }
        }
    }
}

// A control without a name in a row, such as a switch, takes the closest text of the row.
std::string rowText(const View &view) {
    std::string text;
    for (auto around = view.superview(); around; around = around->superview()) {
        if (text.empty()) {
            text = accessibilityText(*around);
        }
        if (dynamic_cast<const CollectionViewCell *>(around.get()) ||
            dynamic_cast<const LabeledContent *>(around.get())) {
            return text;
        }
    }
    return {};
}

// An alert keeps a title of its own.
std::string dialogName(const View &view) {
    auto name = view.accessibilityLabel();
    if (const auto controller = view.viewControllerForAncestor(); name.empty() && controller) {
        const auto *alert = dynamic_cast<const AlertController *>(controller.get());
        name = alert ? alert->title() : controller->title();
    }
    return name;
}

std::optional<TextRange> selectionOf(const View &view) {
    if (const auto *field = dynamic_cast<const TextField *>(&view)) {
        return field->selectedTextRange();
    }
    if (const auto *textView = dynamic_cast<const TextView *>(&view)) {
        return textView->selectedTextRange();
    }
    return std::nullopt;
}

AccessibilityRole roleOf(const AccessibilityNode &node, const AccessibilityNode &parent) {
    using enum AccessibilityTraits;
    if (!node.isElement) {
        switch (node.container) {
            case AccessibilityContainerType::List:
                return AccessibilityRole::List;
            case AccessibilityContainerType::TabBar:
                return AccessibilityRole::TabBar;
            case AccessibilityContainerType::Menu:
                return AccessibilityRole::Menu;
            case AccessibilityContainerType::None:
                return node.isDialog ? AccessibilityRole::Dialog : AccessibilityRole::Group;
        }
    }
    // What a tab bar or a menu has that is not a view.
    if (node.activate && parent.container == AccessibilityContainerType::TabBar) {
        return AccessibilityRole::Tab;
    }
    if (node.activate && parent.container == AccessibilityContainerType::Menu) {
        return AccessibilityRole::MenuItem;
    }
    // The actions of a view are not what it is.
    const auto view = node.activate ? nullptr : node.view.lock();
    if (hasAny(node.traits, SecureTextEntry)) {
        return AccessibilityRole::PasswordField;
    }
    if (hasAny(node.traits, SearchField)) {
        return AccessibilityRole::SearchField;
    }
    if (hasAny(node.traits, TextEntry)) {
        return dynamic_cast<const TextView *>(view.get()) ? AccessibilityRole::TextArea
                                                          : AccessibilityRole::TextField;
    }
    if (hasAny(node.traits, ToggleButton)) {
        return hasAny(node.traits, Button) ? AccessibilityRole::ToggleButton : AccessibilityRole::Switch;
    }
    if (hasAny(node.traits, Adjustable)) {
        return AccessibilityRole::Slider;
    }
    if (hasAny(node.traits, Link)) {
        return AccessibilityRole::Link;
    }
    if (dynamic_cast<const CollectionViewCell *>(view.get())) {
        return AccessibilityRole::ListItem;
    }
    if (hasAny(node.traits, Button)) {
        return AccessibilityRole::Button;
    }
    if (hasAny(node.traits, Header)) {
        return AccessibilityRole::Header;
    }
    if (hasAny(node.traits, Image)) {
        return AccessibilityRole::Image;
    }
    return node.range ? AccessibilityRole::ProgressIndicator : AccessibilityRole::Text;
}

class TreeBuilder {
    public:
    TreeBuilder(AccessibilityTree &tree, WindowScene &scene, bool includesScrollViews)
        : tree_(tree), includesScrollViews_(includesScrollViews) {
        tree_.nodes.emplace_back();
        for (const auto &window : scene.windows()) {
            if (isExposed(*window)) {
                addWindow(window, scene.keyWindow() == window);
            }
        }
        for (auto &node : tree_.nodes | std::views::drop(1)) {
            node.role = roleOf(node, tree_.nodes[node.parent]);
        }
    }

    private:
    void addWindow(const std::shared_ptr<Window> &window, bool isKey) {
        window_ = window;
        focused_ = isKey ? window->focusSystem().focusedView() : nullptr;
        const auto scope = window->focusSystem().scope();
        // The nearest to the front: a menu, or what is presented.
        const auto subviews = window->subviews();
        for (const auto &view : subviews | std::views::reverse) {
            if (view->accessibilityViewIsModal() && isExposed(*view)) {
                add(view, 0, false);
                return;
            }
            if (scope != window && scope->isDescendantOfView(view)) {
                break;
            }
        }
        if (scope == window) {
            addSubviews(*window, 0, false);
            return;
        }
        if (isExposed(*scope)) {
            const size_t dialog = addNode(scope, 0);
            tree_.nodes[dialog].isDialog = true;
            tree_.nodes[dialog].label = dialogName(*scope);
            tree_.focus = isKey ? tree_.nodes[dialog].identifier : tree_.focus;
            addSubviews(*scope, dialog, false);
        }
    }

    // `inElement` leaves only the controls that have a name.
    void add(const std::shared_ptr<View> &view, size_t parent, bool inElement) {
        if (view->isAccessibilityElement()) {
            const auto traits = view->accessibilityTraits();
            auto label = view->accessibilityLabel();
            auto value = view->accessibilityValue();
            const bool operable = isOperable(traits);
            if (operable && label.empty()) {
                label = rowText(*view);
            }
            if (inElement ? operable && !label.empty() : operable || !label.empty() || !value.empty()) {
                const size_t index = addNode(view, parent);
                auto &node = tree_.nodes[index];
                node.isElement = true;
                node.label = std::move(label);
                node.value = std::move(value);
                node.hint = view->accessibilityHint();
                node.traits = traits;
                node.range = view->accessibilityRange();
                node.selection = selectionOf(*view);
                node.canBecomeFocused = view->canBecomeFocused() || view->canBecomeFirstResponder();
                addActions(*view, index);
                parent = index;
            }
            addSubviews(*view, parent, true);
            return;
        }
        const auto parts = inElement ? std::vector<AccessibilityElement>() : view->accessibilityElements();
        const auto container = view->accessibilityContainerType();
        auto label = view->accessibilityLabel();
        const bool scrolls = includesScrollViews_ && dynamic_cast<const ScrollView *>(view.get());
        if (!inElement &&
            (!parts.empty() || !label.empty() || container != AccessibilityContainerType::None || scrolls)) {
            parent = addNode(view, parent);
            tree_.nodes[parent].label = std::move(label);
            tree_.nodes[parent].container = container;
            if (container == AccessibilityContainerType::Menu) {
                tree_.focus = tree_.nodes[parent].identifier;
            }
            addParts(*view, parts, parent);
        }
        addSubviews(*view, parent, inElement);
    }

    void addSubviews(const View &view, size_t parent, bool inElement) {
        for (const auto &subview : exposedSubviews(view)) {
            add(subview, parent, inElement);
        }
    }

    size_t addNode(const std::shared_ptr<View> &view, size_t parent) {
        // Some systems keep a tag in the first byte of an address.
        constexpr uint64_t address = (uint64_t{1} << 48) - 1;
        AccessibilityNode node;
        node.identifier = reinterpret_cast<uintptr_t>(view.get()) & address;
        node.view = view;
        node.frame = frameInScene(*view, view->bounds());
        if (view == focused_) {
            tree_.focus = node.identifier;
        }
        return append(std::move(node), parent);
    }

    void addParts(const View &view, const std::vector<AccessibilityElement> &parts, size_t parent) {
        for (size_t index = 0; index < std::min(parts.size(), AccessibilityNode::maximumParts); ++index) {
            const auto &part = parts[index];
            AccessibilityNode node;
            node.identifier = AccessibilityNode::part(tree_.nodes[parent].identifier, index);
            node.view = tree_.nodes[parent].view;
            node.isElement = true;
            node.label = part.label;
            node.value = part.value;
            node.traits = part.traits;
            node.frame = frameInScene(view, part.frame);
            node.activate = part.activate;
            if (part.focused) {
                tree_.focus = node.identifier;
            }
            append(std::move(node), parent);
        }
    }

    // As buttons at the trailing edge, where a swipe shows them.
    void addActions(const View &view, size_t parent) {
        const auto actions = view.accessibilityCustomActions();
        for (size_t index = 0; index < std::min(actions.size(), AccessibilityNode::maximumActions); ++index) {
            const auto &element = tree_.nodes[parent];
            AccessibilityNode node;
            node.identifier =
                AccessibilityNode::part(element.identifier, AccessibilityNode::maximumParts + index);
            node.view = element.view;
            node.isElement = true;
            node.label = actions[index].name;
            node.traits = AccessibilityTraits::Button;
            node.frame = element.frame;
            if (node.frame) {
                auto &[origin, size] = *node.frame;
                const double width = std::min(size.height, size.width / static_cast<double>(actions.size()));
                origin.x += size.width - width * static_cast<double>(actions.size() - index);
                size.width = width;
            }
            node.activate = actions[index].actionHandler;
            append(std::move(node), parent);
        }
    }

    size_t append(AccessibilityNode node, size_t parent) {
        node.parent = parent;
        tree_.nodes[parent].children.push_back(node.identifier);
        tree_.nodes.push_back(std::move(node));
        return tree_.nodes.size() - 1;
    }

    std::optional<lightmorph::Rect> frameInScene(const View &view, lightmorph::Rect rect) const {
        // All four corners, as the view may be turned.
        lightmorph::Point low{INFINITY, INFINITY};
        lightmorph::Point high{-INFINITY, -INFINITY};
        for (const double x : {rect.origin.x, rect.origin.x + rect.size.width}) {
            for (const double y : {rect.origin.y, rect.origin.y + rect.size.height}) {
                const auto corner = view.convertPointToView({x, y}, window_);
                if (!corner) {
                    return std::nullopt;
                }
                low = {std::min(low.x, corner->x), std::min(low.y, corner->y)};
                high = {std::max(high.x, corner->x), std::max(high.y, corner->y)};
            }
        }
        const auto bounds = window_->bounds();
        const auto center = window_->center();
        return lightmorph::Rect{
            low.x + center.x - bounds.size.width / 2 - bounds.origin.x,
            low.y + center.y - bounds.size.height / 2 - bounds.origin.y,
            high.x - low.x,
            high.y - low.y
        };
    }

    AccessibilityTree &tree_;
    bool includesScrollViews_;
    std::shared_ptr<Window> window_;
    std::shared_ptr<View> focused_;
};
} // namespace

AccessibilityTree::AccessibilityTree(WindowScene &scene, bool includesScrollViews) {
    TreeBuilder(*this, scene, includesScrollViews);
}

void AccessibilityNode::click() const {
    if (const auto target = view.lock()) {
        // It may replace the tree this is in.
        if (const auto action = activate) {
            action();
        } else {
            target->accessibilityActivate();
        }
    }
}

void AccessibilityNode::takeFocus() const {
    const auto target = view.lock();
    const auto window = target ? target->window() : nullptr;
    if (window && !window->focusSystem().focus(target)) {
        target->becomeFirstResponder();
    }
}

void AccessibilityNode::setValue(double value) const {
    const auto target = view.lock();
    const auto current = target ? target->accessibilityRange() : std::nullopt;
    if (current && hasAny(target->accessibilityTraits(), AccessibilityTraits::Adjustable) &&
        !hasAny(target->accessibilityTraits(), AccessibilityTraits::NotEnabled)) {
        target->adjustAccessibilityValue(std::clamp(value, current->minimum, current->maximum));
    }
}

void AccessibilityNode::adjust(double steps) const {
    const auto target = view.lock();
    if (const auto current = target ? target->accessibilityRange() : std::nullopt) {
        setValue(current->value + steps * current->step);
    }
}

void AccessibilityNode::select(TextRange range) const {
    const auto target = view.lock();
    if (auto *field = dynamic_cast<TextField *>(target.get())) {
        field->setSelectedTextRange(range);
    } else if (auto *textView = dynamic_cast<TextView *>(target.get())) {
        textView->setSelectedTextRange(range);
    }
}

void AccessibilityNode::setText(const std::string &text) const {
    const auto target = view.lock();
    auto *input = dynamic_cast<TextInput *>(target.get());
    if (input && takesText(*this) &&
        !hasAny(target->accessibilityTraits(), AccessibilityTraits::NotEnabled)) {
        input->unmarkText();
        input->setSelectedTextRange({0, input->textLength()});
        input->insertText(text);
    }
}

void AccessibilityNode::scroll(bool forward) const {
    const auto target = std::dynamic_pointer_cast<ScrollView>(view.lock());
    if (!target) {
        return;
    }
    const auto least = target->minimumContentOffset();
    const auto most = target->maximumContentOffset();
    const auto inset = target->adjustedContentInset();
    const auto size = target->bounds().size;
    auto offset = target->contentOffset();
    if (most.y > least.y) {
        const double page = size.height - inset.top_ - inset.bottom_;
        offset.y = std::clamp(offset.y + (forward ? page : -page), least.y, most.y);
    } else {
        const double page = size.width - inset.left_ - inset.right_;
        offset.x = std::clamp(offset.x + (forward ? page : -page), least.x, most.x);
    }
    target->setContentOffset(offset, true);
}

void AccessibilityNode::reveal() const {
    if (const auto target = view.lock(); target && isElement) {
        scrollToVisible(target);
    }
}

const AccessibilityNode *AccessibilityTree::node(uint64_t identifier) const {
    const auto found = std::ranges::find(nodes, identifier, &AccessibilityNode::identifier);
    return found == nodes.end() ? nullptr : &*found;
}

std::string percentage(double value, double minimum, double maximum) {
    const double fraction = maximum > minimum ? (value - minimum) / (maximum - minimum) : 0;
    return std::to_string(std::lround(fraction * 100)) + "%";
}

std::string quoted(std::string_view text) {
    std::string result = "\"";
    for (const char character : text) {
        if (character == '"' || character == '\\') {
            result += '\\';
            result += character;
        } else if (static_cast<unsigned char>(character) < 0x20) {
            char escape[8];
            std::snprintf(escape, sizeof escape, "\\u%04x", character);
            result += escape;
        } else {
            result += character;
        }
    }
    return result + '"';
}

std::string numberText(double value) {
    char text[32];
    std::snprintf(text, sizeof text, "%.6g", std::isfinite(value) ? value : 0);
    return text;
}

std::string accessibilityText(const View &view) {
    std::string text;
    appendText(view, text);
    return text;
}
} // namespace morphglass::detail
