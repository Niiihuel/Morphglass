# Created by niihuel on 2026/12/26.
# Copyright (c) 2026 niihuel. All rights reserved.

# A player of files for PlayerView, over FFmpeg 7.1 or later with SDL's sound. FFmpeg is linked dynamically, under
# the license its packager built it with: the LGPL 2.1 at least, and often the GPL.
find_package(PkgConfig REQUIRED)
find_package(SDL3 3.4 REQUIRED CONFIG)
pkg_check_modules(FFMPEG REQUIRED IMPORTED_TARGET libavformat>=61.7 libavcodec libavfilter libavutil libswscale>=8.3)

add_library(MorphglassFFmpeg STATIC Platform/FFmpeg/MorphglassFFmpegPlayer.cpp)
add_library(Morphglass::FFmpeg ALIAS MorphglassFFmpeg)
target_include_directories(MorphglassFFmpeg PUBLIC Platform/FFmpeg/include PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(MorphglassFFmpeg PUBLIC Morphglass::Morphglass PRIVATE PkgConfig::FFMPEG SDL3::SDL3)
if(TARGET LightmorphVulkan)
    # The graphics card decodes on the renderer's device, and its pictures never leave it.
    target_link_libraries(MorphglassFFmpeg PRIVATE LightmorphVulkan)
    target_compile_definitions(MorphglassFFmpeg PRIVATE MORPHGLASS_DECODES_WITH_VULKAN)
endif()
set_target_properties(MorphglassFFmpeg PROPERTIES CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)

if(TARGET KitGallery)
    target_link_libraries(KitGallery PRIVATE Morphglass::FFmpeg)
    target_compile_definitions(KitGallery PRIVATE MORPHGLASS_HAS_FFMPEG)
    # Found beside the executable.
    add_custom_command(TARGET KitGallery POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/KitGallery/Resources/Video/raw/landscapes.mp4" "$<TARGET_FILE_DIR:KitGallery>"
        VERBATIM)
endif()

if(MORPHGLASS_BUILD_TESTS)
    add_executable(MorphglassMediaPlayerTests Tests/Platform/MediaPlayerTests.cpp)
    target_link_libraries(MorphglassMediaPlayerTests PRIVATE Morphglass::FFmpeg)
    target_include_directories(MorphglassMediaPlayerTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME MorphglassMediaPlayerTests
        COMMAND MorphglassMediaPlayerTests "${CMAKE_CURRENT_SOURCE_DIR}/Tests/Fixtures/Clip.mkv"
            "${CMAKE_CURRENT_SOURCE_DIR}/Tests/Fixtures/Seconds.mp4")
    set_tests_properties(MorphglassMediaPlayerTests PROPERTIES ENVIRONMENT "SDL_AUDIO_DRIVER=dummy")
    if(TARGET LightmorphVulkan)
        add_executable(MorphglassVideoDecodingTests Tests/Platform/VideoDecodingTests.cpp)
        target_link_libraries(MorphglassVideoDecodingTests PRIVATE Morphglass::FFmpeg LightmorphVulkan)
        target_include_directories(MorphglassVideoDecodingTests PRIVATE "${MORPHGLASS_LIGHTMORPH_SOURCE_DIR}/Tests")
        add_test(NAME MorphglassVideoDecodingTests
            COMMAND MorphglassVideoDecodingTests "${CMAKE_CURRENT_SOURCE_DIR}/Tests/Fixtures/Seconds.mp4")
        set_tests_properties(MorphglassVideoDecodingTests PROPERTIES ENVIRONMENT "SDL_AUDIO_DRIVER=dummy")
    endif()
endif()
