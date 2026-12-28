//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Platform/Apple/Accessibility/AccessibilityBridge.h"
#include <algorithm>

using Traits = morphglass::AccessibilityTraits;
using morphglass::hasAny;
using morphglass::detail::AccessibilityBridge;
using morphglass::detail::AccessibilityNode;
using morphglass::detail::AccessibilityRole;
using morphglass::detail::takesText;
using morphglass::detail::textOrNil;

@implementation MorphglassAccessibilityElement

// MARK: What it is

- (BOOL)isAccessibilityElement {
    return _bridge != nullptr;
}

- (NSAccessibilityRole)accessibilityRole {
    switch (_node.role) {
        case AccessibilityRole::Window:
        case AccessibilityRole::Group:
        case AccessibilityRole::Dialog:
            return NSAccessibilityGroupRole;
        case AccessibilityRole::List:
            return NSAccessibilityListRole;
        case AccessibilityRole::ListItem:
            // What is within a button or a text is not reached.
            if (_bridge && _bridge->elementsIn(_node).count > 0) {
                return NSAccessibilityGroupRole;
            }
            return morphglass::detail::isOperable(_node.traits) ? NSAccessibilityButtonRole
                                                                : NSAccessibilityStaticTextRole;
        case AccessibilityRole::TabBar:
            return NSAccessibilityTabGroupRole;
        case AccessibilityRole::Tab:
            return NSAccessibilityRadioButtonRole;
        case AccessibilityRole::Menu:
            return NSAccessibilityMenuRole;
        case AccessibilityRole::MenuItem:
            return NSAccessibilityMenuItemRole;
        case AccessibilityRole::PasswordField:
        case AccessibilityRole::SearchField:
        case AccessibilityRole::TextField:
            return NSAccessibilityTextFieldRole;
        case AccessibilityRole::TextArea:
            return NSAccessibilityTextAreaRole;
        case AccessibilityRole::Button:
            return NSAccessibilityButtonRole;
        case AccessibilityRole::ToggleButton:
        case AccessibilityRole::Switch:
            return NSAccessibilityCheckBoxRole;
        case AccessibilityRole::Slider:
            return NSAccessibilitySliderRole;
        case AccessibilityRole::Link:
            return NSAccessibilityLinkRole;
        case AccessibilityRole::Header:
            // WebKit's, which AppKit has no constant for.
            return @"AXHeading";
        case AccessibilityRole::Image:
            return NSAccessibilityImageRole;
        case AccessibilityRole::ProgressIndicator:
            return NSAccessibilityProgressIndicatorRole;
        case AccessibilityRole::Text:
            return NSAccessibilityStaticTextRole;
    }
    return NSAccessibilityUnknownRole;
}

- (NSAccessibilitySubrole)accessibilitySubrole {
    switch (_node.role) {
        case AccessibilityRole::Dialog:
            return NSAccessibilityDialogSubrole;
        case AccessibilityRole::Tab:
            return NSAccessibilityTabButtonSubrole;
        case AccessibilityRole::PasswordField:
            return NSAccessibilitySecureTextFieldSubrole;
        case AccessibilityRole::SearchField:
            return NSAccessibilitySearchFieldSubrole;
        case AccessibilityRole::ToggleButton:
            return NSAccessibilityToggleSubrole;
        case AccessibilityRole::Switch:
            return NSAccessibilitySwitchSubrole;
        default:
            return nil;
    }
}

- (NSString *)accessibilityRoleDescription {
    return NSAccessibilityRoleDescription(self.accessibilityRole, self.accessibilitySubrole);
}

- (BOOL)morphglass_isText {
    return [self.accessibilityRole isEqualToString:NSAccessibilityStaticTextRole];
}

- (NSString *)accessibilityLabel {
    // The text of a label is its value.
    return self.morphglass_isText ? nil : textOrNil(_node.label);
}

- (id)accessibilityValue {
    if (self.morphglass_isText) {
        const auto separator = _node.label.empty() || _node.value.empty() ? "" : ", ";
        return textOrNil(_node.label + separator + _node.value);
    }
    if (_node.role == AccessibilityRole::Tab) {
        return @(hasAny(_node.traits, Traits::Selected));
    }
    if (hasAny(_node.traits, Traits::ToggleButton)) {
        return _node.value == "mixed" ? @2 : @(_node.value == "1");
    }
    if (_node.range) {
        return @(_node.range->value);
    }
    return _node.selection ? [NSString stringWithUTF8String:_node.value.c_str()] : textOrNil(_node.value);
}

// What is read instead of the number.
- (NSString *)accessibilityValueDescription {
    return _node.range ? textOrNil(_node.value) : nil;
}

- (id)accessibilityMinValue {
    return _node.range ? @(_node.range->minimum) : nil;
}

- (id)accessibilityMaxValue {
    return _node.range ? @(_node.range->maximum) : nil;
}

- (NSString *)accessibilityHelp {
    return textOrNil(_node.hint);
}

