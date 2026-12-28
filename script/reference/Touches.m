//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#import "Touches.h"
#import <dlfcn.h>
#import <mach/mach_time.h>

typedef struct __IOHIDEvent *HIDEvent;

@interface UITouch (Recorder)
- (void)setWindow:(UIWindow *)window;
- (void)setView:(UIView *)view;
- (void)setTapCount:(NSUInteger)count;
- (void)setTimestamp:(NSTimeInterval)timestamp;
- (void)setPhase:(UITouchPhase)phase;
- (void)setGestureView:(UIView *)view;
- (void)_setLocationInWindow:(CGPoint)location resetPrevious:(BOOL)reset;
- (void)_setIsFirstTouchForView:(BOOL)first;
- (void)_setIsTapToClick:(BOOL)tap;
- (void)_setHidEvent:(HIDEvent)event;
@end

@interface UIEvent (Recorder)
- (void)_addTouch:(UITouch *)touch forDelayedDelivery:(BOOL)delayed;
- (void)_clearTouches;
- (void)_setHIDEvent:(HIDEvent)event;
@end

@interface UIApplication (Recorder)
- (UIEvent *)_touchesEvent;
- (void)_enqueueHIDEvent:(HIDEvent)event;
@end

@interface NSObject (Recorder)
+ (id)contextWithPoint:(CGPoint)point radius:(CGFloat)radius;
- (id)_hitTestWithContext:(id)context;
@end

// The events of the hardware that UIKit reads a touch from. IOKit comes with UIKit but is not in the SDK.
static HIDEvent hidEvent(UITouch *touch) {
    typedef HIDEvent (*CreateHand)(
        CFAllocatorRef, uint64_t time, uint32_t type, uint32_t index, uint32_t identity, uint32_t mask, uint32_t buttons,
        double x, double y, double z, double pressure, double barrel, Boolean range, Boolean touch, uint32_t options
    );
    typedef HIDEvent (*CreateFinger)(
        CFAllocatorRef, uint64_t time, uint32_t index, uint32_t identity, uint32_t mask, double x, double y, double z,
        double pressure, double twist, double minorRadius, double majorRadius, double quality, double density,
        double irregularity, Boolean range, Boolean touch, uint32_t options
    );
    typedef void (*Append)(HIDEvent, HIDEvent, uint32_t options);
    typedef void (*SetInteger)(HIDEvent, uint32_t field, int value);
    const CreateHand createHand = (CreateHand)dlsym(RTLD_DEFAULT, "IOHIDEventCreateDigitizerEvent");
    const CreateFinger createFinger =
        (CreateFinger)dlsym(RTLD_DEFAULT, "IOHIDEventCreateDigitizerFingerEventWithQuality");
    const Append append = (Append)dlsym(RTLD_DEFAULT, "IOHIDEventAppendEvent");
    const SetInteger setInteger = (SetInteger)dlsym(RTLD_DEFAULT, "IOHIDEventSetIntegerValue");
    if (!createHand || !createFinger || !append || !setInteger) {
        return NULL;
    }
    enum { range = 1, touching = 2, position = 4, hand = 3, digitizer = 11 << 16, isDisplayIntegrated = digitizer + 25 };
    const uint64_t now = mach_absolute_time();
    const BOOL down = touch.phase != UITouchPhaseEnded;
    const CGPoint point = [touch locationInView:nil];
    HIDEvent result = createHand(NULL, now, hand, 0, 0, touching, 0, 0, 0, 0, 0, 0, false, true, 0);
    setInteger(result, isDisplayIntegrated, 1);
    HIDEvent finger = createFinger(
        NULL, now, 1, 2, touch.phase == UITouchPhaseMoved ? position : range | touching, point.x, point.y, 0, 0, 0, 5, 5,
        1, 1, 1, down, down, 0
    );
    setInteger(finger, isDisplayIntegrated, 1);
    append(result, finger, 0);
    CFRelease(finger);
    return result;
}

@implementation SyntheticTouch {
    UITouch *_touch;
}

