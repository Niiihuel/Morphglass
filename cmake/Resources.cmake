# Created by ktiays on 2026/9/25.
# Copyright (c) 2026 ktiays. All rights reserved.

# Resource archives: the built-in archive compiled into Morphglass and Morphglass.resources, the separately
# shipped system resources. Manifests and every file they list are build dependencies; binaries
# never read the source checkout at runtime.
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(MORPHGLASS_RESOURCE_COMPILER "${CMAKE_CURRENT_SOURCE_DIR}/script/resources/build_resources.py")

# Sets `outVariable` to the files `manifest` compiles; editing the manifest reconfigures. Extra
# arguments are passed to the resource compiler (--symbols, --images-only).
function(morphglass_resource_inputs manifest outVariable)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${manifest}")
    execute_process(
        COMMAND "${Python3_EXECUTABLE}" "${MORPHGLASS_RESOURCE_COMPILER}" "${manifest}" --list-inputs ${ARGN}
        OUTPUT_VARIABLE inputs
        ERROR_VARIABLE error
        RESULT_VARIABLE result
    )
    if(NOT result EQUAL 0)
        message(FATAL_ERROR "Invalid resource manifest ${manifest}: ${error}")
    endif()
    set(${outVariable} "${inputs}" PARENT_SCOPE)
endfunction()

set(MORPHGLASS_BUILTIN_RESOURCE_MANIFEST "${CMAKE_CURRENT_SOURCE_DIR}/Resources/BuiltIn.json")
morphglass_resource_inputs("${MORPHGLASS_BUILTIN_RESOURCE_MANIFEST}" MORPHGLASS_BUILTIN_RESOURCE_INPUTS)
set(MORPHGLASS_BUILTIN_RESOURCE_SOURCE "${CMAKE_CURRENT_BINARY_DIR}/Resources/BuiltInResources.cpp")
add_custom_command(OUTPUT "${MORPHGLASS_BUILTIN_RESOURCE_SOURCE}"
    COMMAND "${Python3_EXECUTABLE}" "${MORPHGLASS_RESOURCE_COMPILER}" "${MORPHGLASS_BUILTIN_RESOURCE_MANIFEST}"
        --embed "${MORPHGLASS_BUILTIN_RESOURCE_SOURCE}"
    DEPENDS "${MORPHGLASS_BUILTIN_RESOURCE_MANIFEST}" ${MORPHGLASS_BUILTIN_RESOURCE_INPUTS} "${MORPHGLASS_RESOURCE_COMPILER}"
    VERBATIM)
target_sources(Morphglass PRIVATE "${MORPHGLASS_BUILTIN_RESOURCE_SOURCE}")

# The system symbols: Phosphor's outlines in Resources/Symbols, or another set's through
# -DMORPHGLASS_SYSTEM_SYMBOLS_DIR=<directory> (see Documentation/SystemSymbols.md). Without them,
# Image::systemNamed returns null and icons fall back to text.
option(MORPHGLASS_BUILD_SYSTEM_RESOURCES "Build and ship Morphglass.resources (vector symbol archive)" ON)
# Plain executables in this directory find the archive beside themselves.
set(MORPHGLASS_SYSTEM_RESOURCES "${CMAKE_CURRENT_BINARY_DIR}/Morphglass.resources")
set(MORPHGLASS_SYSTEM_SYMBOLS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/Resources/Symbols" CACHE PATH
    "Directory of vector symbol outlines (<name>.json)")
