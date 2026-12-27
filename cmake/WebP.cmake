# Created by niihuel on 2026/12/27.
# Copyright (c) 2026 niihuel. All rights reserved.

# libwebp's decoder, for the systems that bring none (Documentation/Roadmap.md), as the static library
# `webpdecoder`.
set(webp_name libwebp-1.6.0)
set(webp_folder "${CMAKE_CURRENT_SOURCE_DIR}/External/WebP")
if(NOT EXISTS "${webp_folder}/${webp_name}/CMakeLists.txt")
    message(STATUS "Fetching libwebp into ${webp_folder}...")
    set(webp_archive "${CMAKE_CURRENT_BINARY_DIR}/${webp_name}.tar.gz")
    file(DOWNLOAD
        "https://storage.googleapis.com/downloads.webmproject.org/releases/webp/${webp_name}.tar.gz"
        "${webp_archive}"
        EXPECTED_HASH SHA256=e4ab7009bf0629fd11982d4c2aa83964cf244cffba7347ecd39019a9e38c4564
        TLS_VERIFY ON
    )
    file(ARCHIVE_EXTRACT INPUT "${webp_archive}" DESTINATION "${webp_folder}")
    file(REMOVE "${webp_archive}")
endif()
# A function, so that what it sets stays here.
function(morphglass_add_webp folder)
    # It is C, and CMake takes the first compiler of C that it finds, which can be of another kind.
    if(NOT CMAKE_C_COMPILER AND NOT DEFINED ENV{CC} AND CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
        set(CMAKE_C_COMPILER "${CMAKE_CXX_COMPILER}")
    endif()
    set(BUILD_SHARED_LIBS OFF)
    # Its tools look for other libraries of images.
    foreach(tool ANIM_UTILS CWEBP DWEBP GIF2WEBP IMG2WEBP VWEBP WEBPINFO LIBWEBPMUX WEBPMUX EXTRAS)
        set(WEBP_BUILD_${tool} OFF)
    endforeach()
    add_subdirectory("${folder}" "${CMAKE_CURRENT_BINARY_DIR}/WebP" EXCLUDE_FROM_ALL)
endfunction()
morphglass_add_webp("${webp_folder}/${webp_name}")
target_include_directories(webpdecoder INTERFACE "$<BUILD_INTERFACE:${webp_folder}/${webp_name}/src>")
