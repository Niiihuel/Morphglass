//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#import "MorphglassHostView.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/Slider/Slider.h"
#include "Morphglass/Views/Switch/Switch.h"
#include "Morphglass/Views/TextField/TextField.h"
#include <cmath>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

using namespace morphglass;

namespace {
void require(bool condition, const std::string &message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

// By its name, or by its text.
NSAccessibilityElement *find(id parent, NSString *name) {
    for (NSAccessibilityElement *child in [parent accessibilityChildren]) {
        const id value = child.accessibilityValue;
        if ([child.accessibilityLabel isEqualToString:name] ||
            ([value isKindOfClass:NSString.class] && [value isEqualToString:name])) {
            return child;
        }
        if (NSAccessibilityElement *result = find(child, name)) {
            return result;
        }
    }
    return nil;
}

bool allows(NSAccessibilityElement *element, SEL selector) {
    return [element isAccessibilitySelectorAllowed:selector];
}

template <typename T> std::shared_ptr<T> place(const std::shared_ptr<View> &root, double y) {
    auto view = std::make_shared<T>();
    root->addSubview(view);
    view->setFrame({20, y, 200, 40});
    return view;
}

void run() {
    auto root = std::make_shared<View>();
    place<Label>(root, 20)->setText("Title");
    auto button = place<Button>(root, 70);
    button->setTitle("Play");
    int presses = 0;
    button->setAction([&](const auto &) { ++presses; });
    int deletions = 0;
    button->setAccessibilityCustomActions(std::vector<AccessibilityCustomAction>{{"Delete", [&] {
                                                                                      ++deletions;
                                                                                  }}});
    auto toggle = place<Switch>(root, 120);
    toggle->setAccessibilityLabel("Wi-Fi");
    auto slider = place<Slider>(root, 170);
    slider->setAccessibilityLabel("Volume");
    slider->setValue(0.5F);
    auto field = place<TextField>(root, 220);
    field->setPlaceholder("Name");
    field->setText("Ana 😀");

    const NSRect frame = NSMakeRect(0, 0, 400, 400);
    NSWindow *window = [[NSWindow alloc] initWithContentRect:frame
                                                   styleMask:NSWindowStyleMaskTitled
                                                     backing:NSBackingStoreBuffered
                                                       defer:NO];
    window.releasedWhenClosed = NO;
    MorphglassHostView *host = [[MorphglassHostView alloc] initWithFrame:frame rootView:root];
    require(host != nil, "There is a Metal device");
    window.contentView = host;
    [host renderIfNeeded];

    NSAccessibilityElement *title = find(host, @"Title");
    require(title && [title.accessibilityRole isEqual:NSAccessibilityStaticTextRole], "A label is text");

    NSAccessibilityElement *play = find(host, @"Play");
    require(
        play && [play.accessibilityRole isEqual:NSAccessibilityButtonRole], "A button takes its title's name"
    );
    require(allows(play, @selector(accessibilityPerformPress)), "A button can be pressed");
    require(!allows(title, @selector(accessibilityPerformPress)), "A text cannot");
    require([play accessibilityPerformPress] && presses == 1, "A reader presses a button");
    NSAccessibilityCustomAction *deletion = play.accessibilityCustomActions.firstObject;
    require([deletion.name isEqualToString:@"Delete"], "A reader lists the actions of a view");
    require(deletion.handler() && deletions == 1, "A reader does an action of a view");
    require(find(play, @"Delete") == nil, "An action is not an element too");

    NSAccessibilityElement *wifi = find(host, @"Wi-Fi");
    require([wifi.accessibilitySubrole isEqual:NSAccessibilitySwitchSubrole], "A switch is one");
    require([wifi.accessibilityValue isEqual:@0], "A switch tells that it is off");
    require([wifi accessibilityPerformPress] && toggle->isOn(), "A reader turns a switch on");
    require([wifi.accessibilityValue isEqual:@1], "The new value is there right away");
    require(find(host, @"Wi-Fi") == wifi, "The element stays the same while its view does");

    NSAccessibilityElement *volume = find(host, @"Volume");
    require([volume.accessibilityValueDescription isEqualToString:@"50%"], "A slider tells its percentage");
    require(
        [volume accessibilityPerformIncrement] && std::abs(slider->value() - 0.55F) < 1e-4F, "It goes up"
    );
    volume.accessibilityValue = @0.25;
    require(std::abs(slider->value() - 0.25F) < 1e-4F, "A reader sets a slider");

    NSAccessibilityElement *name = find(host, @"Name");
    require([name.accessibilityValue isEqualToString:@"Ana 😀"], "A field tells its text");
    require(name.accessibilityNumberOfCharacters == 6, "Its characters are those of NSString");
    name.accessibilitySelectedTextRange = NSMakeRange(4, 2);
    require(field->selectedTextRange() == morphglass::TextRange{4, 2}, "A reader selects text");
    require([name.accessibilitySelectedText isEqualToString:@"😀"], "It reads what is selected");
    require(allows(name, @selector(setAccessibilityValue:)), "A field takes another text");
    require(!allows(title, @selector(setAccessibilityValue:)), "A label does not");
    name.accessibilityValue = @"Eva";
    require(field->text() == "Eva", "A reader writes the text of a field");
    name.accessibilityFocused = YES;
    require(
        field->isFirstResponder() && host.accessibilityFocusedUIElement == name, "A reader moves the focus"
    );
    require(name.accessibilityFocused, "The field knows that it has it");

    const NSRect place = wifi.accessibilityFrame;
    const NSPoint center = NSMakePoint(NSMidX(place), NSMidY(place));
    require([host accessibilityHitTest:center] == wifi, "What is under a point of the screen is found");
    require(NSPointInRect(center, window.frame), "The frames are those of the screen");
    require(wifi.accessibilityWindow == window, "An element knows its window");

    slider->setEnabled(false);
    toggle->removeFromSuperview();
    require([play accessibilityPerformPress], "The button is still there");
    require(!volume.accessibilityEnabled, "A control that is not enabled tells it");
    require(!allows(volume, @selector(accessibilityPerformIncrement)), "And cannot be moved");
    require(find(host, @"Wi-Fi") == nil, "What is gone is not an element any more");
    require(![wifi accessibilityPerformPress] && !wifi.accessibilityElement, "Its element does nothing");
    window.contentView = nil;
}
} // namespace

int main() {
    @autoreleasepool {
        [NSApplication sharedApplication];
        try {
            run();
        } catch (const std::exception &error) {
            std::cerr << "FAILED: " << error.what() << '\n';
            return 1;
        }
    }
    return 0;
}
