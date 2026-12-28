//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#import <AppKit/AppKit.h>
#include "Morphglass/Application/WindowScene.h"
#include <memory>

NS_ASSUME_NONNULL_BEGIN

// What the Mac's text input types into while a responder of Morphglass takes text: input methods, accents
// that wait for their letter or show over a held key, dictation, and the characters' window.
@interface MorphglassTextInputClient : NSObject <NSTextInputClient>
@property(nonatomic, readonly) NSTextInputContext *context;

- (instancetype)initWithView:(NSView *)view scene:(std::shared_ptr<morphglass::WindowScene>)scene;

- (instancetype)init NS_UNAVAILABLE;

// Whether the system made something of the key. If not, it is a key as any other.
- (BOOL)takesKey:(NSEvent *)event;

// Follows the focus and the caret. The host calls it after each update, and when the window stops being the
// one that takes keys.
- (void)update;
@end

NS_ASSUME_NONNULL_END