if(MORPHGLASS_BUILD_SYSTEM_RESOURCES)
    set(MORPHGLASS_SYSTEM_RESOURCE_MANIFEST "${CMAKE_CURRENT_SOURCE_DIR}/Resources/System.json")
    if(MORPHGLASS_SYSTEM_SYMBOLS_DIR)
        set(MORPHGLASS_SYSTEM_SYMBOLS "${MORPHGLASS_SYSTEM_SYMBOLS_DIR}")
        morphglass_resource_inputs("${MORPHGLASS_SYSTEM_RESOURCE_MANIFEST}" MORPHGLASS_SYSTEM_RESOURCE_INPUTS
            --symbols "${MORPHGLASS_SYSTEM_SYMBOLS}")
    else()
        message(FATAL_ERROR
            "MORPHGLASS_BUILD_SYSTEM_RESOURCES=ON requires MORPHGLASS_SYSTEM_SYMBOLS_DIR to point to a directory "
            "of vector symbol outline JSON files (see Documentation/SystemSymbols.md), or configure "
            "with -DMORPHGLASS_BUILD_SYSTEM_RESOURCES=OFF.")
    endif()
    add_custom_command(OUTPUT "${MORPHGLASS_SYSTEM_RESOURCES}"
        COMMAND "${Python3_EXECUTABLE}" "${MORPHGLASS_RESOURCE_COMPILER}" "${MORPHGLASS_SYSTEM_RESOURCE_MANIFEST}"
            --symbols "${MORPHGLASS_SYSTEM_SYMBOLS}" --output "${MORPHGLASS_SYSTEM_RESOURCES}"
        DEPENDS "${MORPHGLASS_SYSTEM_RESOURCE_MANIFEST}" ${MORPHGLASS_SYSTEM_RESOURCE_INPUTS} "${MORPHGLASS_RESOURCE_COMPILER}"
        VERBATIM)
    add_custom_target(MorphglassSystemResources ALL DEPENDS "${MORPHGLASS_SYSTEM_RESOURCES}")
    set_target_properties(MorphglassSystemResources PROPERTIES MORPHGLASS_ARCHIVE "${MORPHGLASS_SYSTEM_RESOURCES}")
    if(EMSCRIPTEN)
        # The browser build compiles only the symbols referenced by Morphglass and KitGallery, at the three
        # weights they request, directly into static storage (ResourceArchive::vectorGlyph falls back to
        # the nearest weight for any other weight), avoiding an emulated file system and runtime copies.
        set(MORPHGLASS_WEB_SYMBOL_SCAN_DIRS
            "${CMAKE_CURRENT_SOURCE_DIR}/Source"
            "${CMAKE_CURRENT_SOURCE_DIR}/include"
            "${CMAKE_CURRENT_SOURCE_DIR}/Platform/Web"
            "${CMAKE_CURRENT_SOURCE_DIR}/KitGallery/Web"
            "${CMAKE_CURRENT_SOURCE_DIR}/KitGallery/Darwin/KitGallery"
            "${CMAKE_CURRENT_SOURCE_DIR}/KitGallery/Darwin/KitGalleryIOS/Gallery"
            ${MORPHGLASS_SYMBOL_SCAN_DIRS}
        )
        file(GLOB_RECURSE MORPHGLASS_WEB_SYMBOL_SCAN_SOURCES CONFIGURE_DEPENDS
            "${CMAKE_CURRENT_SOURCE_DIR}/Source/*.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/Source/*.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/include/*.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/Platform/Web/*.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/Platform/Web/*.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/KitGallery/Web/*.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/KitGallery/Web/*.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/KitGallery/Darwin/KitGallery/*.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/KitGallery/Darwin/KitGallery/*.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/KitGallery/Darwin/KitGalleryIOS/Gallery/*.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/KitGallery/Darwin/KitGalleryIOS/Gallery/*.h"
        )
        set(MORPHGLASS_WEB_SYSTEM_RESOURCES_SOURCE "${CMAKE_CURRENT_BINARY_DIR}/Resources/WebSystemResources.cpp")
        add_custom_command(OUTPUT "${MORPHGLASS_WEB_SYSTEM_RESOURCES_SOURCE}"
            COMMAND "${Python3_EXECUTABLE}" "${MORPHGLASS_RESOURCE_COMPILER}" "${MORPHGLASS_SYSTEM_RESOURCE_MANIFEST}"
                --symbols "${MORPHGLASS_SYSTEM_SYMBOLS}"
                --weights regular,medium,semibold
                --referenced-by ${MORPHGLASS_WEB_SYMBOL_SCAN_DIRS}
                --symbol webSystemResourceArchive
                --embed "${MORPHGLASS_WEB_SYSTEM_RESOURCES_SOURCE}"
            DEPENDS "${MORPHGLASS_SYSTEM_RESOURCE_MANIFEST}" ${MORPHGLASS_SYSTEM_RESOURCE_INPUTS}
                ${MORPHGLASS_WEB_SYMBOL_SCAN_SOURCES} "${MORPHGLASS_RESOURCE_COMPILER}"
            VERBATIM)
        target_sources(Morphglass PRIVATE "${MORPHGLASS_WEB_SYSTEM_RESOURCES_SOURCE}")
        target_compile_definitions(Morphglass PRIVATE MORPHGLASS_WEB_SYSTEM_RESOURCES=1)
    elseif(ANDROID)
        # Android embeds the symbols referenced by Morphglass and KitGallery directly into static storage,
        # avoiding APK asset decompression and runtime copies.
        set(MORPHGLASS_ANDROID_SYMBOL_SCAN_DIRS
            "${CMAKE_CURRENT_SOURCE_DIR}/Source"
            "${CMAKE_CURRENT_SOURCE_DIR}/include"
            "${CMAKE_CURRENT_SOURCE_DIR}/Platform/Android"
            "${CMAKE_CURRENT_SOURCE_DIR}/KitGallery/Android/Drawing"
            "${CMAKE_CURRENT_SOURCE_DIR}/KitGallery/Android/jni"
            "${CMAKE_CURRENT_SOURCE_DIR}/KitGallery/Darwin/KitGallery"
            "${CMAKE_CURRENT_SOURCE_DIR}/KitGallery/Darwin/KitGalleryIOS/Gallery"
            ${MORPHGLASS_SYMBOL_SCAN_DIRS}
        )
        file(GLOB_RECURSE MORPHGLASS_ANDROID_SYMBOL_SCAN_SOURCES CONFIGURE_DEPENDS
            "${CMAKE_CURRENT_SOURCE_DIR}/Source/*.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/Source/*.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/include/*.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/Platform/Android/*.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/Platform/Android/*.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/KitGallery/Android/Drawing/*.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/KitGallery/Android/Drawing/*.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/KitGallery/Android/jni/*.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/KitGallery/Android/jni/*.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/KitGallery/Darwin/KitGallery/*.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/KitGallery/Darwin/KitGallery/*.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/KitGallery/Darwin/KitGalleryIOS/Gallery/*.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/KitGallery/Darwin/KitGalleryIOS/Gallery/*.h"
        )
        set(MORPHGLASS_ANDROID_SYSTEM_RESOURCES_SOURCE "${CMAKE_CURRENT_BINARY_DIR}/Resources/AndroidSystemResources.cpp")
        add_custom_command(OUTPUT "${MORPHGLASS_ANDROID_SYSTEM_RESOURCES_SOURCE}"
            COMMAND "${Python3_EXECUTABLE}" "${MORPHGLASS_RESOURCE_COMPILER}" "${MORPHGLASS_SYSTEM_RESOURCE_MANIFEST}"
                --symbols "${MORPHGLASS_SYSTEM_SYMBOLS}"
                --weights regular,medium,semibold
                --referenced-by ${MORPHGLASS_ANDROID_SYMBOL_SCAN_DIRS}
                --symbol androidSystemResourceArchive
                --embed "${MORPHGLASS_ANDROID_SYSTEM_RESOURCES_SOURCE}"
            DEPENDS "${MORPHGLASS_SYSTEM_RESOURCE_MANIFEST}" ${MORPHGLASS_SYSTEM_RESOURCE_INPUTS}
                ${MORPHGLASS_ANDROID_SYMBOL_SCAN_SOURCES} "${MORPHGLASS_RESOURCE_COMPILER}"
            VERBATIM)
        target_sources(Morphglass PRIVATE "${MORPHGLASS_ANDROID_SYSTEM_RESOURCES_SOURCE}")
        target_compile_definitions(Morphglass PRIVATE MORPHGLASS_ANDROID_SYSTEM_RESOURCES=1)
    endif()
