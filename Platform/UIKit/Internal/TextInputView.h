//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#import <UIKit/UIKit.h>
#include "Morphglass/Application/WindowScene.h"
#include <memory>

NS_ASSUME_NONNULL_BEGIN

// What the system's keyboard types into: the first responder of the host while one of Morphglass takes text.
// It covers the host, whose coordinates it answers in, and draws nothing.
#if TARGET_OS_TV
@interface MorphglassTextInputView : UIView <UITextFieldDelegate>
#else
@interface MorphglassTextInputView : UIView <UITextInput>
#endif
// `changed` is called when the system did something to the text.
- (instancetype)initWithScene:(std::shared_ptr<morphglass::WindowScene>)scene
                      changed:(dispatch_block_t)changed;

- (instancetype)initWithFrame:(CGRect)frame NS_UNAVAILABLE;

- (instancetype)initWithCoder:(NSCoder *)coder NS_UNAVAILABLE;

// Opens and closes the keyboard as the focus comes and goes, and tells it what it did not type itself. The
// host calls it after each update.
- (void)update;
@end

NS_ASSUME_NONNULL_END
