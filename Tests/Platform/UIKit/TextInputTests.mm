//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

// An application for the simulator that types through the system's text input, with the keyboard up.
// script/ios/test.sh builds it and runs it.

#import <UIKit/UIKit.h>
#import "Platform/UIKit/include/MorphglassHostView.h"
#import "script/reference/Touches.h"
#include "Morphglass/Application/Pasteboard.h"
#include "Morphglass/Controllers/ViewController.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include "Morphglass/Views/SearchTextField/SearchTextField.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

using morphglass::TextField;
using morphglass::TextRange;

namespace {
int failures = 0;

void check(bool condition, const std::string &message) {
    std::cout << (condition ? "ok      " : "FAILED  ") << message << std::endl;
    failures += condition ? 0 : 1;
}

void wait(double seconds) {
    [NSRunLoop.mainRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:seconds]];
}

struct Trial {
    std::shared_ptr<morphglass::ViewController> controller = std::make_shared<morphglass::ViewController>();
    std::shared_ptr<morphglass::ScrollView> page = std::make_shared<morphglass::ScrollView>();
    std::shared_ptr<TextField> field = std::make_shared<TextField>();
    std::shared_ptr<TextField> low = std::make_shared<TextField>();
    std::shared_ptr<morphglass::SearchTextField> search = std::make_shared<morphglass::SearchTextField>();
    MorphglassHostView *host;
    UIView<UITextInput> *input;

    explicit Trial(UIWindow *window) {
        const CGRect screen = window.bounds;
        host = [[MorphglassHostView alloc] initWithFrame:screen rootViewController:controller];
        UIViewController *owner = [UIViewController new];
        owner.view = host;
        window.rootViewController = owner;
        [window makeKeyAndVisible];
        controller->view()->setBackgroundColor(morphglass::Color::systemBackground());
        page->setFrame({0, 0, screen.size.width, screen.size.height});
        page->setContentSize({screen.size.width, screen.size.height});
        controller->view()->addSubview(page);
        const double width = screen.size.width - 32;
        const auto place = [&](const std::shared_ptr<TextField> &text, double y) {
            text->setFrame({16, y, width, 40});
            page->addSubview(text);
        };
        for (const auto &text : {field, low}) {
            text->setBorderStyle(morphglass::TextFieldBorderStyle::RoundedRect);
        }
        place(field, 60);
        place(search, 120);
        place(low, screen.size.height - 200);
        for (UIView *view in host.subviews) {
            if ([view conformsToProtocol:@protocol(UITextInput)]) {
                input = static_cast<UIView<UITextInput> *>(view);
            }
        }
        wait(0.5);
    }

    double bottom() const {
        return host.windowScene->safeAreaInsets().bottom;
    }

    void opensAndCloses() {
        const double rest = bottom();
        check(!input.isFirstResponder && rest < 50, "At rest there is no keyboard");
        field->becomeFirstResponder();
        // The page follows the keyboard on its way.
        std::vector<double> heights;
        for (int frame = 0; frame < 24; ++frame) {
            wait(1 / 60.);
            heights.push_back(page->bounds().size.height);
        }
        wait(1);
        check(input.isFirstResponder, "A field opens the keyboard");
        check(bottom() > 200, "The keyboard is part of the safe area: " + std::to_string(bottom()));
        field->resignFirstResponder();
        wait(1);
        check(!input.isFirstResponder && bottom() == rest, "Leaving the field closes it");
        low->becomeFirstResponder();
        wait(1.2);
        const auto caret = low->caretRect();
        const double top = host.bounds.size.height - bottom();
        check(caret.origin.y + caret.size.height < top, "The page scrolls to a field under the keyboard");
        [input resignFirstResponder];
        wait(1);
        check(!low->isFirstResponder() && bottom() == rest, "Closing the keyboard ends editing");
    }

    void types() {
        field->setText("");
        field->becomeFirstResponder();
        wait(1);
        check(!input.hasText, "Nothing yet");
        [input insertText:@"Hola "];
        [input insertText:@"munso"];
        check(field->text() == "Hola munso", "It types: " + field->text());
        UITextRange *word = [input.tokenizer rangeEnclosingPosition:input.selectedTextRange.end
                                                    withGranularity:UITextGranularityWord
                                                        inDirection:UITextStorageDirectionBackward];
        check(word && [[input textInRange:word] isEqualToString:@"munso"], "The system reads the word");
        if (word) {
            [input replaceRange:word withText:@"mundo"];
        }
        check(field->text() == "Hola mundo", "It corrects: " + field->text());
        [input setMarkedText:@"に" selectedRange:NSMakeRange(1, 0)];
        check(field->hasMarkedText() && input.markedTextRange, "It composes");
        [input insertText:@"日"];
        check(
            field->text() == "Hola mundo日" && !input.markedTextRange, "It ends composing: " + field->text()
        );
        [input deleteBackward];
        check(field->text() == "Hola mundo", "It erases: " + field->text());
        int returned = 0;
        field->addAction([&](const auto &) { ++returned; }, morphglass::ControlEvent::EditingDidEndOnExit);
        [input insertText:@"\n"];
        check(returned == 1 && field->text() == "Hola mundo", "Return is the field's");
        [input beginFloatingCursorAtPoint:CGPointZero];
        [input updateFloatingCursorAtPoint:CGPointMake(-1000, 0)];
        [input endFloatingCursor];
        check(field->selectedTextRange() == TextRange{0, 0}, "The space bar moves the caret");
        const CGRect caret = [input caretRectForPosition:input.selectedTextRange.start];
        check(std::abs(CGRectGetMidY(caret) - 80) < 3, "The system knows where the caret is");
        search->becomeFirstResponder();
        wait(1);
        check(input.isFirstResponder && input.returnKeyType == UIReturnKeySearch, "A search has its own key");
    }

