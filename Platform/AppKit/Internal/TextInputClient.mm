//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#import "Platform/AppKit/Internal/TextInputClient.h"
#import <Carbon/Carbon.h>
#import <os/log.h>
#include "Platform/Apple/Text/TextInputBridge.h"
#include <functional>
#include <optional>
#include <utility>

using morphglass::Key;
using morphglass::TextInput;
using morphglass::detail::rangeFrom;
using morphglass::detail::utf8From;

namespace {
// The commands of the Mac's Control keys, which are not those of a key of their own, as the keys that do the
// same.
std::optional<morphglass::KeyEvent> keyForCommand(SEL command) {
    static const std::pair<NSString *, std::pair<Key, uint32_t>> commands[] = {
        {@"moveBackward", {Key::Left, 0}},
        {@"moveForward", {Key::Right, 0}},
        {@"moveUp", {Key::Up, 0}},
        {@"moveDown", {Key::Down, 0}},
        {@"moveWordBackward", {Key::Left, morphglass::Option}},
        {@"moveWordForward", {Key::Right, morphglass::Option}},
        {@"moveToBeginningOfParagraph", {Key::Left, morphglass::Command}},
        {@"moveToEndOfParagraph", {Key::Right, morphglass::Command}},
        {@"moveToBeginningOfLine", {Key::Left, morphglass::Command}},
        {@"moveToEndOfLine", {Key::Right, morphglass::Command}},
        {@"deleteBackward", {Key::Delete, 0}},
        {@"deleteForward", {Key::ForwardDelete, 0}},
        {@"deleteWordBackward", {Key::Delete, morphglass::Option}},
        {@"deleteToEndOfParagraph", {Key::ForwardDelete, morphglass::Command}},
        {@"insertNewline", {Key::Return, 0}},
    };
    NSString *name = NSStringFromSelector(command);
    const BOOL selects = [name hasSuffix:@"AndModifySelection:"];
    name = [name stringByReplacingOccurrencesOfString:selects ? @"AndModifySelection:" : @":" withString:@""];
    for (const auto &[known, key] : commands) {
        if ([name isEqualToString:known]) {
            return morphglass::KeyEvent{
                key.first, true, false, key.second | (selects ? morphglass::Shift : 0u), ""
            };
        }
    }
    return {};
}
} // namespace

@implementation MorphglassTextInputClient {
    __weak NSView *_view;
    std::shared_ptr<morphglass::WindowScene> _scene;
    std::weak_ptr<TextInput> _input;
    lightmorph::Rect _caret;
    BOOL _composing;
    BOOL _secure;
    // The key that the system reads now, and whether it gave it back.
    NSEvent *_event;
    BOOL _declined;
}

- (instancetype)initWithView:(NSView *)view scene:(std::shared_ptr<morphglass::WindowScene>)scene {
    if ((self = [super init])) {
        _view = view;
        _scene = std::move(scene);
        _context = [[NSTextInputContext alloc] initWithClient:self];
    }
    return self;
}

- (void)dealloc {
    if (_secure) {
        DisableSecureEventInput();
    }
}

- (BOOL)takesKey:(NSEvent *)event {
    if (!_scene->textInput() || (event.modifierFlags & NSEventModifierFlagCommand)) {
        return NO;
    }
    _event = event;
    _declined = NO;
    const BOOL taken = [_context handleEvent:event];
    _event = nil;
    return taken && !_declined;
}

- (void)update {
    const auto input = _scene->textInput();
    // A click, or the focus that left, ended the composition, which the input method would go on with.
    if (_composing && (!input || _input.lock() != input || !input->hasMarkedText())) {
        [_context discardMarkedText];
    }
    _input = input;
    _composing = input && input->hasMarkedText();
    // As AppKit's own secure field: no other application reads the keys, and only a plain keyboard types.
    const BOOL secure = input && input->isSecureTextEntry() && NSApp.active && _view.window.isKeyWindow &&
                        _view.window.firstResponder == _view;
    if (secure != _secure) {
        _secure = secure;
        secure ? EnableSecureEventInput() : DisableSecureEventInput();
        _context.allowedInputSourceLocales = secure ? @[ NSAllRomanInputSourcesLocaleIdentifier ] : nil;
    }
    if (const auto caret = input ? input->caretRect() : lightmorph::Rect{}; !(caret == _caret)) {
        _caret = caret;
        [_context invalidateCharacterCoordinates];
    }
}

