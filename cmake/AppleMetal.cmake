# Created by ktiays on 2026/9/19.
# Copyright (c) 2026 ktiays. All rights reserved.

enable_language(OBJC OBJCXX)
set(CMAKE_OBJCXX_STANDARD 20)
file(GLOB_RECURSE MORPHGLASS_METAL_SOURCES CONFIGURE_DEPENDS "${MORPHGLASS_LIGHTMORPH_SOURCE_DIR}/Source/Platform/Metal/*.mm")
add_library(MorphglassLightmorphMetal STATIC ${MORPHGLASS_METAL_SOURCES}
    "${MORPHGLASS_LIGHTMORPH_SOURCE_DIR}/Source/Platform/Metal/NSBundle+LightmorphModule.m")
target_include_directories(MorphglassLightmorphMetal PUBLIC "${MORPHGLASS_LIGHTMORPH_SOURCE_DIR}/Source/Platform")
target_link_libraries(MorphglassLightmorphMetal PUBLIC LightmorphCore "-framework CoreVideo" "-framework IOSurface" "-framework Metal" "-framework QuartzCore" "-framework Foundation")
target_compile_options(MorphglassLightmorphMetal PRIVATE -fobjc-arc)
target_link_options(MorphglassLightmorphMetal INTERFACE -ObjC)

# Xcode mounts its Metal toolchain at a path that changes, also during a build, and `xcrun metal` can be
# a placeholder: each command looks for the tools next to metallib when it runs.
set(MORPHGLASS_METAL_TOOL sh -c [["$(dirname "$(xcrun --no-cache --find metallib)")/$0" "$@"]])
execute_process(COMMAND ${MORPHGLASS_METAL_TOOL} metal --version RESULT_VARIABLE MORPHGLASS_METAL_RESULT OUTPUT_QUIET)
if(NOT MORPHGLASS_METAL_RESULT EQUAL 0)
    message(FATAL_ERROR "Install Xcode's Metal Toolchain")
endif()
execute_process(COMMAND xcrun --sdk ${MORPHGLASS_METAL_SDK} --show-sdk-path OUTPUT_VARIABLE MORPHGLASS_APPLE_SDK OUTPUT_STRIP_TRAILING_WHITESPACE)
file(GLOB MORPHGLASS_SHADER_SOURCES CONFIGURE_DEPENDS "${MORPHGLASS_LIGHTMORPH_SOURCE_DIR}/Source/Platform/Metal/Shaders/*.metal")
file(GLOB MORPHGLASS_SHADER_HEADERS CONFIGURE_DEPENDS "${MORPHGLASS_LIGHTMORPH_SOURCE_DIR}/Source/Platform/Metal/Shaders/*.h")
set(MORPHGLASS_AIR_FILES "")
foreach(shader IN LISTS MORPHGLASS_SHADER_SOURCES)
    get_filename_component(name "${shader}" NAME_WE)
    set(air "${CMAKE_CURRENT_BINARY_DIR}/Shaders/${name}.air")
    add_custom_command(OUTPUT "${air}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/Shaders"
        COMMAND ${MORPHGLASS_METAL_TOOL} metal -isysroot "${MORPHGLASS_APPLE_SDK}" ${MORPHGLASS_METAL_TARGET_FLAGS} "-fmodules-cache-path=${CMAKE_CURRENT_BINARY_DIR}/MetalModuleCache" -c "${shader}" -o "${air}"
        DEPENDS "${shader}" ${MORPHGLASS_SHADER_HEADERS} VERBATIM)
    list(APPEND MORPHGLASS_AIR_FILES "${air}")
endforeach()
set(MORPHGLASS_SHADER_LIBRARY "${CMAKE_CURRENT_BINARY_DIR}/default.metallib")
add_custom_command(OUTPUT "${MORPHGLASS_SHADER_LIBRARY}" COMMAND ${MORPHGLASS_METAL_TOOL} metallib ${MORPHGLASS_AIR_FILES} -o "${MORPHGLASS_SHADER_LIBRARY}" DEPENDS ${MORPHGLASS_AIR_FILES} VERBATIM)
add_custom_target(MorphglassShaders DEPENDS "${MORPHGLASS_SHADER_LIBRARY}")