- (BOOL)isAccessibilityEnabled {
    return !hasAny(_node.traits, Traits::NotEnabled);
}

- (BOOL)isAccessibilitySelected {
    return hasAny(_node.traits, Traits::Selected);
}

// MARK: Where it is

- (id)accessibilityParent {
    if (!_bridge) {
        return nil;
    }
    return _bridge->parentOf(_node) ?: NSAccessibilityUnignoredAncestor(_bridge->view());
}

- (NSArray *)accessibilityChildren {
    return _bridge ? _bridge->elementsIn(_node) : @[];
}

- (NSArray *)accessibilityTabs {
    return _node.role == AccessibilityRole::TabBar ? self.accessibilityChildren : nil;
}

- (id)accessibilityWindow {
    return _bridge ? _bridge->view().window : nil;
}

- (id)accessibilityTopLevelUIElement {
    return self.accessibilityWindow;
}

- (NSRect)accessibilityFrame {
    NSView *view = _bridge ? _bridge->view() : nil;
    if (!view.window) {
        return NSZeroRect;
    }
    if (!_node.frame) {
        // One that is turned in space.
        MorphglassAccessibilityElement *parent = _bridge->parentOf(_node);
        return parent ? parent.accessibilityFrame : view.accessibilityFrame;
    }
    const auto &[origin, size] = *_node.frame;
    return [view.window
        convertRectToScreen:[view convertRect:NSMakeRect(origin.x, origin.y, size.width, size.height)
                                       toView:nil]];
}

// MARK: The keyboard

- (BOOL)isAccessibilityFocused {
    return _bridge && _bridge->view().window.firstResponder == _bridge->view() &&
           _bridge->focusedElement() == self;
}

- (void)setAccessibilityFocused:(BOOL)focused {
    if (focused && _node.canBecomeFocused && _bridge) {
        NSView *view = _bridge->view();
        [view.window makeFirstResponder:view];
        AccessibilityBridge::perform(self, [](const AccessibilityNode &node) { node.takeFocus(); });
    }
}

// MARK: What it does

- (BOOL)accessibilityPerformPress {
    return AccessibilityBridge::perform(self, [](const AccessibilityNode &node) { node.click(); });
}

- (BOOL)accessibilityPerformIncrement {
    return AccessibilityBridge::perform(self, [](const AccessibilityNode &node) { node.adjust(1); });
}

- (BOOL)accessibilityPerformDecrement {
    return AccessibilityBridge::perform(self, [](const AccessibilityNode &node) { node.adjust(-1); });
}

- (void)setAccessibilityValue:(id)value {
    if (_node.range && [value isKindOfClass:NSNumber.class]) {
        const double number = [value doubleValue];
        AccessibilityBridge::perform(self, [number](const AccessibilityNode &node) {
            node.setValue(number);
        });
    } else if (takesText(_node) && [value isKindOfClass:NSString.class]) {
        const std::string text = static_cast<NSString *>(value).UTF8String ?: "";
        AccessibilityBridge::perform(self, [&text](const AccessibilityNode &node) { node.setText(text); });
    }
}

- (NSArray<NSAccessibilityCustomAction *> *)accessibilityCustomActions {
    NSMutableArray<NSAccessibilityCustomAction *> *result = [NSMutableArray array];
    if (_bridge) {
        for (MorphglassAccessibilityElement *action in _bridge->actionsOf(_node)) {
            [result addObject:[[NSAccessibilityCustomAction alloc]
                                  initWithName:textOrNil(action->_node.label) ?: @""
                                       handler:^BOOL {
                                         return [action accessibilityPerformPress];
                                       }]];
        }
    }
    return result.count > 0 ? result : nil;
}

- (BOOL)isAccessibilitySelectorAllowed:(SEL)selector {
    const bool isEnabled = _bridge && !hasAny(_node.traits, Traits::NotEnabled);
    if (selector == @selector(accessibilityPerformPress)) {
        return isEnabled && _node.isElement && !_node.range && morphglass::detail::isOperable(_node.traits);
    }
    if (selector == @selector(setAccessibilityValue:) && takesText(_node)) {
        return isEnabled;
    }
    if (selector == @selector(accessibilityPerformIncrement) ||
        selector == @selector(accessibilityPerformDecrement) ||
        selector == @selector(setAccessibilityValue:)) {
        return isEnabled && _node.range && hasAny(_node.traits, Traits::Adjustable);
    }
    if (selector == @selector(setAccessibilityFocused:)) {
        return isEnabled && _node.canBecomeFocused;
    }
    if (selector == @selector(setAccessibilitySelectedTextRange:)) {
        // A password has other characters than those told.
        return isEnabled && _node.selection && !hasAny(_node.traits, Traits::SecureTextEntry);
    }
    NSString *name = NSStringFromSelector(selector);
    if ([name hasPrefix:@"accessibilityPerform"] || [name hasPrefix:@"setAccessibility"]) {
        return NO;
    }
    return [super isAccessibilitySelectorAllowed:selector];
}

