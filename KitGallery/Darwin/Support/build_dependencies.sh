#!/bin/bash
# Created by ktiays on 2026/9/22.
# Copyright (c) 2026 ktiays. All rights reserved.
set -euo pipefail
export PATH="/opt/homebrew/bin:/usr/local/bin:$PATH"
MORPHGLASS_ROOT="$(cd "$SRCROOT/../.." && pwd)"
MORPHGLASS_LIGHTMORPH_SOURCE_DIR="$(python3 -c 'import os, sys; print(os.path.normpath(sys.argv[1]))' "${MORPHGLASS_LIGHTMORPH_SOURCE_DIR:-$MORPHGLASS_ROOT/External/Lightmorph}")"
if [[ ! -f "$MORPHGLASS_LIGHTMORPH_SOURCE_DIR/CMakeLists.txt" && "$MORPHGLASS_LIGHTMORPH_SOURCE_DIR" == "$MORPHGLASS_ROOT/External/Lightmorph" ]]; then
    python3 "$MORPHGLASS_ROOT/script/fetch_lightmorph.py" --dest "$MORPHGLASS_LIGHTMORPH_SOURCE_DIR"
fi
# The CMake build type of Morphglass and Lightmorph; keyed per build type and platform so trees stay isolated.
MORPHGLASS_BUILD_TYPE="${MORPHGLASS_DEPENDENCIES_BUILD_TYPE:-$CONFIGURATION}"
MORPHGLASS_CMAKE_DIR="$PROJECT_TEMP_DIR/MorphglassDependencies/$MORPHGLASS_BUILD_TYPE-$PLATFORM_NAME"
# MORPHGLASS_SYSTEM_RESOURCES=YES ships Morphglass.resources, the archive of vector symbols: those of Resources/Symbols, or
# another set's with MORPHGLASS_SYSTEM_SYMBOLS_DIR (see Documentation/SystemSymbols.md). Default is NO.
MORPHGLASS_SYMBOL_ARGS=()
if [[ "${MORPHGLASS_SYSTEM_RESOURCES:-NO}" == YES ]]; then
    MORPHGLASS_SYSTEM_RESOURCES_OPTION=ON
    if [[ -n "${MORPHGLASS_SYSTEM_SYMBOLS_DIR:-}" ]]; then
        MORPHGLASS_SYMBOL_ARGS+=("-DMORPHGLASS_SYSTEM_SYMBOLS_DIR=$MORPHGLASS_SYSTEM_SYMBOLS_DIR")
    fi
else
    MORPHGLASS_SYSTEM_RESOURCES_OPTION=OFF
fi
if [[ "$PLATFORM_NAME" == iphone* || "$PLATFORM_NAME" == appletv* ]]; then
    MORPHGLASS_SYSTEM=iOS MORPHGLASS_DEPLOYMENT_TARGET=${IPHONEOS_DEPLOYMENT_TARGET:-}
    if [[ "$PLATFORM_NAME" == appletv* ]]; then
        MORPHGLASS_SYSTEM=tvOS MORPHGLASS_DEPLOYMENT_TARGET=$TVOS_DEPLOYMENT_TARGET
    fi
    MORPHGLASS_EXTRA_LIBRARIES="libMorphglassUIKit.a libMorphglassGallery.a"
    MORPHGLASS_PLATFORM_ARGS=(-DCMAKE_SYSTEM_NAME=$MORPHGLASS_SYSTEM -DCMAKE_OSX_SYSROOT="$SDKROOT"
        -DCMAKE_OSX_DEPLOYMENT_TARGET="$MORPHGLASS_DEPLOYMENT_TARGET"
        -DMORPHGLASS_BUILD_APPKIT=OFF -DMORPHGLASS_BUILD_UIKIT=ON)
    MORPHGLASS_TARGETS=(MorphglassUIKit MorphglassGallery MorphglassShaders)
else
    MORPHGLASS_EXTRA_LIBRARIES="libMorphglassAppKit.a libMorphglassGallery.a"
    MORPHGLASS_PLATFORM_ARGS=(-DCMAKE_OSX_DEPLOYMENT_TARGET="$MACOSX_DEPLOYMENT_TARGET"
        -DMORPHGLASS_BUILD_APPKIT=ON -DMORPHGLASS_BUILD_UIKIT=OFF)
    MORPHGLASS_TARGETS=(MorphglassAppKit MorphglassGallery MorphglassShaders)
fi
cmake -S "$MORPHGLASS_ROOT" -B "$MORPHGLASS_CMAKE_DIR" \
    -DCMAKE_BUILD_TYPE="$MORPHGLASS_BUILD_TYPE" "${MORPHGLASS_PLATFORM_ARGS[@]}" \
    -DCMAKE_OSX_ARCHITECTURES="${ARCHS// /;}" \
    -DMORPHGLASS_LIGHTMORPH_SOURCE_DIR="$MORPHGLASS_LIGHTMORPH_SOURCE_DIR" -DMORPHGLASS_BUILD_TESTS=OFF \
    -DMORPHGLASS_BUILD_SYSTEM_RESOURCES="$MORPHGLASS_SYSTEM_RESOURCES_OPTION" \
    ${MORPHGLASS_SYMBOL_ARGS[@]+"${MORPHGLASS_SYMBOL_ARGS[@]}"} # macOS's bash 3.2 takes an empty array for an unset one.
cmake --build "$MORPHGLASS_CMAKE_DIR" --target "${MORPHGLASS_TARGETS[@]}" MorphglassSystemResources MorphglassGalleryResources --parallel 8
mkdir -p "$BUILT_PRODUCTS_DIR/MorphglassLibraries" "$TARGET_BUILD_DIR/$UNLOCALIZED_RESOURCES_FOLDER_PATH"
for library in libMorphglass.a $MORPHGLASS_EXTRA_LIBRARIES \
    libMorphglassLightmorphMetal.a Typeset/libTypeset.a Lightmorph/libLightmorphCore.a Lightmorph/libLightmorphClipper2.a; do
    cp "$MORPHGLASS_CMAKE_DIR/$library" "$BUILT_PRODUCTS_DIR/MorphglassLibraries/"
done
cp "$MORPHGLASS_CMAKE_DIR/default.metallib" "$TARGET_BUILD_DIR/$UNLOCALIZED_RESOURCES_FOLDER_PATH/"
cp "$MORPHGLASS_CMAKE_DIR/KitGallery.resources" "$MORPHGLASS_ROOT/KitGallery/Resources/Video/raw/landscapes.mp4" \
    "$TARGET_BUILD_DIR/$UNLOCALIZED_RESOURCES_FOLDER_PATH/"
if [[ "$MORPHGLASS_SYSTEM_RESOURCES_OPTION" == ON ]]; then
    cp "$MORPHGLASS_CMAKE_DIR/Morphglass.resources" "$TARGET_BUILD_DIR/$UNLOCALIZED_RESOURCES_FOLDER_PATH/"
else
    rm -f "$TARGET_BUILD_DIR/$UNLOCALIZED_RESOURCES_FOLDER_PATH/Morphglass.resources"
fi
