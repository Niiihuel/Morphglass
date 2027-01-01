# Created by niihuel on 2026/12/25.
# Copyright (c) 2026 niihuel. All rights reserved.

# What KitGallery shares between the browser, Android and desktop builds: the split-view gallery with the
# scenes its pages use, and KitGallery.resources compiled into static storage, which is read in place instead
# of through a file system. Each build adds its entry point and its GalleryCanvas.
set(MORPHGLASS_GALLERY_EMBEDDED_RESOURCES "${CMAKE_CURRENT_BINARY_DIR}/Resources/KitGalleryResources.cpp")
add_custom_command(OUTPUT "${MORPHGLASS_GALLERY_EMBEDDED_RESOURCES}"
    COMMAND "${Python3_EXECUTABLE}" "${MORPHGLASS_RESOURCE_COMPILER}" "${MORPHGLASS_GALLERY_RESOURCE_MANIFEST}"
        --allow-missing-images
        --symbol kitGalleryResourceArchive
        --embed "${MORPHGLASS_GALLERY_EMBEDDED_RESOURCES}"
    DEPENDS "${MORPHGLASS_GALLERY_RESOURCE_MANIFEST}" ${MORPHGLASS_GALLERY_RESOURCE_INPUTS} "${MORPHGLASS_RESOURCE_COMPILER}"
    VERBATIM)
set(MORPHGLASS_GALLERY_SOURCES
    "${MORPHGLASS_GALLERY_EMBEDDED_RESOURCES}"
    KitGallery/Darwin/KitGalleryIOS/Gallery/GalleryListViewController.cpp
    KitGallery/Darwin/KitGalleryIOS/Gallery/GalleryListPage.cpp
    KitGallery/Darwin/KitGalleryIOS/Gallery/GalleryOverviewController.cpp
    KitGallery/Darwin/KitGalleryIOS/Gallery/GalleryPages.cpp
    KitGallery/Darwin/KitGallery/Gallery/GalleryScene.cpp
    KitGallery/Darwin/KitGallery/Gallery/Stage/GalleryStage.cpp
    KitGallery/Darwin/KitGallery/Gallery/Text/GalleryLabel.cpp
    KitGallery/Darwin/KitGallery/Gallery/Tile/GalleryTile.cpp
    KitGallery/Darwin/KitGallery/Gallery/Wallpaper/GalleryWallpaper.cpp
    KitGallery/Darwin/KitGallery/Components/Button/ButtonDemo.cpp
    KitGallery/Darwin/KitGallery/Components/TextFormatting/TextFormattingDemo.cpp
    KitGallery/Darwin/KitGallery/Components/Sheet/SheetDemo.cpp
    KitGallery/Darwin/KitGallery/Components/FontPicker/FontPickerDemo.cpp
    KitGallery/Darwin/KitGallery/Components/FilePicker/FilePickerDemo.cpp
    KitGallery/Darwin/KitGallery/Components/TextLoupe/TextLoupeDemo.cpp
    KitGallery/Darwin/KitGallery/Components/DeviceCard/DeviceCardDemo.cpp
    KitGallery/Darwin/KitGallery/Components/Welcome/WelcomeDemo.cpp
    KitGallery/Darwin/KitGallery/Components/NowPlaying/NowPlayingDemo.cpp
    KitGallery/Darwin/KitGallery/Components/Player/PlayerDemo.cpp
    KitGallery/Darwin/KitGallery/Components/GlassTransitions/GlassTransitionsDemo.cpp
    KitGallery/Darwin/KitGallery/Components/SplitViewController/SplitViewControllerDemo.cpp
    KitGallery/Darwin/KitGallery/Components/Corners/CornersDemo.cpp
    KitGallery/Darwin/KitGallery/Components/BackgroundExtension/BackgroundExtensionDemo.cpp
    KitGallery/Darwin/KitGallery/Components/ScrollEdges/ScrollEdgesDemo.cpp
    KitGallery/Darwin/KitGallery/Components/ListDragAndDrop/ListDragAndDropDemo.cpp
    KitGallery/Darwin/KitGallery/Components/MatchedGeometry/MatchedGeometryDemo.cpp
    KitGallery/Darwin/KitGallery/Components/SplitView/SplitViewDemo.cpp
    KitGallery/Darwin/KitGallery/Components/Tips/TipsDemo.cpp
    KitGallery/Darwin/KitGallery/Components/Zooming/ZoomingDemo.cpp
    KitGallery/Darwin/KitGallery/Components/ZoomTransition/ZoomTransitionDemo.cpp
    KitGallery/Darwin/KitGallery/Components/ScrollTransitions/ScrollTransitionsDemo.cpp
    KitGallery/Darwin/KitGallery/Components/Canvas/CanvasDemo.cpp
    KitGallery/Darwin/KitGallery/Components/Charts/ChartsDemo.cpp
    KitGallery/Darwin/KitGallery/Components/Animators/AnimatorsDemo.cpp
    KitGallery/Darwin/KitGallery/Components/ContentTransitions/ContentTransitionsDemo.cpp
    KitGallery/Darwin/KitGallery/Components/SymbolEffects/SymbolEffectsDemo.cpp
    KitGallery/Darwin/KitGallery/Components/Shapes/ShapesDemo.cpp
    KitGallery/Darwin/KitGallery/Components/DragAndDrop/DragAndDropDemo.cpp
    KitGallery/Darwin/KitGallery/Components/Document/DocumentDemo.cpp
    KitGallery/Darwin/KitGallery/Components/Table/TableDemo.cpp
    KitGallery/Darwin/KitGallery/Components/Interactions/InteractionsDemo.cpp
    KitGallery/Darwin/KitGallery/Components/Outline/OutlineDemo.cpp
    KitGallery/Darwin/KitGallery/Components/Form/FormDemo.cpp
    KitGallery/Darwin/KitGallery/Components/MeshGradientView/MeshGradientViewDemo.cpp
    KitGallery/Darwin/KitGallery/Components/AsyncImageView/AsyncImageViewDemo.cpp
    KitGallery/Darwin/KitGallery/Components/GridView/GridViewDemo.cpp
    KitGallery/Darwin/KitGallery/Components/SearchController/SearchControllerDemo.cpp
    KitGallery/Darwin/KitGallery/Components/ControlGroup/ControlGroupDemo.cpp
    KitGallery/Darwin/KitGallery/Components/ControlTile/ControlTileDemo.cpp
    KitGallery/Darwin/KitGallery/Components/Dock/DockDemo.cpp
    KitGallery/Darwin/KitGallery/Components/Widget/WidgetDemo.cpp
    KitGallery/Darwin/KitGallery/Components/PosterView/PosterViewDemo.cpp
    KitGallery/Darwin/KitGallery/Components/FaceScan/FaceScanDemo.cpp
    KitGallery/Darwin/KitGallery/Components/DisclosureGroup/DisclosureGroupDemo.cpp
    KitGallery/Darwin/KitGallery/Components/Gauge/GaugeDemo.cpp
    KitGallery/Darwin/KitGallery/Components/ColorWell/ColorWellDemo.cpp
    KitGallery/Darwin/KitGallery/Components/TableView/TableViewDemo.cpp
    KitGallery/Darwin/KitGallery/Components/CollectionView/CollectionViewDemo.cpp
    KitGallery/Darwin/KitGallery/Components/ContextMenu/ContextMenuDemo.cpp
    KitGallery/Darwin/KitGallery/Components/Alert/AlertDemo.cpp
    KitGallery/Darwin/KitGallery/Components/Foundation/FoundationDemo.cpp
    KitGallery/Darwin/KitGallery/Components/Navigation/NavigationDemo.cpp
    KitGallery/Darwin/KitGallery/Components/ScrollView/ScrollViewDemo.cpp
    KitGallery/Darwin/KitGallery/Components/Text/TextDemo.cpp
    KitGallery/Darwin/KitGallery/Components/TabBar/TabBarDemo.cpp
    KitGallery/Darwin/KitGallery/Components/Interactions/FlexDemo.cpp
    KitGallery/Darwin/KitGallery/Components/LiquidLens/LiquidLensDemo.cpp
    KitGallery/Darwin/KitGallery/Components/SegmentedControl/SegmentedControlDemo.cpp
    KitGallery/Darwin/KitGallery/Components/PickerView/PickerViewDemo.cpp
    KitGallery/Darwin/KitGallery/Components/RoutePicker/RoutePickerDemo.cpp
    KitGallery/Darwin/KitGallery/Components/Pointer/PointerDemo.cpp
    KitGallery/Darwin/KitGallery/Components/StackView/StackViewDemo.cpp
    KitGallery/Darwin/KitGallery/Components/PageViewController/PageViewControllerDemo.cpp
    KitGallery/Darwin/KitGallery/Components/TabBarController/TabBarControllerDemo.cpp
    KitGallery/Darwin/KitGallery/Components/RefreshControl/RefreshControlDemo.cpp
    KitGallery/Darwin/KitGallery/Components/CalendarView/CalendarViewDemo.cpp
    KitGallery/Darwin/KitGallery/Components/Toolbar/ToolbarDemo.cpp
    KitGallery/Darwin/KitGallery/Components/DatePicker/DatePickerDemo.cpp
    KitGallery/Darwin/KitGallery/Components/ContentUnavailable/ContentUnavailableDemo.cpp
    KitGallery/Darwin/KitGallery/Components/Popover/PopoverDemo.cpp
)