- (instancetype)initAtPoint:(CGPoint)point inWindow:(UIWindow *)window {
    if ((self = [super init])) {
        _touch = [[UITouch alloc] init];
        // The window goes first: it resets the rest.
        [_touch setWindow:window];
        [_touch setTapCount:1];
        [_touch _setLocationInWindow:point resetPrevious:YES];
        UIView *view = [window hitTest:point withEvent:nil];
        // SwiftUI answers with a responder of its own.
        Class context = NSClassFromString(@"_UIHitTestContext");
        if ([context respondsToSelector:@selector(contextWithPoint:radius:)]) {
            for (UIView *next = view; next; next = next.superview) {
                if (![next respondsToSelector:@selector(_hitTestWithContext:)]) {
                    break;
                }
                id found = [next _hitTestWithContext:[context contextWithPoint:point radius:0]];
                if (found) {
                    view = found;
                    break;
                }
            }
        }
        [_touch setView:view];
        if ([_touch respondsToSelector:@selector(_setIsFirstTouchForView:)]) {
            [_touch _setIsFirstTouchForView:YES];
        } else if ([_touch respondsToSelector:@selector(_setIsTapToClick:)]) {
            [_touch _setIsTapToClick:YES];
        }
        if ([_touch respondsToSelector:@selector(setGestureView:)]) {
            [_touch setGestureView:view];
        }
        [self send:UITouchPhaseBegan];
    }
    return self;
}

- (void)moveToPoint:(CGPoint)point {
    [_touch _setLocationInWindow:point resetPrevious:NO];
    [self send:UITouchPhaseMoved];
}

- (void)stay {
    [self send:UITouchPhaseStationary];
}

- (void)lift {
    [self send:UITouchPhaseEnded];
}

- (void)send:(UITouchPhase)phase {
    [_touch setTimestamp:NSProcessInfo.processInfo.systemUptime];
    [_touch setPhase:phase];
    HIDEvent hardware = hidEvent(_touch);
    UIEvent *event = [UIApplication.sharedApplication _touchesEvent];
    [event _clearTouches];
    if (hardware) {
        [_touch _setHidEvent:hardware];
        [event _setHIDEvent:hardware];
        CFRelease(hardware);
    }
    [event _addTouch:_touch forDelayedDelivery:NO];
    [UIApplication.sharedApplication sendEvent:event];
}
@end

@interface UIWindow (Recorder)
- (uint32_t)_contextId;
@end

@implementation SyntheticKey

+ (void)setAttached:(BOOL)attached {
    typedef void (*SetAttached)(Boolean attached, uint8_t country);
    dlopen("/System/Library/PrivateFrameworks/GraphicsServices.framework/GraphicsServices", RTLD_LAZY);
    SetAttached set = (SetAttached)dlsym(RTLD_DEFAULT, "GSEventSetHardwareKeyboardAttached");
    if (set) {
        set(attached, 0);
    } else {
        NSLog(@"no hardware keyboard to set");
    }
}

+ (void)send:(NSInteger)usage down:(BOOL)down {
    typedef HIDEvent (*CreateKey)(
        CFAllocatorRef, uint64_t time, uint32_t page, uint32_t usage, Boolean down, uint32_t options
    );
    typedef void (*Address)(HIDEvent, uint32_t context, uint8_t, uint8_t, CFStringRef, CFTimeInterval, float);
    static CreateKey createKey;
    static Address address;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
      createKey = (CreateKey)dlsym(RTLD_DEFAULT, "IOHIDEventCreateKeyboardEvent");
      dlopen("/System/Library/PrivateFrameworks/BackBoardServices.framework/BackBoardServices", RTLD_LAZY);
      address = (Address)dlsym(RTLD_DEFAULT, "BKSHIDEventSetDigitizerInfo");
    });
    UIWindowScene *scene = (UIWindowScene *)UIApplication.sharedApplication.connectedScenes.anyObject;
    if (!createKey || !address || ![UIApplication.sharedApplication respondsToSelector:@selector(_enqueueHIDEvent:)]) {
        NSLog(@"no keys: %p %p", createKey, address);
        return;
    }
    HIDEvent event = createKey(NULL, mach_absolute_time(), 7, (uint32_t)usage, down, 0);
    address(event, scene.keyWindow._contextId, 0, 0, NULL, 0, 0);
    [UIApplication.sharedApplication _enqueueHIDEvent:event];
    CFRelease(event);
}
@end

@implementation SyntheticSetting

+ (void)enable:(NSString *)name {
    NSDictionary<NSString *, NSString *> *setters = @{
        @"motion" : @"_AXSSetReduceMotionEnabled",
        @"fades" : @"_AXSSetReduceMotionReduceSlideTransitionsEnabled",
        @"transparency" : @"_AXSSetEnhanceBackgroundContrastEnabled",
        @"contrast" : @"_AXSSetDarkenSystemColors",
    };
    dlopen("/usr/lib/libAccessibility.dylib", RTLD_LAZY);
    void (*set)(Boolean) = dlsym(RTLD_DEFAULT, setters[name].UTF8String ?: "");
    if (set) {
        set(true);
    } else {
        NSLog(@"no setting: %@", name);
    }
}
@end