// MARK: Its text

- (NSString *)morphglass_text {
    return _node.selection ? [NSString stringWithUTF8String:_node.value.c_str()] : nil;
}

- (NSInteger)accessibilityNumberOfCharacters {
    return static_cast<NSInteger>(self.morphglass_text.length);
}

- (NSRange)accessibilityVisibleCharacterRange {
    return NSMakeRange(0, self.morphglass_text.length);
}

- (NSRange)accessibilitySelectedTextRange {
    const auto selection = _node.selection.value_or(morphglass::TextRange{});
    const NSUInteger length = self.morphglass_text.length;
    const NSUInteger start = std::min<NSUInteger>(selection.location, length);
    return NSMakeRange(start, std::min<NSUInteger>(selection.length, length - start));
}

- (void)setAccessibilitySelectedTextRange:(NSRange)range {
    if (_node.selection && range.location != NSNotFound) {
        const morphglass::TextRange selection{range.location, range.length};
        AccessibilityBridge::perform(self, [selection](const AccessibilityNode &node) {
            node.select(selection);
        });
    }
}

- (NSString *)accessibilitySelectedText {
    return _node.selection ? [self accessibilityStringForRange:self.accessibilitySelectedTextRange] : nil;
}

- (NSString *)accessibilityStringForRange:(NSRange)range {
    NSString *text = self.morphglass_text;
    return NSMaxRange(range) <= text.length ? [text substringWithRange:range] : nil;
}

// shortcut: a line that wraps is not told apart from the next, ask the layout for them if it matters.
- (NSRange)accessibilityRangeForLine:(NSInteger)line {
    NSString *text = self.morphglass_text;
    NSRange range = [text lineRangeForRange:NSMakeRange(0, 0)];
    while (line > 0 && NSMaxRange(range) < text.length) {
        range = [text lineRangeForRange:NSMakeRange(NSMaxRange(range), 0)];
        --line;
    }
    return range;
}

- (NSInteger)accessibilityLineForIndex:(NSInteger)index {
    NSString *text = self.morphglass_text;
    NSInteger line = 0;
    for (NSUInteger end = NSMaxRange([text lineRangeForRange:NSMakeRange(0, 0)]);
         end < text.length && end <= static_cast<NSUInteger>(std::max<NSInteger>(index, 0));
         end = NSMaxRange([text lineRangeForRange:NSMakeRange(end, 0)])) {
        ++line;
    }
    return line;
}

- (NSInteger)accessibilityInsertionPointLineNumber {
    return
        [self accessibilityLineForIndex:static_cast<NSInteger>(self.accessibilitySelectedTextRange.location)];
}

- (NSRange)accessibilityRangeForIndex:(NSInteger)index {
    NSString *text = self.morphglass_text;
    return index >= 0 && static_cast<NSUInteger>(index) < text.length
               ? [text rangeOfComposedCharacterSequenceAtIndex:static_cast<NSUInteger>(index)]
               : NSMakeRange(text.length, 0);
}

- (NSRect)accessibilityFrameForRange:(NSRange)range {
    return self.accessibilityFrame;
}

@end

namespace morphglass::detail {
void postAccessibilityChanges(NSView *view, const AccessibilityChanges &changes) {
    for (MorphglassAccessibilityElement *element in changes.removed) {
        NSAccessibilityPostNotification(element, NSAccessibilityUIElementDestroyedNotification);
    }
    for (MorphglassAccessibilityElement *element in changes.labels) {
        // The text of a label is its value.
        NSAccessibilityPostNotification(
            element,
            element->_node.role == AccessibilityRole::Text ? NSAccessibilityValueChangedNotification
                                                           : NSAccessibilityTitleChangedNotification
        );
    }
    for (MorphglassAccessibilityElement *element in changes.values) {
        NSAccessibilityPostNotification(element, NSAccessibilityValueChangedNotification);
    }
    for (MorphglassAccessibilityElement *element in changes.selections) {
        NSAccessibilityPostNotification(element, NSAccessibilitySelectedTextChangedNotification);
    }
    if (changes.moved || changes.added.count > 0 || changes.removed.count > 0) {
        NSAccessibilityPostNotificationWithUserInfo(
            view, NSAccessibilityLayoutChangedNotification, @{NSAccessibilityUIElementsKey : changes.added}
        );
    }
    if (changes.focused && view.window.firstResponder == view) {
        NSAccessibilityPostNotification(changes.focused, NSAccessibilityFocusedUIElementChangedNotification);
    }
}

void postAccessibilityAnnouncement(NSView *view, NSString *announcement) {
    if (NSWindow *window = view.window) {
        NSAccessibilityPostNotificationWithUserInfo(
            window, NSAccessibilityAnnouncementRequestedNotification, @{
                NSAccessibilityAnnouncementKey : announcement,
                NSAccessibilityPriorityKey : @(NSAccessibilityPriorityMedium)
            }
        );
    }
}
} // namespace morphglass::detail