# Uses every page of the gallery that <library> holds.
function(morphglass_add_gallery_tests library)
    add_executable(MorphglassGalleryTests Tests/Gallery/GalleryTests.cpp)
    target_include_directories(MorphglassGalleryTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_link_libraries(MorphglassGalleryTests PRIVATE ${library})
    if(APPLE)
        # The library leaves the resources to the application's bundle, which the tests do not have.
        target_sources(MorphglassGalleryTests PRIVATE "${MORPHGLASS_GALLERY_EMBEDDED_RESOURCES}")
    endif()
    morphglass_add_system_resources(MorphglassGalleryTests)
    foreach(first RANGE 0 70 10)
        math(EXPR end "${first} + 10")
        add_test(NAME MorphglassGallery${first}Tests COMMAND MorphglassGalleryTests ${first} ${end})
        # An application may lack the file with the symbols: components show without them.
        add_test(NAME MorphglassGalleryWithoutSymbols${first}Tests COMMAND MorphglassGalleryTests ${first} ${end})
        set_tests_properties(MorphglassGalleryWithoutSymbols${first}Tests PROPERTIES
            ENVIRONMENT "MORPHGLASS_RESOURCES_PATH=${CMAKE_CURRENT_BINARY_DIR}/None.resources"
        )
    endforeach()
endfunction()

# The galleries of macOS and iOS link the pages as a library, and have the resources as a file.
if(APPLE)
    list(REMOVE_ITEM MORPHGLASS_GALLERY_SOURCES "${MORPHGLASS_GALLERY_EMBEDDED_RESOURCES}")
    add_library(MorphglassGallery STATIC
        KitGallery/Darwin/KitGallery/Gallery/Drawing/GalleryCanvas.mm
        ${MORPHGLASS_GALLERY_SOURCES}
    )
    target_include_directories(MorphglassGallery PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_compile_options(MorphglassGallery PRIVATE $<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>)
    target_link_libraries(MorphglassGallery PUBLIC Morphglass::Morphglass)
endif()
