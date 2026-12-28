//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#import <UIKit/UIKit.h>

// A finger on the screen, for what only a touch does: opening menus, lifting rows, dragging a thumb. It uses
// UIKit's private setters, so it is for the recorder only.
NS_SWIFT_UI_ACTOR
@interface SyntheticTouch : NSObject
- (instancetype)initAtPoint:(CGPoint)point inWindow:(UIWindow *)window NS_SWIFT_NAME(init(at:in:));
- (void)moveToPoint:(CGPoint)point NS_SWIFT_NAME(move(to:));
// Keeps the finger where it is.
- (void)stay;
- (void)lift;
@end

// What a person asks the system for in its settings, which the simulator has no command for.
@interface SyntheticSetting : NSObject
// "motion", "fades" (instead of what slides), "transparency" or "contrast".
+ (void)enable:(NSString *)name;
@end

// A key of a hardware keyboard, by its usage in the HID tables (0x04 is A).
NS_SWIFT_UI_ACTOR
@interface SyntheticKey : NSObject
+ (void)send:(NSInteger)usage down:(BOOL)down NS_SWIFT_NAME(send(_:down:));
// A hardware keyboard hides the screen's, and the simulator remembers it after the application ends.
+ (void)setAttached:(BOOL)attached;
@end
