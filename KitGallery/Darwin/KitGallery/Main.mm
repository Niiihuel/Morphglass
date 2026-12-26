//
//  Created by ktiays on 2026/9/22.
//  Copyright (c) 2026 ktiays. All rights reserved.
//
#import <AppKit/AppKit.h>
#include "KitGallery/Darwin/KitGallery/Gallery/GalleryScene.h"
#import "Platform/AppKit/include/MorphglassHostView.h"

@interface GalleryAppDelegate : NSObject <NSApplicationDelegate>
@end

@implementation GalleryAppDelegate {
    NSWindow *window_;
}

- (void)applicationDidFinishLaunching:(NSNotification *)notification {
    auto menu = [[NSMenu alloc] init];
    auto appItem = [[NSMenuItem alloc] init];
    auto appMenu = [[NSMenu alloc] initWithTitle:@"Morphglass Gallery"];
    [appMenu addItemWithTitle:@"Quit Morphglass Gallery" action:@selector(terminate:) keyEquivalent:@"q"];
    appItem.submenu = appMenu;
    [menu addItem:appItem];
    NSApp.mainMenu = menu;
    window_ =
        [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 920, 620)
                                    styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
                                              NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable
                                      backing:NSBackingStoreBuffered
                                        defer:NO];
    window_.title = @"Morphglass Gallery";
    window_.contentMinSize = NSMakeSize(920, 620);
    window_.releasedWhenClosed = NO;
    auto scene = GalleryScene::create();
    if ([NSProcessInfo.processInfo.arguments containsObject:@"--navigation"]) {
        scene->selectComponent(10);
    }
    auto host = [[MorphglassHostView alloc] initWithFrame:NSMakeRect(0, 0, 920, 620) rootView:scene];
    window_.contentView = host;
    [window_ center];
    [window_ makeKeyAndOrderFront:nil];
    [NSApp activateIgnoringOtherApps:YES];
}

- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)sender {
    return YES;
}

- (BOOL)applicationShouldHandleReopen:(NSApplication *)sender hasVisibleWindows:(BOOL)visible {
    [window_ deminiaturize:nil];
    [window_ makeKeyAndOrderFront:nil];
    return YES;
}

@end

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
        __attribute__((objc_precise_lifetime)) GalleryAppDelegate *delegate =
            [[GalleryAppDelegate alloc] init];
        NSApp.delegate = delegate;
        [NSApp run];
    }
    return 0;
}
