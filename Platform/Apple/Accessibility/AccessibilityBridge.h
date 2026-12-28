//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Source/Accessibility/AccessibilityTree.h"
#include <TargetConditionals.h>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#if TARGET_OS_OSX
#import <AppKit/AppKit.h>
#else
#import <UIKit/UIKit.h>
#endif

namespace morphglass::detail {
class AccessibilityBridge;
#if TARGET_OS_OSX
using HostView = NSView;
#else
using HostView = UIView;
#endif
} // namespace morphglass::detail

NS_ASSUME_NONNULL_BEGIN

// Answers the system for a node, in the way of each platform.
#if TARGET_OS_OSX
@interface MorphglassAccessibilityElement : NSAccessibilityElement {
#else
@interface MorphglassAccessibilityElement : UIAccessibilityElement {
#endif
    @public
    // Null once the node is gone, as the system may keep the element.
    morphglass::detail::AccessibilityBridge *_Nullable _bridge;
    morphglass::detail::AccessibilityNode _node;
}

@end

namespace morphglass::detail {
using AccessibilityElements = NSArray<MorphglassAccessibilityElement *>;

// Between a tree and the next.
struct AccessibilityChanges {
    NSMutableArray<MorphglassAccessibilityElement *> *added = [NSMutableArray array];
    NSMutableArray<MorphglassAccessibilityElement *> *removed = [NSMutableArray array];
    NSMutableArray<MorphglassAccessibilityElement *> *labels = [NSMutableArray array];
    NSMutableArray<MorphglassAccessibilityElement *> *values = [NSMutableArray array];
    NSMutableArray<MorphglassAccessibilityElement *> *selections = [NSMutableArray array];
    bool moved = false;
    // Whether a dialog or a menu came or went.
    bool screen = false;
    // Null while it is the same.
    MorphglassAccessibilityElement *_Nullable focused = nil;
};

// Tells the assistive applications of a system what the scene of a view has, and does what they ask for. It
// costs nothing until one asks. All of it runs on the main thread.
class AccessibilityBridge : public std::enable_shared_from_this<AccessibilityBridge> {
    public:
    // `view` owns it.
    AccessibilityBridge(HostView *view, std::shared_ptr<WindowScene> scene);

    ~AccessibilityBridge();

    AccessibilityBridge(const AccessibilityBridge &) = delete;
    AccessibilityBridge &operator=(const AccessibilityBridge &) = delete;

    HostView *_Nullable view() const {
        return view_;
    }

    // Those that are directly in the view.
    AccessibilityElements *elements();

    AccessibilityElements *elementsIn(const AccessibilityNode &node) const;

    // What an element does besides its activation.
    AccessibilityElements *actionsOf(const AccessibilityNode &node) const;

    // Null for one that is directly in the view.
    MorphglassAccessibilityElement *_Nullable parentOf(const AccessibilityNode &node) const;

    MorphglassAccessibilityElement *_Nullable focusedElement();

    // The innermost one, in the scene.
    MorphglassAccessibilityElement *_Nullable elementAt(lightmorph::Point point);

    // Has the node of an element do something, and takes in what came of it. Whether it still had one.
    static bool perform(
        MorphglassAccessibilityElement *element, const std::function<void(const AccessibilityNode &)> &action
    );

    // Has the reader say it.
    void announce(const std::string &announcement) const;

    // After each layout.
    void update();

    private:
    void rebuild();

    void append(const AccessibilityNode &node, NSMutableArray *result) const;

    __weak HostView *view_;
    std::shared_ptr<WindowScene> scene_;
    // The one the system knows. Without it, nothing has asked yet.
    std::optional<AccessibilityTree> tree_;
    // By the identifiers of their nodes: a reader stays at an element while it is the same object.
    NSMutableDictionary<NSNumber *, MorphglassAccessibilityElement *> *elements_ =
        [NSMutableDictionary dictionary];
    double nextTime_ = 0;
    bool pending_ = false;
};

// Null for an empty one.
NSString *_Nullable textOrNil(const std::string &text);

// Each platform's.
void postAccessibilityChanges(HostView *view, const AccessibilityChanges &changes);

void postAccessibilityAnnouncement(HostView *view, NSString *announcement);
} // namespace morphglass::detail

NS_ASSUME_NONNULL_END
