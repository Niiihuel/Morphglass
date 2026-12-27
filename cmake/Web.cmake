# Created by ktiays on 2026/11/10.
# Copyright (c) 2026 ktiays. All rights reserved.

# The browser host and KitGallery for the web: Morphglass over Lightmorph's WebGPU or WebGL 2 backend, compiled with
# Emscripten. script/web/build.py configures one or both builds with Lightmorph's pinned Emscripten SDK (and Dawn
# port for WebGPU) and stages them behind KitGalleryWeb.html (KitGallery/Web/README.md).
if(TARGET LightmorphWebGL AND TARGET LightmorphWebGPU)
    message(FATAL_ERROR "Configure either -DLIGHTMORPH_WEBGPU=ON or -DLIGHTMORPH_WEBGL=ON per build directory")
elseif(TARGET LightmorphWebGL)
    set(MORPHGLASS_WEB_BACKEND_TARGET LightmorphWebGL)
    set(MORPHGLASS_WEB_OUTPUT_NAME KitGalleryWebGL)
    set(MORPHGLASS_WEB_HAS_WEBGPU "false")
    set(MORPHGLASS_WEB_HAS_WEBGL "true")
    set(MORPHGLASS_WEB_IS_WEBGL ON)
elseif(TARGET LightmorphWebGPU)
    set(MORPHGLASS_WEB_BACKEND_TARGET LightmorphWebGPU)
    set(MORPHGLASS_WEB_OUTPUT_NAME KitGalleryWebGPU)
    set(MORPHGLASS_WEB_HAS_WEBGPU "true")
    set(MORPHGLASS_WEB_HAS_WEBGL "false")
    set(MORPHGLASS_WEB_IS_WEBGL OFF)
else()
    message(FATAL_ERROR "The web build needs Lightmorph's WebGPU or WebGL 2 backend: configure with -DLIGHTMORPH_WEBGPU=ON or -DLIGHTMORPH_WEBGL=ON (script/web/build.py does)")
endif()

add_library(MorphglassWeb STATIC
    Platform/Web/Internal/AccessibilityBridge.cpp
    Platform/Web/Media/WebPlayer.cpp
    Platform/Web/MorphglassCanvasHost.cpp
)
add_library(Morphglass::Web ALIAS MorphglassWeb)
target_include_directories(MorphglassWeb PUBLIC Platform/Web/include PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(MorphglassWeb PUBLIC Morphglass::Morphglass ${MORPHGLASS_WEB_BACKEND_TARGET})
if(MORPHGLASS_WEB_IS_WEBGL)
    target_compile_definitions(MorphglassWeb PUBLIC MORPHGLASS_WEB_WEBGL=1)
endif()
set_target_properties(MorphglassWeb PROPERTIES CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE OFF)

include(cmake/Gallery.cmake)

# KitGallery/Web supplies the browser's canvas.
add_executable(KitGalleryWeb
    KitGallery/Web/main.cpp
    KitGallery/Web/Drawing/GalleryCanvas.cpp
    ${MORPHGLASS_GALLERY_SOURCES}
)
target_include_directories(KitGalleryWeb PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(KitGalleryWeb PRIVATE Morphglass::Web)
set(MORPHGLASS_WEB_SHELL "${CMAKE_CURRENT_SOURCE_DIR}/KitGallery/Web/shell.html")
set(MORPHGLASS_WEB_HTML "${CMAKE_CURRENT_BINARY_DIR}/KitGalleryWeb.html")
set(MORPHGLASS_WEB_CLOSURE_EXTERNS "${CMAKE_CURRENT_SOURCE_DIR}/Platform/Web/closure-externs.js")
# KitGalleryWebGPU.js/.wasm or KitGalleryWebGL.js/.wasm, loaded by KitGalleryWeb.html.
set_target_properties(KitGalleryWeb PROPERTIES
    OUTPUT_NAME "${MORPHGLASS_WEB_OUTPUT_NAME}"
    SUFFIX ".js"
    CXX_EXTENSIONS OFF
    POSITION_INDEPENDENT_CODE OFF
)
target_link_options(KitGalleryWeb PRIVATE
    -sENVIRONMENT=web
    -sALLOW_MEMORY_GROWTH=1
    -sFILESYSTEM=0
    # Morphglass's layout and event dispatch recurse through the view hierarchy; Emscripten's default
    # stack is 64 KiB.
    -sSTACK_SIZE=4MB
    # The runtime functions the EM_JS bridges call.
    -sEXPORTED_RUNTIME_METHODS=UTF8ToString,stringToUTF8
    $<$<NOT:$<CONFIG:Debug>>:-Wl,--strip-all>
)
if(NOT MORPHGLASS_WEB_IS_WEBGL)
    # Release WebGPU builds shrink and strip the generated emdawnwebgpu JS glue with Closure Compiler.
    target_link_options(KitGalleryWeb PRIVATE
        $<$<NOT:$<CONFIG:Debug>>:--closure=1>
        "$<$<NOT:$<CONFIG:Debug>>:--closure-args=--externs=${MORPHGLASS_WEB_CLOSURE_EXTERNS}>"
    )
    set_property(TARGET KitGalleryWeb APPEND PROPERTY LINK_DEPENDS "${MORPHGLASS_WEB_CLOSURE_EXTERNS}")
endif()
configure_file("${MORPHGLASS_WEB_SHELL}" "${MORPHGLASS_WEB_HTML}" @ONLY)
configure_file(KitGallery/Resources/Video/raw/landscapes.mp4 landscapes.mp4 COPYONLY)
# Stamp content hashes (?v=...) onto the generated .js and .wasm URLs so browsers and CDNs never
# pair a cached script with a newer WebAssembly binary.
add_custom_command(TARGET KitGalleryWeb POST_BUILD
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/script/web/build.py"
        --stamp "${MORPHGLASS_WEB_HTML}"
    VERBATIM
)
