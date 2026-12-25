# Created by ktiays on 2026/11/10.
# Copyright (c) 2026 ktiays. All rights reserved.

# The browser host and KitGallery for the web: UiUi over IPR's WebGPU or WebGL 2 backend, compiled with
# Emscripten. script/web/build.py configures one or both builds with IPR's pinned Emscripten SDK (and Dawn
# port for WebGPU) and stages them behind KitGalleryWeb.html (KitGallery/Web/README.md).
if(TARGET IPRWebGL AND TARGET IPRWebGPU)
    message(FATAL_ERROR "Configure either -DIPR_WEBGPU=ON or -DIPR_WEBGL=ON per build directory")
elseif(TARGET IPRWebGL)
    set(UIUI_WEB_BACKEND_TARGET IPRWebGL)
    set(UIUI_WEB_OUTPUT_NAME KitGalleryWebGL)
    set(UIUI_WEB_HAS_WEBGPU "false")
    set(UIUI_WEB_HAS_WEBGL "true")
    set(UIUI_WEB_IS_WEBGL ON)
elseif(TARGET IPRWebGPU)
    set(UIUI_WEB_BACKEND_TARGET IPRWebGPU)
    set(UIUI_WEB_OUTPUT_NAME KitGalleryWebGPU)
    set(UIUI_WEB_HAS_WEBGPU "true")
    set(UIUI_WEB_HAS_WEBGL "false")
    set(UIUI_WEB_IS_WEBGL OFF)
else()
    message(FATAL_ERROR "The web build needs IPR's WebGPU or WebGL 2 backend: configure with -DIPR_WEBGPU=ON or -DIPR_WEBGL=ON (script/web/build.py does)")
endif()

add_library(UiUiWeb STATIC Platform/Web/UiUiCanvasHost.cpp)
add_library(UiUi::Web ALIAS UiUiWeb)
target_include_directories(UiUiWeb PUBLIC Platform/Web/include PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(UiUiWeb PUBLIC UiUi::UiUi ${UIUI_WEB_BACKEND_TARGET})
if(UIUI_WEB_IS_WEBGL)
    target_compile_definitions(UiUiWeb PUBLIC UIUI_WEB_WEBGL=1)
endif()
set_target_properties(UiUiWeb PROPERTIES CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE OFF)

include(cmake/Gallery.cmake)

# KitGallery/Web supplies the browser's canvas.
add_executable(KitGalleryWeb
    KitGallery/Web/main.cpp
    KitGallery/Web/Drawing/GalleryCanvas.cpp
    ${UIUI_GALLERY_SOURCES}
)
target_include_directories(KitGalleryWeb PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(KitGalleryWeb PRIVATE UiUi::Web)
set(UIUI_WEB_SHELL "${CMAKE_CURRENT_SOURCE_DIR}/KitGallery/Web/shell.html")
set(UIUI_WEB_HTML "${CMAKE_CURRENT_BINARY_DIR}/KitGalleryWeb.html")
set(UIUI_WEB_CLOSURE_EXTERNS "${CMAKE_CURRENT_SOURCE_DIR}/Platform/Web/closure-externs.js")
# KitGalleryWebGPU.js/.wasm or KitGalleryWebGL.js/.wasm, loaded by KitGalleryWeb.html.
set_target_properties(KitGalleryWeb PROPERTIES
    OUTPUT_NAME "${UIUI_WEB_OUTPUT_NAME}"
    SUFFIX ".js"
    CXX_EXTENSIONS OFF
    POSITION_INDEPENDENT_CODE OFF
)
target_link_options(KitGalleryWeb PRIVATE
    -sENVIRONMENT=web
    -sALLOW_MEMORY_GROWTH=1
    -sFILESYSTEM=0
    # UiUi's layout and event dispatch recurse through the view hierarchy; Emscripten's default
    # stack is 64 KiB.
    -sSTACK_SIZE=4MB
    # The runtime functions the EM_JS bridges call.
    -sEXPORTED_RUNTIME_METHODS=UTF8ToString,stringToUTF8
    $<$<NOT:$<CONFIG:Debug>>:-Wl,--strip-all>
)
if(NOT UIUI_WEB_IS_WEBGL)
    # Release WebGPU builds shrink and strip the generated emdawnwebgpu JS glue with Closure Compiler.
    target_link_options(KitGalleryWeb PRIVATE
        $<$<NOT:$<CONFIG:Debug>>:--closure=1>
        "$<$<NOT:$<CONFIG:Debug>>:--closure-args=--externs=${UIUI_WEB_CLOSURE_EXTERNS}>"
    )
    set_property(TARGET KitGalleryWeb APPEND PROPERTY LINK_DEPENDS "${UIUI_WEB_CLOSURE_EXTERNS}")
endif()
configure_file("${UIUI_WEB_SHELL}" "${UIUI_WEB_HTML}" @ONLY)
# Stamp content hashes (?v=...) onto the generated .js and .wasm URLs so browsers and CDNs never
# pair a cached script with a newer WebAssembly binary.
add_custom_command(TARGET KitGalleryWeb POST_BUILD
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/script/web/build.py"
        --stamp "${UIUI_WEB_HTML}"
    VERBATIM
)
