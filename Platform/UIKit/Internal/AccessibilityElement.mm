//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#import "Platform/UIKit/Internal/TextInputView.h"
#include "Platform/Apple/Accessibility/AccessibilityBridge.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include <cmath>

using Traits = morphglass::AccessibilityTraits;
using morphglass::AccessibilityContainerType;
using morphglass::hasAny;
using morphglass::detail::AccessibilityBridge;
using morphglass::detail::AccessibilityNode;
using morphglass::detail::isOperable;
using morphglass::detail::textOrNil;

@implementation MorphglassAccessibilityElement

// MARK: What it is

- (BOOL)isAccessibilityElement {
    return _bridge && _node.isElement;
}

- (NSString *)accessibilityLabel {
    return textOrNil(_node.label);
}

- (NSString *)accessibilityValue {
    if (hasAny(_node.traits, Traits::ToggleButton)) {
        if (@available(iOS 17.0, tvOS 17.0, *)) {
            // The trait has it read as on or off.
            return textOrNil(_node.value);
        }
        return _node.value == "mixed" ? @"Mixed" : _node.value == "1" ? @"On" : @"Off";
    }
    return textOrNil(_node.value);
}

- (NSString *)accessibilityHint {
    return textOrNil(_node.hint);
}

// shortcut: UIKit has no public trait for a text field, so one that is not being edited is read by its name
// and its text alone. Add it if there is ever one.
- (UIAccessibilityTraits)accessibilityTraits {
    if (_node.container == AccessibilityContainerType::TabBar) {
        return UIAccessibilityTraitTabBar;
    }
    UIAccessibilityTraits result = UIAccessibilityTraitNone;
    const auto add = [&](Traits own, UIAccessibilityTraits native) {
        result |= hasAny(_node.traits, own) ? native : UIAccessibilityTraitNone;
    };
    add(Traits::Button, UIAccessibilityTraitButton);
    add(Traits::Link, UIAccessibilityTraitLink);
    add(Traits::Image, UIAccessibilityTraitImage);
    add(Traits::Selected, UIAccessibilityTraitSelected);
    add(Traits::StaticText, UIAccessibilityTraitStaticText);
    add(Traits::Header, UIAccessibilityTraitHeader);
    add(Traits::SearchField, UIAccessibilityTraitSearchField);
    add(Traits::Adjustable, UIAccessibilityTraitAdjustable);
    add(Traits::NotEnabled, UIAccessibilityTraitNotEnabled);
    if (@available(iOS 17.0, tvOS 17.0, *)) {
        add(Traits::ToggleButton, UIAccessibilityTraitToggleButton);
    } else {
        add(Traits::ToggleButton, UIAccessibilityTraitButton);
    }
    return result;
}

// MARK: Where it is

- (id)accessibilityContainer {
    return (_bridge ? _bridge->parentOf(_node) : nil) ?: [super accessibilityContainer];
}

- (NSArray *)accessibilityElements {
    return _bridge && !_node.isElement ? _bridge->elementsIn(_node) : nil;
}

- (UIAccessibilityContainerType)accessibilityContainerType {
    if (_node.container == AccessibilityContainerType::List) {
        return UIAccessibilityContainerTypeList;
    }
    return _node.isElement || _node.label.empty() ? UIAccessibilityContainerTypeNone
                                                  : UIAccessibilityContainerTypeSemanticGroup;
}

- (CGRect)accessibilityFrame {
    UIView *view = _bridge ? _bridge->view() : nil;
    if (!view) {
        return CGRectZero;
    }
    if (!_node.frame) {
        // One that is turned in space.
        return [self.accessibilityContainer accessibilityFrame];
    }
    const auto &[origin, size] = *_node.frame;
    return UIAccessibilityConvertFrameToScreenCoordinates(
        CGRectMake(origin.x, origin.y, size.width, size.height), view
    );
}

// As a scroll view does for the views in it.
- (void)accessibilityElementDidBecomeFocused {
    [super accessibilityElementDidBecomeFocused];
    AccessibilityBridge::perform(self, [](const AccessibilityNode &node) { node.reveal(); });
}

// MARK: Its text

