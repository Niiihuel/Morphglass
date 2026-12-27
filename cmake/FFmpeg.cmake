# Created by niihuel on 2026/12/26.
# Copyright (c) 2026 niihuel. All rights reserved.

# A player of files for PlayerView, over FFmpeg 7.1 or later with SDL's sound. FFmpeg is linked dynamically, under
# the license its packager built it with: the LGPL 2.1 at least, and often the GPL.
find_package(PkgConfig REQUIRED)
find_package(SDL3 3.4 REQUIRED CONFIG)
pkg_check_modules(FFMPEG REQUIRED IMPORTED_TARGET libavformat>=61.7 libavcodec libavfilter libavutil libswscale>=8.3)

add_library(MorphglassFFmpeg STATIC Platform/FFmpeg/MorphglassFFmpegPlayer.cpp)
add_library(Morphglass::FFmpeg ALIAS MorphglassFFmpeg)
target_include_directories(MorphglassFFmpeg PUBLIC Platform/FFmpeg/include)
target_link_libraries(MorphglassFFmpeg PUBLIC Morphglass::Morphglass PRIVATE PkgConfig::FFMPEG SDL3::SDL3)
set_target_properties(MorphglassFFmpeg PROPERTIES CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)

if(TARGET KitGallery)
    target_link_libraries(KitGallery PRIVATE Morphglass::FFmpeg)
    target_compile_definitions(KitGallery PRIVATE MORPHGLASS_HAS_FFMPEG)
endif()

if(MORPHGLASS_BUILD_TESTS)
    add_executable(MorphglassFFmpegPlayerTests Tests/Platform/FFmpegPlayerTests.cpp)
    target_link_libraries(MorphglassFFmpegPlayerTests PRIVATE Morphglass::FFmpeg)
    target_include_directories(MorphglassFFmpegPlayerTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME MorphglassFFmpegPlayerTests
        COMMAND MorphglassFFmpegPlayerTests "${CMAKE_CURRENT_SOURCE_DIR}/Tests/Fixtures/Clip.mkv")
    set_tests_properties(MorphglassFFmpegPlayerTests PROPERTIES ENVIRONMENT "SDL_AUDIO_DRIVER=dummy")
endif()
