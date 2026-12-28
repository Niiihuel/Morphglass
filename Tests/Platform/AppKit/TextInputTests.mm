//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#import <AppKit/AppKit.h>
#import "Platform/AppKit/include/MorphglassHostView.h"
#include "Morphglass/Application/Pasteboard.h"
#include "Morphglass/Views/SearchTextField/SearchTextField.h"
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>

using morphglass::TextField;

namespace {
void require(bool condition, const std::string &message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

constexpr NSRange nowhere{NSNotFound, 0};

struct Stage {
    std::shared_ptr<morphglass::View> root = std::make_shared<morphglass::View>();
    std::shared_ptr<TextField> field = std::make_shared<TextField>();
    std::shared_ptr<TextField> secret = std::make_shared<TextField>();
    NSWindow *window;
    MorphglassHostView *host;
    id<NSTextInputClient> client;

    Stage() {
        window = [[NSWindow alloc] initWithContentRect:NSMakeRect(100, 100, 400, 300)
                                             styleMask:NSWindowStyleMaskTitled
                                               backing:NSBackingStoreBuffered
                                                 defer:NO];
        window.releasedWhenClosed = NO;
        host = [[MorphglassHostView alloc] initWithFrame:NSMakeRect(0, 0, 400, 300) rootView:root];
        window.contentView = host;
        field->setFrame({20, 20, 300, 34});
        secret->setFrame({20, 80, 300, 34});
        secret->setSecureTextEntry(true);
        root->addSubview(field);
        root->addSubview(secret);
        [window makeKeyAndOrderFront:nil];
        [window makeFirstResponder:host];
        client = host.inputContext.client;
        field->becomeFirstResponder();
        wait();
    }

    ~Stage() {
        [window close];
    }

    void wait(double seconds = 0.1) {
        [NSRunLoop.mainRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:seconds]];
    }

    void
    key(unsigned short code, NSString *characters, NSEventModifierFlags flags = 0, NSString *typed = nil) {
        for (const NSEventType type : {NSEventTypeKeyDown, NSEventTypeKeyUp}) {
            NSEvent *event = [NSEvent keyEventWithType:type
                                              location:NSZeroPoint
                                         modifierFlags:flags
                                             timestamp:NSProcessInfo.processInfo.systemUptime
                                          windowNumber:window.windowNumber
                                               context:nil
                                            characters:typed ?: characters
                           charactersIgnoringModifiers:characters
                                             isARepeat:NO
                                               keyCode:code];
            type == NSEventTypeKeyDown ? [host keyDown:event] : [host keyUp:event];
        }
    }
};

void typesAndMoves() {
    Stage stage;
    auto &field = *stage.field;
    stage.key(4, @"h");
    stage.key(34, @"i");
    require(field.text() == "hi", "Keys do not type: " + field.text());
    NSString *left = [NSString stringWithFormat:@"%C", static_cast<unichar>(NSLeftArrowFunctionKey)];
    stage.key(123, left, NSEventModifierFlagFunction | NSEventModifierFlagNumericPad);
    require(field.selectedTextRange() == morphglass::TextRange{1, 0}, "An arrow does not move the caret");
    stage.key(51, @"\u007F");
    require(field.text() == "i", "Delete does not erase: " + field.text());
    int returned = 0;
    field.addAction([&](const auto &) { ++returned; }, morphglass::ControlEvent::EditingDidEndOnExit);
    stage.key(36, @"\r");
    require(returned == 1 && field.text() == "i", "Return is not the field's");
    // What every text of the Mac does with Control.
    field.setText("one two");
    stage.key(0, @"a", NSEventModifierFlagControl, @"\x01");
    require(field.selectedTextRange() == morphglass::TextRange{0, 0}, "Control-A does not go to the start");
    stage.key(3, @"f", NSEventModifierFlagControl, @"\x06");
    stage.key(40, @"k", NSEventModifierFlagControl, @"\x0B");
    require(field.text() == "o", "Control-K does not erase to the end: " + field.text());
    [stage.client doCommandBySelector:@selector(moveBackwardAndModifySelection:)];
    require(field.selectedTextRange() == morphglass::TextRange{0, 1}, "A command does not select");
    stage.key(48, @"\t");
    require(stage.secret->isFirstResponder(), "Tab does not move on");
}

void composes() {
    Stage stage;
    auto &field = *stage.field;
    field.setText("caf");
    require([stage.client selectedRange].location == 3 && ![stage.client hasMarkedText], "The caret");
    [stage.client setMarkedText:@"´" selectedRange:NSMakeRange(1, 0) replacementRange:nowhere];
    require(
        field.text() == "caf´" && NSEqualRanges([stage.client markedRange], NSMakeRange(3, 1)), "The accent"
    );
    [stage.client insertText:@"é" replacementRange:nowhere];
    require(field.text() == "café" && ![stage.client hasMarkedText], "The accented letter: " + field.text());
    // The letter of a held key gives way to the one that was chosen.
    [stage.client insertText:@"è" replacementRange:NSMakeRange(3, 1)];
    require(
        field.text() == "cafè" && field.selectedTextRange() == morphglass::TextRange{4, 0}, "The held letter"
    );
    require(
        [[stage.client attributedSubstringForProposedRange:NSMakeRange(2, 9)
                                               actualRange:nil].string isEqualToString:@"fè"],
        "The text around the caret"
    );
    const NSRect there = [stage.client firstRectForCharacterRange:NSMakeRange(0, 4) actualRange:nil];
    const NSRect content = [stage.window contentRectForFrameRect:stage.window.frame];
    require(
        std::abs(NSMidY(there) - (NSMaxY(content) - 37)) < 3 && NSMinX(there) > NSMinX(content) + 19 &&
            there.size.width > 10,
        "The place of the text on the screen"
    );
    require(
        [stage.client characterIndexForPoint:NSMakePoint(NSMaxX(there) + 1, NSMidY(there))] == 4,
        "The text at a point of the screen"
    );
    // A composition that the field ends is not gone on with.
    [stage.client setMarkedText:@"に" selectedRange:NSMakeRange(1, 0) replacementRange:nowhere];
    field.setText("");
    stage.wait();
    require(![stage.client hasMarkedText] && field.text().empty(), "The composition goes on");
}

void pastes() {
    NSString *before = [NSPasteboard.generalPasteboard stringForType:NSPasteboardTypeString];
    Stage stage;
    auto &field = *stage.field;
    NSMenuItem *copy = [[NSMenuItem alloc] initWithTitle:@"Copy" action:@selector(copy:) keyEquivalent:@"c"];
    const auto isOffered = [&](NSMenuItem *item) {
        return static_cast<bool>([static_cast<id<NSUserInterfaceValidations>>(stage.host)
            validateUserInterfaceItem:item]);
    };
    require(!isOffered(copy), "It offers to copy nothing");
    field.setText("words");
    [NSApp sendAction:@selector(selectAll:) to:stage.host from:nil];
    require(isOffered(copy), "It does not offer to copy");
    [NSApp sendAction:@selector(copy:) to:stage.host from:nil];
    require(
        [[NSPasteboard.generalPasteboard stringForType:NSPasteboardTypeString] isEqualToString:@"words"],
        "The system has not what was copied"
    );
    [NSPasteboard.generalPasteboard clearContents];
    require(!morphglass::Pasteboard::general().hasString(), "It offers to paste nothing");
    [NSPasteboard.generalPasteboard setString:@"de afuera ñ" forType:NSPasteboardTypeString];
    stage.key(9, @"v", NSEventModifierFlagCommand);
    require(
        field.text() == "de afuera ñ", "It does not paste what another application copied: " + field.text()
    );
    [NSApp sendAction:@selector(undo:) to:stage.host from:nil];
    require(field.text() == "words", "It is not undone: " + field.text());
    [NSPasteboard.generalPasteboard clearContents];
    if (before) {
        [NSPasteboard.generalPasteboard setString:before forType:NSPasteboardTypeString];
    }
}

void keepsASecret() {
    Stage stage;
    stage.secret->becomeFirstResponder();
    stage.wait();
    stage.key(4, @"h");
    require(stage.secret->text() == "h", "A secret does not take keys");
    require(
        [[stage.client attributedSubstringForProposedRange:NSMakeRange(0, 1)
                                               actualRange:nil].string isEqualToString:@"\u2022"],
        "A secret is told to the system"
    );
    const bool isActive = NSApp.active && stage.window.isKeyWindow;
    require(
        !isActive || stage.host.inputContext.allowedInputSourceLocales.count == 1,
        "Any input method reads a secret"
    );
    stage.field->becomeFirstResponder();
    stage.wait();
    require(!stage.host.inputContext.allowedInputSourceLocales, "It stays a secret");
    std::cout << (isActive ? "" : "The window is not active: secure input was not tried\n");
}
} // namespace

int main() {
    @autoreleasepool {
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
        [NSApp finishLaunching];
        [NSApp activateIgnoringOtherApps:YES];
        try {
            typesAndMoves();
            composes();
            pastes();
            keepsASecret();
        } catch (const std::exception &error) {
            std::cerr << error.what() << '\n';
            return 1;
        }
    }
    std::cout << "The Mac's text input types\n";
}
