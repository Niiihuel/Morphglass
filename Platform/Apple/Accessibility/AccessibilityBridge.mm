//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Platform/Apple/Accessibility/AccessibilityBridge.h"
#include "Morphglass/Application/WindowScene.h"
#import <QuartzCore/QuartzCore.h>
#import <os/log.h>
#include <algorithm>
#include <exception>
#include <ranges>
#include <utility>

namespace morphglass::detail {
namespace {
// While something moves the tree changes at every frame, which is more than a reader can tell.
constexpr double updateInterval = 0.1;

// The dialog or the menu in front.
uint64_t presentedIn(const AccessibilityTree &tree) {
    const auto found = std::ranges::find_if(tree.nodes, [](const auto &node) {
        return node.isDialog || node.container == AccessibilityContainerType::Menu;
    });
    return found == tree.nodes.end() ? AccessibilityTree::root : found->identifier;
}

bool sameValue(const AccessibilityNode &a, const AccessibilityNode &b) {
    const double first = a.range ? a.range->value : 0;
    const double second = b.range ? b.range->value : 0;
    return a.value == b.value && a.traits == b.traits && first == second;
}

bool sameFrame(const std::optional<lightmorph::Rect> &a, const std::optional<lightmorph::Rect> &b) {
    if (!a || !b) {
        return a.has_value() == b.has_value();
    }
    return a->origin.x == b->origin.x && a->origin.y == b->origin.y && a->size.width == b->size.width &&
           a->size.height == b->size.height;
}
} // namespace

NSString *textOrNil(const std::string &text) {
    return text.empty() ? nil : [NSString stringWithUTF8String:text.c_str()];
}

AccessibilityBridge::AccessibilityBridge(HostView *view, std::shared_ptr<WindowScene> scene)
    : view_(view), scene_(std::move(scene)) {}

AccessibilityBridge::~AccessibilityBridge() {
    for (MorphglassAccessibilityElement *element in elements_.objectEnumerator) {
        element->_bridge = nullptr;
    }
}

AccessibilityElements *AccessibilityBridge::elements() {
    if (!tree_) {
        rebuild();
    }
    return elementsIn(tree_->nodes.front());
}

AccessibilityElements *AccessibilityBridge::elementsIn(const AccessibilityNode &node) const {
    NSMutableArray *result = [NSMutableArray array];
    append(node, result);
    return result;
}

void AccessibilityBridge::append(const AccessibilityNode &node, NSMutableArray *result) const {
    for (const uint64_t identifier : node.children) {
        MorphglassAccessibilityElement *element = elements_[@(identifier)];
        // Those of an element that are not views are its actions.
        if (!element || (node.isElement && element->_node.activate)) {
            continue;
        }
        [result addObject:element];
#if !TARGET_OS_OSX
        // There an element hides what is within it, so the controls of a row come after it.
        if (element->_node.isElement) {
            append(element->_node, result);
        }
#endif
    }
}

AccessibilityElements *AccessibilityBridge::actionsOf(const AccessibilityNode &node) const {
    NSMutableArray *result = [NSMutableArray array];
    if (node.isElement) {
        for (const uint64_t identifier : node.children) {
            MorphglassAccessibilityElement *element = elements_[@(identifier)];
            if (element && element->_node.activate) {
                [result addObject:element];
            }
        }
    }
    return result;
}

MorphglassAccessibilityElement *AccessibilityBridge::parentOf(const AccessibilityNode &node) const {
    size_t parent = node.parent;
#if !TARGET_OS_OSX
    while (tree_->nodes[parent].isElement) {
        parent = tree_->nodes[parent].parent;
    }
#endif
    return parent == 0 ? nil : elements_[@(tree_->nodes[parent].identifier)];
}

MorphglassAccessibilityElement *AccessibilityBridge::focusedElement() {
    if (!tree_) {
        rebuild();
    }
    return elements_[@(tree_->focus)];
}

MorphglassAccessibilityElement *AccessibilityBridge::elementAt(lightmorph::Point point) {
    if (!tree_) {
        rebuild();
    }
    for (const auto &node : tree_->nodes | std::views::reverse) {
        const bool isAction = node.activate && tree_->nodes[node.parent].isElement;
        if (!isAction && node.frame && point.x >= node.frame->origin.x && point.y >= node.frame->origin.y &&
            point.x < node.frame->origin.x + node.frame->size.width &&
            point.y < node.frame->origin.y + node.frame->size.height) {
            return elements_[@(node.identifier)];
        }
    }
    return nil;
}

bool AccessibilityBridge::perform(
    MorphglassAccessibilityElement *element, const std::function<void(const AccessibilityNode &)> &action
) {
    if (!element->_bridge) {
        return false;
    }
    // The action may change the tree, or close the view.
    const AccessibilityNode node = element->_node;
    try {
        action(node);
    } catch (const std::exception &error) {
        os_log_error(OS_LOG_DEFAULT, "Morphglass accessibility action failed: %{public}s", error.what());
    }
    // A reader asks for the new value right away.
    if (element->_bridge) {
        element->_bridge->rebuild();
    }
    return true;
}

void AccessibilityBridge::announce(const std::string &announcement) const {
    HostView *view = view_;
    NSString *text = textOrNil(announcement);
    if (view && text) {
        postAccessibilityAnnouncement(view, text);
    }
}

void AccessibilityBridge::update() {
    if (!tree_ || pending_) {
        return;
    }
    const double wait = nextTime_ - CACurrentMediaTime();
    if (wait <= 0) {
        rebuild();
        return;
    }
    pending_ = true;
    const std::weak_ptr<AccessibilityBridge> weakBridge = weak_from_this();
    dispatch_after(
        dispatch_time(DISPATCH_TIME_NOW, static_cast<int64_t>(wait * NSEC_PER_SEC)),
        dispatch_get_main_queue(),
        ^{
          if (const auto bridge = weakBridge.lock()) {
              bridge->pending_ = false;
              bridge->rebuild();
          }
        }
    );
}

void AccessibilityBridge::rebuild() {
    HostView *view = view_;
    const bool isFirst = !tree_;
    const uint64_t focus = isFirst ? AccessibilityTree::root : tree_->focus;
    const uint64_t presented = isFirst ? AccessibilityTree::root : presentedIn(*tree_);
    nextTime_ = CACurrentMediaTime() + updateInterval;
    tree_.emplace(*scene_, !TARGET_OS_OSX);
    AccessibilityChanges changes;
    NSMutableDictionary<NSNumber *, MorphglassAccessibilityElement *> *previous = elements_;
    elements_ = [NSMutableDictionary dictionaryWithCapacity:tree_->nodes.size()];
    for (const auto &node : tree_->nodes | std::views::drop(1)) {
        NSNumber *identifier = @(node.identifier);
        MorphglassAccessibilityElement *element = previous[identifier];
        if (element) {
            [previous removeObjectForKey:identifier];
            const auto &before = element->_node;
            if (before.label != node.label) {
                [changes.labels addObject:element];
            }
            if (!sameValue(before, node)) {
                [changes.values addObject:element];
            }
            if (before.selection != node.selection) {
                [changes.selections addObject:element];
            }
            changes.moved |= !sameFrame(before.frame, node.frame);
        } else {
#if TARGET_OS_OSX
            element = [MorphglassAccessibilityElement new];
#else
            element = [[MorphglassAccessibilityElement alloc] initWithAccessibilityContainer:view];
#endif
            element->_bridge = this;
            [changes.added addObject:element];
        }
        element->_node = node;
        elements_[identifier] = element;
    }
    for (MorphglassAccessibilityElement *element in previous.objectEnumerator) {
        element->_bridge = nullptr;
        [changes.removed addObject:element];
    }
    if (isFirst || !view) {
        return;
    }
    changes.screen = presented != presentedIn(*tree_);
    changes.focused = focus == tree_->focus ? nil : elements_[@(tree_->focus)];
    postAccessibilityChanges(view, changes);
}
} // namespace morphglass::detail