    void pastes() {
        field->becomeFirstResponder();
        field->setText("palabras");
        wait(0.3);
        [input selectAll:nil];
        [input copy:nil];
        check(
            [UIPasteboard.generalPasteboard.string isEqualToString:@"palabras"],
            "The system has what was copied"
        );
        UIPasteboard.generalPasteboard.string = @"ñandú";
        check([input canPerformAction:@selector(paste:) withSender:nil], "It offers to paste");
        [input paste:nil];
        wait(1);
        check(field->text() == "ñandú", "It pastes: " + field->text());
        UIPasteboard.generalPasteboard.items = @[];
        check(
            ![input canPerformAction:@selector(paste:) withSender:nil], "It does not offer to paste nothing"
        );
    }

    void takesHardwareKeys() {
        enum {
            a = 0x04,
            c = 0x06,
            v = 0x19,
            z = 0x1D,
            erase = 0x2A,
            left = 0x50,
            shift = 0xE1,
            option,
            command
        };

        const auto press = [&](const std::vector<int> &keys, double held = 0.05) {
            for (const int key : keys) {
                [SyntheticKey send:key down:YES];
            }
            wait(held);
            for (auto key = keys.rbegin(); key != keys.rend(); ++key) {
                [SyntheticKey send:*key down:NO];
            }
            wait(0.3);
        };
        field->becomeFirstResponder();
        field->setText("uno dos");
        wait(0.5);
        press({a});
        check(field->text() == "uno dosa", "A key types: " + field->text());
        press({left});
        check(field->selectedTextRange() == TextRange{7, 0}, "An arrow moves the caret");
        press({shift, left});
        check(field->selectedTextRange() == TextRange{6, 1}, "Shift selects");
        press({option, left});
        check(field->selectedTextRange() == TextRange{4, 0}, "Option moves by words");
        press({command, a});
        check(field->selectedTextRange() == TextRange{0, 8}, "Command-A selects everything");
        press({command, c});
        check([UIPasteboard.generalPasteboard.string isEqualToString:@"uno dosa"], "Command-C copies");
        field->setSelectedTextRange({8, 0});
        wait(0.2);
        press({command, v});
        wait(0.5);
        check(field->text() == "uno dosauno dosa", "Command-V pastes, once: " + field->text());
        press({command, z});
        check(field->text() == "uno dosa", "Command-Z undoes, once: " + field->text());
        field->setSelectedTextRange({8, 0});
        wait(0.2);
        press({erase}, 1.2);
        check(field->text().size() < 6, "A held key repeats: " + field->text());
        field->resignFirstResponder();
        wait(0.5);
        check(host.isFirstResponder, "The keys go on with the host");
    }
};
} // namespace

@interface TrialScene : UIResponder <UIWindowSceneDelegate>
@property(nonatomic, strong) UIWindow *window;
@end

@implementation TrialScene

- (void)scene:(UIScene *)scene
    willConnectToSession:(UISceneSession *)session
                 options:(UISceneConnectionOptions *)options {
    self.window = [[UIWindow alloc] initWithWindowScene:static_cast<UIWindowScene *>(scene)];
    self.window.rootViewController = [UIViewController new];
    [self.window makeKeyAndVisible];
    [SyntheticKey setAttached:NO];
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC), dispatch_get_main_queue(), ^{
      // From a timer, whose nested run loop takes the main queue's work too.
      [NSTimer scheduledTimerWithTimeInterval:0
                                      repeats:NO
                                        block:^(NSTimer *) {
                                          Trial trial(self.window);
                                          trial.opensAndCloses();
                                          trial.types();
                                          trial.pastes();
                                          trial.takesHardwareKeys();
                                          std::cout << (failures ? "failed" : "passed") << std::endl;
                                          exit(failures ? 1 : 0);
                                        }];
    });
}

@end

@interface TrialApplication : UIResponder <UIApplicationDelegate>
@end

@implementation TrialApplication

- (UISceneConfiguration *)application:(UIApplication *)application
    configurationForConnectingSceneSession:(UISceneSession *)session
                                   options:(UISceneConnectionOptions *)options {
    UISceneConfiguration *configuration = [[UISceneConfiguration alloc] initWithName:nil
                                                                         sessionRole:session.role];
    configuration.delegateClass = TrialScene.class;
    return configuration;
}

@end

int main(int argc, char *argv[]) {
    @autoreleasepool {
        if (const char *log = getenv("MORPHGLASS_TEST_LOG")) {
            freopen(log, "a", stdout);
            freopen(log, "a", stderr);
        }
        return UIApplicationMain(argc, argv, nil, NSStringFromClass(TrialApplication.class));
    }
}
