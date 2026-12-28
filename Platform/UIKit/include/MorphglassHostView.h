//
//  Created by ktiays on 2026/9/22.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#import <UIKit/UIKit.h>
#import <Metal/Metal.h>
#include "Morphglass/Events/EventDispatcher.h"
#include "Morphglass/Application/WindowScene.h"
#include "Morphglass/Controllers/ViewController.h"
#include <memory>

NS_ASSUME_NONNULL_BEGIN

// Objective-C++ bridge only. Morphglass views and gesture behavior remain C++.
@interface MorphglassHostView : UIView
- (instancetype)init NS_UNAVAILABLE;

- (instancetype)initWithFrame:(CGRect)frame NS_UNAVAILABLE;

- (instancetype)initWithCoder:(NSCoder *)coder NS_UNAVAILABLE;

- (instancetype)initWithFrame:(CGRect)frame rootView:(std::shared_ptr<morphglass::View>)root;

/// Makes the controller the content window's root view controller, as UIWindow's
/// rootViewController: the window sizes its view and forwards appearance. The controller's view
/// is the root view.
- (instancetype)initWithFrame:(CGRect)frame
           rootViewController:(std::shared_ptr<morphglass::ViewController>)controller;

/// The Metal device the host renders with. Encoders of encoded contents (`morphglass::EncodedContentView`)
/// are registered on it with `lightmorph::metal::registerContentEncoder`, their pipelines and textures made
/// on it first. Nil when the host could not create a renderer.
@property(nonatomic, readonly, nullable) id<MTLDevice> device;

- (std::shared_ptr<morphglass::View>)rootView;

- (std::shared_ptr<morphglass::WindowScene>)windowScene;

- (std::shared_ptr<morphglass::Window>)contentWindow;

- (std::shared_ptr<morphglass::EventDispatcher>)eventDispatcher;

- (void)renderIfNeeded;

- (void)cancelInput;
@property(nonatomic, readonly) NSUInteger presentedFrameCount;
#if !TARGET_OS_TV
/// The status bar style the Morphglass controllers want. The view's controller returns it from
/// preferredStatusBarStyle; the host asks it to update when a Morphglass controller does.
@property(nonatomic, readonly) UIStatusBarStyle preferredStatusBarStyle;
#endif
/// Whether the Morphglass controllers prefer the home indicator auto-hidden. The view's controller returns it
/// from prefersHomeIndicatorAutoHidden; the host asks it to update when a Morphglass controller does.
@property(nonatomic, readonly) BOOL prefersHomeIndicatorAutoHidden;
/// Whether active pointers are cancelled when the native window scene deactivates. Default YES.
/// Moving between windows always cancels active contacts.
@property(nonatomic, assign) BOOL cancelsInputOnDeactivation;
/// Morphglass design (UIKit's pointer is drawn out of process): whether Morphglass draws the pointer. While
/// on, a pointer interaction of the view hides the system pointer (`UIPointerStyle.hiddenPointerStyle`,
/// iOS 13.4) and the scene's windows show the drawn pointer (`WindowScene::setDrawsPointer`). Default NO: the
/// system draws the real pointer over the view and Morphglass's in-process pointer effects still run. The
/// scene's drawn pointer request (`WindowScene::setPrefersDrawnPointer`) sets it.
@property(nonatomic, assign) BOOL drawsPointer;
/// Whether Morphglass's content asks for the pointer to be locked (`WindowScene::setPrefersPointerLocked`).
/// The view's controller returns it from prefersPointerLocked.
@property(nonatomic, readonly) BOOL prefersPointerLocked;
/// Called when prefersPointerLocked changes; the view's controller calls
/// setNeedsUpdateOfPrefersPointerLocked. The scene's lock state (UIPointerLockState, iOS 14) reaches the
/// Morphglass scene with `WindowScene::setPointerLocked`.
@property(nonatomic, copy, nullable) void (^pointerLockPreferenceDidChange)(void);
@end

NS_ASSUME_NONNULL_END
