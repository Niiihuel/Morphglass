# Created by niihuel on 2026/12/25.
# Copyright (c) 2026 niihuel. All rights reserved.

# The desktop host for Linux and Windows: UiUi in an SDL 3 window over IPR's Vulkan backend
# (Documentation/Roadmap.md). It needs SDL 3.4, Vulkan's headers and loader, and glslc.
find_package(SDL3 3.4 REQUIRED CONFIG)

add_library(UiUiSDL STATIC Platform/SDL/UiUiSDLHost.cpp)
add_library(UiUi::SDL ALIAS UiUiSDL)
target_include_directories(UiUiSDL PUBLIC Platform/SDL/include PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(UiUiSDL PUBLIC UiUi::UiUi IPRVulkan PRIVATE SDL3::SDL3)
set_target_properties(UiUiSDL PROPERTIES CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)

include(cmake/Gallery.cmake)
add_executable(KitGallery
    KitGallery/Desktop/main.cpp
    KitGallery/Linux/Drawing/GalleryCanvas.cpp
    ${UIUI_GALLERY_SOURCES}
)
target_include_directories(KitGallery PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(KitGallery PRIVATE UiUi::SDL PkgConfig::PANGOCAIRO)
set_target_properties(KitGallery PROPERTIES CXX_EXTENSIONS OFF)
# Found beside the executable.
uiui_add_system_resources(KitGallery)

if(UIUI_BUILD_TESTS)
    # Runs in SDL's offscreen video driver, which needs a Vulkan driver but no display.
    add_executable(UiUiSDLHostTests Tests/Platform/SDLHostTests.cpp)
    target_link_libraries(UiUiSDLHostTests PRIVATE UiUi::SDL SDL3::SDL3)
    add_test(NAME UiUiSDLHostTests COMMAND UiUiSDLHostTests)
    set_tests_properties(UiUiSDLHostTests PROPERTIES ENVIRONMENT "SDL_VIDEO_DRIVER=offscreen" SKIP_RETURN_CODE 77)
endif()
