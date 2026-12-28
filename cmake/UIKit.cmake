# Created by ktiays on 2026/9/22.
# Copyright (c) 2026 ktiays. All rights reserved.

if(CMAKE_OSX_SYSROOT MATCHES "[Ss]imulator" OR CMAKE_OSX_SYSROOT STREQUAL "iphonesimulator")
    set(MORPHGLASS_METAL_SDK iphonesimulator)
    set(MORPHGLASS_METAL_TARGET_FLAGS -target air64-apple-ios15.0-simulator)
else()
    set(MORPHGLASS_METAL_SDK iphoneos)
    set(MORPHGLASS_METAL_TARGET_FLAGS -target air64-apple-ios15.0)
endif()
include(cmake/AppleMetal.cmake)
add_library(
    MorphglassUIKit
    Platform/UIKit/MorphglassHostView.mm
    Platform/UIKit/Internal/TextInputView.mm
    Platform/UIKit/Internal/SystemFilePicker.mm
    Platform/UIKit/Internal/AccessibilityElement.mm
    Platform/UIKit/Internal/UIKitFeedbackPerformer.mm
    Platform/Apple/Accessibility/AccessibilityBridge.mm
    Platform/Apple/Media/AVFoundationPlayer.mm
    Platform/Apple/Presentation/DrawableProvider.mm
)
add_library(Morphglass::UIKit ALIAS MorphglassUIKit)
target_include_directories(MorphglassUIKit PUBLIC Platform/UIKit/include PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" Platform/AppKit)
target_compile_options(MorphglassUIKit PRIVATE -fobjc-arc)
target_link_libraries(MorphglassUIKit PUBLIC Morphglass::Morphglass PRIVATE MorphglassLightmorphMetal "-framework UIKit" "-framework AVFoundation" "-framework CoreMedia" "-framework CoreVideo" "-framework IOSurface" "-framework PhotosUI" "-framework UniformTypeIdentifiers")

include(cmake/Gallery.cmake)
