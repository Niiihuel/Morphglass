# Created by niihuel on 2026/12/25.
# Copyright (c) 2026 niihuel. All rights reserved.

# The desktop host for Linux and Windows: Morphglass in an SDL 3 window over Lightmorph's Vulkan backend
# (Documentation/Roadmap.md). It needs SDL 3.4, Vulkan's headers and loader, and glslc.
find_package(SDL3 3.4 REQUIRED CONFIG)

add_library(MorphglassSDL STATIC Platform/SDL/MorphglassSDLHost.cpp Platform/SDL/Internal/SystemPreferences.cpp
    Platform/SDL/Internal/FileDialogs.cpp)
add_library(Morphglass::SDL ALIAS MorphglassSDL)
target_include_directories(MorphglassSDL PUBLIC Platform/SDL/include PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(MorphglassSDL PUBLIC Morphglass::Morphglass LightmorphVulkan PRIVATE SDL3::SDL3)
set_target_properties(MorphglassSDL PROPERTIES CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)
# On Wayland the compositor says when each frame is due, and shows by itself the videos that nothing covers. Without
# its library, presenting waits for the display and all is drawn.
if(TARGET LightmorphWayland)
    target_compile_definitions(MorphglassSDL PRIVATE MORPHGLASS_WAYLAND=1)
    target_link_libraries(MorphglassSDL PRIVATE LightmorphWayland)
endif()
# The desktops of Linux say over D-Bus whether the person wants less motion.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(DBUS IMPORTED_TARGET dbus-1)
    if(DBUS_FOUND)
        target_link_libraries(MorphglassSDL PRIVATE PkgConfig::DBUS)
        target_compile_definitions(MorphglassSDL PRIVATE MORPHGLASS_HAS_DBUS=1)
    endif()
endif()
# Its release has no library for Linux on other processors.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|amd64|AMD64)$")
    include(cmake/AccessKit.cmake)
    target_sources(MorphglassSDL PRIVATE Platform/SDL/Internal/AccessibilityBridge.cpp "${accesskit_object}")
    target_compile_definitions(MorphglassSDL PRIVATE MORPHGLASS_ACCESSKIT)
    target_include_directories(MorphglassSDL SYSTEM PRIVATE "${ACCESSKIT_INCLUDE_DIR}")
elseif(WIN32)
    include(cmake/AccessKit.cmake)
    target_sources(MorphglassSDL PRIVATE Platform/SDL/Internal/AccessibilityBridge.cpp)
    target_compile_definitions(MorphglassSDL PRIVATE MORPHGLASS_ACCESSKIT)
    target_link_libraries(MorphglassSDL PRIVATE accesskit-shared)
endif()

include(cmake/Gallery.cmake)
if(WIN32)
    set(MORPHGLASS_GALLERY_CANVAS KitGallery/Windows/Drawing/GalleryCanvas.cpp)
else()
    set(MORPHGLASS_GALLERY_CANVAS KitGallery/Linux/Drawing/GalleryCanvas.cpp)
endif()
add_library(KitGalleryPages OBJECT ${MORPHGLASS_GALLERY_CANVAS} ${MORPHGLASS_GALLERY_SOURCES})
target_include_directories(KitGalleryPages PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(KitGalleryPages PUBLIC Morphglass::Morphglass)
if(NOT WIN32)
    target_link_libraries(KitGalleryPages PUBLIC PkgConfig::PANGOCAIRO)
endif()
set_target_properties(KitGalleryPages PROPERTIES CXX_EXTENSIONS OFF)
add_executable(KitGallery KitGallery/Desktop/main.cpp)
target_link_libraries(KitGallery PRIVATE KitGalleryPages Morphglass::SDL)
set_target_properties(KitGallery PROPERTIES CXX_EXTENSIONS OFF)
# Found beside the executable.
morphglass_add_system_resources(KitGallery)

if(MORPHGLASS_BUILD_TESTS)
    morphglass_add_gallery_tests(KitGalleryPages)
    # Runs in SDL's offscreen video driver, which needs a Vulkan driver but no display. On Windows it shows its
    # window, as the drivers there have no surface without one.
    if(WIN32)
        set(host_test_environment SDL_VIDEO_DRIVER=windows LOCALAPPDATA=${CMAKE_CURRENT_BINARY_DIR}/TestCache)
    else()
        set(host_test_environment SDL_VIDEO_DRIVER=offscreen XDG_CACHE_HOME=${CMAKE_CURRENT_BINARY_DIR}/TestCache)
    endif()
    add_executable(MorphglassSDLHostTests Tests/Platform/SDLHostTests.cpp)
    target_link_libraries(MorphglassSDLHostTests PRIVATE Morphglass::SDL SDL3::SDL3 $<$<BOOL:${WIN32}>:imm32>)
    add_test(NAME MorphglassSDLHostTests COMMAND MorphglassSDLHostTests)
    # And as where a view of the application's cannot be drawn on another thread.
    add_test(NAME MorphglassSDLHostSingleThreadTests COMMAND MorphglassSDLHostTests)
    set_tests_properties(MorphglassSDLHostTests MorphglassSDLHostSingleThreadTests PROPERTIES
        ENVIRONMENT "${host_test_environment}"
        RESOURCE_LOCK MorphglassTestCache
        SKIP_RETURN_CODE 77
    )
    set_property(TEST MorphglassSDLHostSingleThreadTests APPEND PROPERTY ENVIRONMENT MORPHGLASS_RENDER_THREAD=0)
    if(NOT WIN32)
        # Takes the place of some of the Vulkan loader's functions, which Windows does not let a test do.
        add_executable(MorphglassSDLLostDeviceTests Tests/Platform/SDLLostDeviceTests.cpp)
        target_link_libraries(MorphglassSDLLostDeviceTests PRIVATE Morphglass::SDL SDL3::SDL3 ${CMAKE_DL_LIBS})
        add_test(NAME MorphglassSDLLostDeviceTests COMMAND MorphglassSDLLostDeviceTests)
        add_test(NAME MorphglassSDLLostDeviceSingleThreadTests COMMAND MorphglassSDLLostDeviceTests)
        set_tests_properties(MorphglassSDLLostDeviceTests MorphglassSDLLostDeviceSingleThreadTests PROPERTIES
            ENVIRONMENT "${host_test_environment}"
            RESOURCE_LOCK MorphglassTestCache
            SKIP_RETURN_CODE 77
        )
        set_property(TEST MorphglassSDLLostDeviceSingleThreadTests APPEND PROPERTY
            ENVIRONMENT MORPHGLASS_RENDER_THREAD=0)
    endif()
    if(accesskit_object)
        # Reads and operates the gallery as a screen reader does, in a session of its own.
        find_package(Python3 REQUIRED COMPONENTS Interpreter)
        add_test(NAME MorphglassScreenReaderTests COMMAND
            "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/Tests/Platform/ScreenReaderTests.py"
            $<TARGET_FILE:KitGallery>
        )
        set_tests_properties(MorphglassScreenReaderTests PROPERTIES
            ENVIRONMENT "SDL_VIDEO_DRIVER=offscreen;XDG_CACHE_HOME=${CMAKE_CURRENT_BINARY_DIR}/TestCache"
            SKIP_RETURN_CODE 77
        )
    elseif(WIN32)
        add_executable(MorphglassScreenReaderTests Tests/Platform/ScreenReaderTests.cpp)
        target_compile_features(MorphglassScreenReaderTests PRIVATE cxx_std_20)
        target_link_libraries(MorphglassScreenReaderTests PRIVATE ole32 oleaut32)
        add_test(NAME MorphglassScreenReaderTests COMMAND MorphglassScreenReaderTests $<TARGET_FILE:KitGallery>)
        set_tests_properties(MorphglassScreenReaderTests PROPERTIES ENVIRONMENT "${host_test_environment}")
    endif()
endif()
