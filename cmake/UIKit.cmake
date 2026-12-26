# Created by ktiays on 2026/9/22.
# Copyright (c) 2026 ktiays. All rights reserved.

if(CMAKE_OSX_SYSROOT MATCHES "[Ss]imulator" OR CMAKE_OSX_SYSROOT STREQUAL "iphonesimulator")
    set(UIUI_METAL_SDK iphonesimulator)
    set(UIUI_METAL_TARGET_FLAGS -target air64-apple-ios15.0-simulator)
else()
    set(UIUI_METAL_SDK iphoneos)
    set(UIUI_METAL_TARGET_FLAGS -target air64-apple-ios15.0)
endif()
include(cmake/AppleMetal.cmake)
add_library(
    UiUiUIKit
    Platform/UIKit/UiUiHostView.mm
    Platform/UIKit/Internal/UIKitFeedbackPerformer.mm
    Platform/Apple/Presentation/DrawableProvider.mm
)
add_library(UiUi::UIKit ALIAS UiUiUIKit)
target_include_directories(UiUiUIKit PUBLIC Platform/UIKit/include PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" Platform/AppKit)
target_compile_options(UiUiUIKit PRIVATE -fobjc-arc)
target_link_libraries(UiUiUIKit PUBLIC UiUi::UiUi PRIVATE UiUiIPRMetal "-framework UIKit" "-framework IOSurface")

include(cmake/Gallery.cmake)
