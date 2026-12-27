//
//  Created by ktiays on 2026/9/22.
//  Copyright (c) 2026 ktiays. All rights reserved.
//
#import <AppKit/AppKit.h>
#include "KitGallery/Darwin/KitGallery/Components/Player/PlayerDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/GalleryScene.h"
#include "KitGallery/Darwin/KitGalleryIOS/Gallery/GalleryListViewController.h"
#import "Platform/AppKit/include/MorphglassHostView.h"

namespace {
// `-component <name>`: the page to open instead of the overview.
std::optional<size_t> launchComponent() {
    const auto name = [NSUserDefaults.standardUserDefaults stringForKey:@"component"];
    for (size_t component = 0; name && component < galleryComponentCount(); ++component) {
        if (galleryComponentName(component) == name.UTF8String) {
            return component;
        }
    }
    return std::nullopt;
}
} // namespace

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
    const auto frame = NSMakeRect(0, 0, 1000, 720);
    window_ =
        [[NSWindow alloc] initWithContentRect:frame
                                    styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
                                              NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable
                                      backing:NSBackingStoreBuffered
                                        defer:NO];
    window_.title = @"Morphglass Gallery";
    window_.contentMinSize = NSMakeSize(360, 480);
    window_.releasedWhenClosed = NO;
    setPlayerDemoMedia([] {
        NSString *video = [NSBundle.mainBundle pathForResource:@"landscapes" ofType:@"mp4"];
        return morphglass::MediaPlayer::open(video.UTF8String ?: "");
    });
    const auto gallery = makeGallerySplitViewController(launchComponent());
    // The bar buttons would touch the title bar.
    gallery->setAdditionalSafeAreaInsets({10, 0, 0, 0});
    window_.contentView = [[MorphglassHostView alloc] initWithFrame:frame rootViewController:gallery];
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
