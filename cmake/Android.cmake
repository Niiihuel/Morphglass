# Created by ktiays on 2026/11/18.
# Copyright (c) 2026 ktiays. All rights reserved.

# The Android host and KitGallery native library: UiUi over IPR's Vulkan backend, compiled with the
# Android NDK (KitGallery/Android/README.md).
if(NOT TARGET IPRVulkan)
    message(FATAL_ERROR "The Android build requires IPR's Vulkan backend")
endif()

add_library(UiUiAndroid STATIC
    Platform/Android/UiUiAndroidHost.cpp
)
add_library(UiUi::Android ALIAS UiUiAndroid)
target_include_directories(UiUiAndroid
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/Platform/Android/include"
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}"
)
target_link_libraries(UiUiAndroid PUBLIC UiUi::UiUi IPRVulkan IPRAndroid android log jnigraphics)
set_target_properties(UiUiAndroid PROPERTIES
    CXX_EXTENSIONS OFF
    POSITION_INDEPENDENT_CODE ON
)

include(cmake/Gallery.cmake)

add_library(KitGalleryAndroid SHARED
    KitGallery/Android/jni/KitGalleryAndroid.cpp
    KitGallery/Android/Drawing/GalleryCanvas.cpp
    ${UIUI_GALLERY_SOURCES}
)
target_include_directories(KitGalleryAndroid PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(KitGalleryAndroid PRIVATE UiUi::Android)
set_target_properties(KitGalleryAndroid PROPERTIES
    CXX_EXTENSIONS OFF
    POSITION_INDEPENDENT_CODE ON
)
# Ensure 16 KB ELF segment alignment for Android 15+ / 16 / 17 compatibility.
target_link_options(KitGalleryAndroid PRIVATE "-Wl,-z,max-page-size=16384")
