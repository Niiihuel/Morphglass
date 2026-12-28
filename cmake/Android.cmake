# Created by ktiays on 2026/11/18.
# Copyright (c) 2026 ktiays. All rights reserved.

# The Android host and KitGallery native library: Morphglass over Lightmorph's Vulkan backend, compiled with the
# Android NDK (KitGallery/Android/README.md).
if(NOT TARGET LightmorphVulkan)
    message(FATAL_ERROR "The Android build requires Lightmorph's Vulkan backend")
endif()

add_library(MorphglassAndroid STATIC
    Platform/Android/MorphglassAndroidHost.cpp
    Platform/Android/Internal/AccessibilityBridge.cpp
    Platform/Android/Internal/TextInputBridge.cpp
    Platform/Android/Media/AndroidPlayer.cpp
)
add_library(Morphglass::Android ALIAS MorphglassAndroid)
target_include_directories(MorphglassAndroid
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/Platform/Android/include"
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}"
)
target_link_libraries(MorphglassAndroid PUBLIC Morphglass::Morphglass LightmorphVulkan LightmorphAndroid android log jnigraphics)
set_target_properties(MorphglassAndroid PROPERTIES
    CXX_EXTENSIONS OFF
    POSITION_INDEPENDENT_CODE ON
)

include(cmake/Gallery.cmake)

add_library(KitGalleryAndroid SHARED
    KitGallery/Android/jni/KitGalleryAndroid.cpp
    KitGallery/Android/Drawing/GalleryCanvas.cpp
    ${MORPHGLASS_GALLERY_SOURCES}
)
target_include_directories(KitGalleryAndroid PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(KitGalleryAndroid PRIVATE Morphglass::Android)
set_target_properties(KitGalleryAndroid PROPERTIES
    CXX_EXTENSIONS OFF
    POSITION_INDEPENDENT_CODE ON
)
# Ensure 16 KB ELF segment alignment for Android 15+ / 16 / 17 compatibility.
target_link_options(KitGalleryAndroid PRIVATE "-Wl,-z,max-page-size=16384")