else()
    # A stale archive from an earlier configuration would otherwise still be found.
    file(REMOVE "${MORPHGLASS_SYSTEM_RESOURCES}")
    add_custom_target(MorphglassSystemResources)
endif()

# Adds Morphglass.resources to an application bundle's Resources directory, or puts it beside a plain
# executable, which on Windows needs the libraries it uses there too, such as SDL's. An application that adds this
# project calls it too, from outside of this scope.
function(morphglass_add_system_resources target)
    get_target_property(archive MorphglassSystemResources MORPHGLASS_ARCHIVE)
    if(archive)
        add_dependencies(${target} MorphglassSystemResources)
        target_sources(${target} PRIVATE "${archive}")
        set_source_files_properties("${archive}" PROPERTIES GENERATED TRUE MACOSX_PACKAGE_LOCATION Resources)
        if(NOT APPLE)
            add_custom_command(TARGET ${target} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different "${archive}" "$<TARGET_FILE_DIR:${target}>" VERBATIM)
        endif()
    endif()
    if(WIN32)
        add_custom_command(TARGET ${target} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different -t "$<TARGET_FILE_DIR:${target}>" $<TARGET_RUNTIME_DLLS:${target}>
            COMMAND_EXPAND_LISTS VERBATIM)
    endif()
endfunction()

