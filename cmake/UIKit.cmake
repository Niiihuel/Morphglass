# Created by ktiays on 2026/9/22.
# Copyright (c) 2026 ktiays. All rights reserved.

if(CMAKE_SYSTEM_NAME STREQUAL "tvOS")
    set(MORPHGLASS_METAL_SDK appletv)
    set(MORPHGLASS_METAL_TARGET_FLAGS -target air64-apple-tvos15.0)
else()
    set(MORPHGLASS_METAL_SDK iphone)
    set(MORPHGLASS_METAL_TARGET_FLAGS -target air64-apple-ios15.0)
endif()
if(CMAKE_OSX_SYSROOT MATCHES "[Ss]imulator")
    string(APPEND MORPHGLASS_METAL_SDK simulator)
    string(APPEND MORPHGLASS_METAL_TARGET_FLAGS -simulator)
else()
    string(APPEND MORPHGLASS_METAL_SDK os)
endif()
include(cmake/AppleMetal.cmake)
add_library(
    MorphglassUIKit
    Platform/UIKit/MorphglassHostView.mm
    Platform/UIKit/Internal/TextInputView.mm
    Platform/UIKit/Internal/AccessibilityElement.mm
    Platform/Apple/Accessibility/AccessibilityBridge.mm
    Platform/Apple/Media/AVFoundationPlayer.mm
    Platform/Apple/Presentation/DrawableProvider.mm
)
add_library(Morphglass::UIKit ALIAS MorphglassUIKit)
target_include_directories(MorphglassUIKit PUBLIC Platform/UIKit/include PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" Platform/AppKit)
target_compile_options(MorphglassUIKit PRIVATE -fobjc-arc)
target_link_libraries(MorphglassUIKit PUBLIC Morphglass::Morphglass PRIVATE MorphglassLightmorphMetal "-framework UIKit" "-framework AVFoundation" "-framework CoreMedia" "-framework CoreVideo" "-framework IOSurface")
# A television has neither files to choose nor anything that vibrates.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "tvOS")
    target_sources(MorphglassUIKit PRIVATE
        Platform/UIKit/Internal/SystemFilePicker.mm
        Platform/UIKit/Internal/UIKitFeedbackPerformer.mm
    )
    target_link_libraries(MorphglassUIKit PRIVATE "-framework PhotosUI" "-framework UniformTypeIdentifiers")
endif()

include(cmake/Gallery.cmake)