- (void)_type:(const std::function<void(TextInput &)> &)action {
    const auto input = _scene->textInput();
    if (!input) {
        return;
    }
    try {
        action(*input);
        _composing = input->hasMarkedText();
    } catch (const std::exception &error) {
        os_log_error(OS_LOG_DEFAULT, "Morphglass text input failed: %{public}s", error.what());
    }
    _view.needsDisplay = YES;
}

// MARK: NSTextInputClient

- (void)insertText:(id)text replacementRange:(NSRange)range {
    [self _type:[&](TextInput &input) {
        if (range.location != NSNotFound) {
            // The letter of a held key, by the accented one that was chosen.
            morphglass::detail::replaceText(input, rangeFrom(range), utf8From(text));
        } else {
            input.insertText(utf8From(text));
        }
    }];
}

- (void)doCommandBySelector:(SEL)command {
    // Arrows, Return, Tab and the like are keys to Morphglass.
    const bool isControl = _event && (_event.modifierFlags & NSEventModifierFlagControl) &&
                           _event.charactersIgnoringModifiers.length == 1 &&
                           [_event.charactersIgnoringModifiers characterAtIndex:0] < NSUpArrowFunctionKey;
    const auto key = isControl || !_event ? keyForCommand(command) : std::nullopt;
    if (!key) {
        _declined = YES;
        return;
    }
    [self _type:[&](TextInput &) { _scene->dispatchKey(*key); }];
}

- (void)setMarkedText:(id)text selectedRange:(NSRange)selection replacementRange:(NSRange)range {
    [self _type:[&](TextInput &input) {
        if (range.location != NSNotFound && !input.hasMarkedText()) {
            input.setSelectedTextRange(rangeFrom(range));
        }
        input.setMarkedText(utf8From(text), rangeFrom(selection));
    }];
}

- (void)unmarkText {
    [self _type:[](TextInput &input) { input.unmarkText(); }];
}

- (BOOL)hasMarkedText {
    const auto input = _scene->textInput();
    return input && input->hasMarkedText();
}

- (NSRange)markedRange {
    const auto input = _scene->textInput();
    const auto range = input ? input->markedTextRange() : std::nullopt;
    return range ? rangeFrom(*range) : NSMakeRange(NSNotFound, 0);
}

- (NSRange)selectedRange {
    const auto input = _scene->textInput();
    return input ? rangeFrom(input->selectedTextRange()) : NSMakeRange(NSNotFound, 0);
}

- (NSArray<NSAttributedStringKey> *)validAttributesForMarkedText {
    return @[];
}

- (NSAttributedString *)attributedSubstringForProposedRange:(NSRange)range
                                                actualRange:(NSRangePointer)actualRange {
    const auto input = _scene->textInput();
    const NSRange there =
        input ? NSIntersectionRange(range, NSMakeRange(0, input->textLength())) : NSMakeRange(0, 0);
    if (!there.length) {
        return nil;
    }
    if (actualRange) {
        *actualRange = there;
    }
    return [[NSAttributedString alloc] initWithString:@(input->textInRange(rangeFrom(there)).c_str())];
}

- (NSRect)firstRectForCharacterRange:(NSRange)range actualRange:(NSRangePointer)actualRange {
    const auto input = _scene->textInput();
    if (!input) {
        return NSZeroRect;
    }
    const auto rect =
        range.location == NSNotFound ? input->caretRect() : input->firstRectForRange(rangeFrom(range));
    const NSRect here = NSMakeRect(rect.origin.x, rect.origin.y, rect.size.width, rect.size.height);
    return [_view.window convertRectToScreen:[_view convertRect:here toView:nil]];
}

- (NSUInteger)characterIndexForPoint:(NSPoint)point {
    const auto input = _scene->textInput();
    if (!input) {
        return NSNotFound;
    }
    const NSPoint here = [_view convertPoint:[_view.window convertPointFromScreen:point] fromView:nil];
    return input->closestOffsetToPoint({here.x, here.y});
}

- (NSInteger)windowLevel {
    return _view.window.level;
}

@end