# KitGallery's wallpaper archive, separate from Morphglass.resources so non-gallery binaries stay lean.
# When the wallpapers are absent, an empty archive is emitted and GalleryWallpaperView falls back to solid
# colors.
set(MORPHGLASS_GALLERY_RESOURCES "${CMAKE_CURRENT_BINARY_DIR}/KitGallery.resources")
set(MORPHGLASS_GALLERY_RESOURCE_MANIFEST "${CMAKE_CURRENT_SOURCE_DIR}/KitGallery/Resources/KitGallery.json")
morphglass_resource_inputs("${MORPHGLASS_GALLERY_RESOURCE_MANIFEST}" MORPHGLASS_GALLERY_RESOURCE_INPUTS --allow-missing-images)
add_custom_command(OUTPUT "${MORPHGLASS_GALLERY_RESOURCES}"
    COMMAND "${Python3_EXECUTABLE}" "${MORPHGLASS_RESOURCE_COMPILER}" "${MORPHGLASS_GALLERY_RESOURCE_MANIFEST}"
        --allow-missing-images
        --output "${MORPHGLASS_GALLERY_RESOURCES}"
    DEPENDS "${MORPHGLASS_GALLERY_RESOURCE_MANIFEST}" ${MORPHGLASS_GALLERY_RESOURCE_INPUTS} "${MORPHGLASS_RESOURCE_COMPILER}"
    VERBATIM)
add_custom_target(MorphglassGalleryResources DEPENDS "${MORPHGLASS_GALLERY_RESOURCES}")

# Adds KitGallery.resources to a gallery application bundle's Resources directory.
function(morphglass_add_gallery_resources target)
    add_dependencies(${target} MorphglassGalleryResources)
    target_sources(${target} PRIVATE "${MORPHGLASS_GALLERY_RESOURCES}")
    set_source_files_properties("${MORPHGLASS_GALLERY_RESOURCES}" PROPERTIES GENERATED TRUE MACOSX_PACKAGE_LOCATION Resources)
endfunction()
