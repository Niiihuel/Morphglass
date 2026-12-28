set(MORPHGLASS_METAL_SDK macosx)
set(MORPHGLASS_METAL_TARGET_FLAGS -mmacosx-version-min=14.0)
include(cmake/AppleMetal.cmake)

add_library(MorphglassAppKit Platform/AppKit/MorphglassHostView.mm Platform/AppKit/Internal/AccessibilityElement.mm Platform/AppKit/Internal/TextInputClient.mm Platform/Apple/Accessibility/AccessibilityBridge.mm Platform/Apple/Media/AVFoundationPlayer.mm Platform/Apple/Presentation/DrawableProvider.mm)
add_library(Morphglass::AppKit ALIAS MorphglassAppKit)
target_include_directories(MorphglassAppKit PUBLIC Platform/AppKit/include PRIVATE Platform/AppKit "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(MorphglassAppKit PUBLIC Morphglass::Morphglass PRIVATE MorphglassLightmorphMetal "-framework AppKit" "-framework Carbon" "-framework AVFoundation" "-framework CoreMedia" "-framework CoreVideo" "-framework IOSurface" "-framework UniformTypeIdentifiers")
target_compile_options(MorphglassAppKit PRIVATE -fobjc-arc)

include(cmake/Gallery.cmake)

if(MORPHGLASS_BUILD_TESTS)
    morphglass_add_gallery_tests(MorphglassGallery)

    add_executable(MorphglassDrawableProviderTests Tests/Platform/AppKit/DrawableProviderTests.mm Platform/Apple/Presentation/DrawableProvider.mm)
    target_include_directories(MorphglassDrawableProviderTests PRIVATE Platform/AppKit "${CMAKE_CURRENT_SOURCE_DIR}")
    target_compile_options(MorphglassDrawableProviderTests PRIVATE -fobjc-arc)
    target_link_libraries(MorphglassDrawableProviderTests PRIVATE "-framework AppKit" "-framework QuartzCore")
    add_test(NAME MorphglassDrawableProviderTests COMMAND MorphglassDrawableProviderTests)

    add_executable(MorphglassRenderThreadLayerOutputTests Tests/Platform/AppKit/RenderThreadLayerOutputTests.mm)
    target_link_libraries(MorphglassRenderThreadLayerOutputTests PRIVATE Morphglass::AppKit MorphglassLightmorphMetal "-framework AppKit")
    target_include_directories(MorphglassRenderThreadLayerOutputTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_compile_options(MorphglassRenderThreadLayerOutputTests PRIVATE -fobjc-arc)
    add_test(NAME MorphglassRenderThreadLayerOutputTests COMMAND MorphglassRenderThreadLayerOutputTests)

    add_executable(MorphglassVideoLayerTests Tests/Platform/AppKit/VideoLayerTests.mm)
    target_link_libraries(MorphglassVideoLayerTests PRIVATE Morphglass::AppKit MorphglassLightmorphMetal "-framework AppKit")
    target_include_directories(MorphglassVideoLayerTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_compile_options(MorphglassVideoLayerTests PRIVATE -fobjc-arc)
    add_dependencies(MorphglassVideoLayerTests MorphglassShaders)
    add_test(NAME MorphglassVideoLayerTests COMMAND MorphglassVideoLayerTests)

    add_executable(MorphglassTextInputTests Tests/Platform/AppKit/TextInputTests.mm)
    target_link_libraries(MorphglassTextInputTests PRIVATE Morphglass::AppKit "-framework AppKit")
    target_include_directories(MorphglassTextInputTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_compile_options(MorphglassTextInputTests PRIVATE -fobjc-arc)
    add_dependencies(MorphglassTextInputTests MorphglassShaders)
    add_test(NAME MorphglassTextInputTests COMMAND MorphglassTextInputTests)

    add_executable(MorphglassAccessibilityBridgeTests Tests/Platform/AppKit/AccessibilityBridgeTests.mm)
    target_link_libraries(MorphglassAccessibilityBridgeTests PRIVATE Morphglass::AppKit "-framework AppKit")
    target_compile_options(MorphglassAccessibilityBridgeTests PRIVATE -fobjc-arc)
    add_dependencies(MorphglassAccessibilityBridgeTests MorphglassShaders)
    add_test(NAME MorphglassAccessibilityBridgeTests COMMAND MorphglassAccessibilityBridgeTests)

    add_executable(MorphglassMediaPlayerTests Tests/Platform/MediaPlayerTests.cpp)
    target_link_libraries(MorphglassMediaPlayerTests PRIVATE Morphglass::AppKit "-framework CoreFoundation")
    target_include_directories(MorphglassMediaPlayerTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME MorphglassMediaPlayerTests
        COMMAND MorphglassMediaPlayerTests "${CMAKE_CURRENT_SOURCE_DIR}/Tests/Fixtures/Clip.mp4")
endif()

# Every application bundle here carries the system resources, as a shipping app would.
get_property(morphglassBundleCandidates DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
foreach(target IN LISTS morphglassBundleCandidates)
    get_target_property(isBundle ${target} MACOSX_BUNDLE)
    if(isBundle)
        morphglass_add_system_resources(${target})
    endif()
endforeach()