#if !TARGET_OS_TV
// Of iOS 18.1. While a text is edited, what the keyboard types into answers for its characters, its lines and
// its caret. A password has other characters than those told.
- (id<UITextInput>)accessibilityTextInputResponder {
    if (!_bridge || !_node.selection || hasAny(_node.traits, Traits::SecureTextEntry) ||
        _bridge->focusedElement() != self) {
        return nil;
    }
    for (UIView *view in _bridge->view().subviews) {
        if (view.isFirstResponder && [view isKindOfClass:MorphglassTextInputView.class]) {
            return static_cast<MorphglassTextInputView *>(view);
        }
    }
    return nil;
}
#endif

// MARK: What it does

- (BOOL)accessibilityActivate {
    if (!isOperable(_node.traits) || hasAny(_node.traits, Traits::NotEnabled)) {
        return NO;
    }
    return AccessibilityBridge::perform(self, [](const AccessibilityNode &node) { node.click(); });
}

- (void)accessibilityIncrement {
    AccessibilityBridge::perform(self, [](const AccessibilityNode &node) { node.adjust(1); });
}

- (void)accessibilityDecrement {
    AccessibilityBridge::perform(self, [](const AccessibilityNode &node) { node.adjust(-1); });
}

- (NSArray<UIAccessibilityCustomAction *> *)accessibilityCustomActions {
    NSMutableArray<UIAccessibilityCustomAction *> *result = [NSMutableArray array];
    if (_bridge) {
        for (MorphglassAccessibilityElement *action in _bridge->actionsOf(_node)) {
            [result addObject:[[UIAccessibilityCustomAction alloc]
                                   initWithName:textOrNil(action->_node.label) ?: @""
                                  actionHandler:^BOOL(UIAccessibilityCustomAction *) {
                                    return [action accessibilityActivate];
                                  }]];
        }
    }
    return result.count > 0 ? result : nil;
}

// shortcut: left goes on from right to left too, ask the view for its direction if there are such pages.
- (BOOL)accessibilityScroll:(UIAccessibilityScrollDirection)direction {
    const auto scrollView = _bridge && !_node.isElement
                                ? std::dynamic_pointer_cast<morphglass::ScrollView>(_node.view.lock())
                                : nullptr;
    if (scrollView && scrollView->isScrollEnabled()) {
        const auto least = scrollView->minimumContentOffset();
        const auto most = scrollView->maximumContentOffset();
        const auto offset = scrollView->contentOffset();
        const bool isVertical = most.y > least.y;
        const bool isAcross = direction == UIAccessibilityScrollDirectionLeft ||
                              direction == UIAccessibilityScrollDirectionRight;
        const bool isUpright =
            direction == UIAccessibilityScrollDirectionUp || direction == UIAccessibilityScrollDirectionDown;
        const bool forward = direction == UIAccessibilityScrollDirectionDown ||
                             direction == UIAccessibilityScrollDirectionLeft ||
                             direction == UIAccessibilityScrollDirectionNext;
        const auto &end = forward ? most : least;
        const double rest = isVertical ? end.y - offset.y : end.x - offset.x;
        if (!(isVertical ? isAcross : isUpright) && std::abs(rest) >= 1) {
            AccessibilityBridge::perform(self, [forward](const AccessibilityNode &node) {
                node.scroll(forward);
            });
            UIAccessibilityPostNotification(UIAccessibilityPageScrolledNotification, nil);
            return YES;
        }
    }
    return [self.accessibilityContainer accessibilityScroll:direction];
}

@end

namespace morphglass::detail {
void postAccessibilityChanges(UIView *, const AccessibilityChanges &changes) {
    if (changes.screen) {
        // The reader goes to the first element.
        UIAccessibilityPostNotification(UIAccessibilityScreenChangedNotification, nil);
    } else if (changes.added.count > 0 || changes.removed.count > 0) {
        UIAccessibilityPostNotification(UIAccessibilityLayoutChangedNotification, nil);
    }
}

void postAccessibilityAnnouncement(UIView *, NSString *announcement) {
    UIAccessibilityPostNotification(UIAccessibilityAnnouncementNotification, announcement);
}
} // namespace morphglass::detail
