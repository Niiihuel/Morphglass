# Created by ktiays on 2026/9/19.
# Copyright (c) 2026 ktiays. All rights reserved.

cmake_minimum_required(VERSION 3.20)
project(UIKit VERSION 0.1.0 LANGUAGES CXX)

set(UIUI_IPR_DEFAULT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/External/IPR")
set(UIUI_IPR_SOURCE_DIR "${UIUI_IPR_DEFAULT_DIR}" CACHE PATH
    "IPR source checkout (defaults to External/IPR, fetched automatically)")
set(UIUI_IPR_GIT_REPOSITORY "https://github.com/ktiays/IPR.git" CACHE STRING
    "Git repository used to fetch IPR")
# The commit Patches/IPR applies to; script/fetch_ipr.py names the same one.
set(UIUI_IPR_GIT_TAG "76ece46c9291313af4d88670a339e20ab226c6bd" CACHE STRING
    "Git branch, tag, or commit used to fetch IPR")
option(UIUI_FETCH_IPR "Automatically fetch IPR into External/IPR when absent" ON)

option(UIUI_BUILD_SDL "Build the desktop host for Linux and Windows, over SDL 3 and Vulkan" OFF)
if(UIUI_BUILD_SDL)
    set(IPR_VULKAN ON)
endif()

if(NOT UIUI_IPR_SOURCE_DIR)
    set(UIUI_IPR_SOURCE_DIR "${UIUI_IPR_DEFAULT_DIR}")
endif()

if(NOT TARGET IPRCore)
    get_filename_component(UIUI_IPR_SOURCE_ABS "${UIUI_IPR_SOURCE_DIR}" ABSOLUTE)
    get_filename_component(UIUI_IPR_DEFAULT_ABS "${UIUI_IPR_DEFAULT_DIR}" ABSOLUTE)
    if(NOT EXISTS "${UIUI_IPR_SOURCE_ABS}/CMakeLists.txt")
        if(UIUI_FETCH_IPR AND UIUI_IPR_SOURCE_ABS STREQUAL UIUI_IPR_DEFAULT_ABS)
            find_package(Python3 REQUIRED COMPONENTS Interpreter)
            message(STATUS "Fetching IPR (${UIUI_IPR_GIT_TAG}) into ${UIUI_IPR_SOURCE_ABS}...")
            execute_process(
                COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/script/fetch_ipr.py"
                    --dest "${UIUI_IPR_SOURCE_ABS}"
                    --repo "${UIUI_IPR_GIT_REPOSITORY}"
                    --ref "${UIUI_IPR_GIT_TAG}"
                RESULT_VARIABLE UIUI_FETCH_IPR_RESULT
            )
            if(NOT UIUI_FETCH_IPR_RESULT EQUAL 0)
                message(FATAL_ERROR
                    "Failed to fetch IPR from ${UIUI_IPR_GIT_REPOSITORY} (${UIUI_IPR_GIT_TAG}). "
                    "Set UIUI_IPR_SOURCE_DIR to an existing IPR checkout or check network access.")
            endif()
        else()
            message(FATAL_ERROR
                "IPR checkout not found at ${UIUI_IPR_SOURCE_ABS}. "
                "Run `python3 script/fetch_ipr.py` or set UIUI_IPR_SOURCE_DIR to an existing IPR checkout.")
        endif()
    endif()
    if(WIN32)
        # The C library keeps M_PI and M_E to itself otherwise, and names min and max as macros.
        add_compile_definitions(_USE_MATH_DEFINES NOMINMAX)
    endif()
    # IPR is a dependency here and is excluded from the default build, so its test executables
    # would be listed by CTest without being built. IPR's tests run from IPR's own build tree.
    set(BUILD_TESTING OFF)
    add_subdirectory("${UIUI_IPR_SOURCE_ABS}" "${CMAKE_CURRENT_BINARY_DIR}/IPR" EXCLUDE_FROM_ALL)
    unset(BUILD_TESTING)
elseif(NOT EXISTS "${UIUI_IPR_SOURCE_DIR}/CMakeLists.txt")
    get_target_property(UIUI_EXISTING_IPR_SOURCE_DIR IPRCore SOURCE_DIR)
    if(UIUI_EXISTING_IPR_SOURCE_DIR)
        set(UIUI_IPR_SOURCE_DIR "${UIUI_EXISTING_IPR_SOURCE_DIR}")
    endif()
endif()

# The tests are native executables; the browser build has none.
set(UIUI_TESTS_DEFAULT ON)
if(EMSCRIPTEN)
    set(UIUI_TESTS_DEFAULT OFF)
endif()

# Typeset is UiUi's text engine, a separate module with no UI dependency.
if(NOT TARGET Typeset)
    option(UIUI_BUILD_TESTS "Build UiUi tests" ${UIUI_TESTS_DEFAULT})
    set(TYPESET_BUILD_TESTS ${UIUI_BUILD_TESTS} CACHE BOOL "Build Typeset tests" FORCE)
    add_subdirectory(Typeset)
endif()

add_library(UiUi
    Source/Colors/Color.cpp
    Source/Colors/Internal/ControlColors.cpp
    Source/Colors/Internal/SystemColors.cpp
    Source/Traits/TraitCollection.cpp
    Source/Traits/Internal/FallbackEnvironment.cpp
    Source/Text/Font/Font.cpp
    Source/Text/Font/Internal/TextStyleTable.cpp
    Source/Text/AttributedString/AttributedString.cpp
    Source/Text/StringLayout/StringLayout.cpp
    Source/Text/TextEditing/TextEditor.cpp
    Source/Text/TextEditing/TextSelection.cpp
    Source/Configuration/BehaviorSettings/BehaviorSettings.cpp
    Source/Images/Image.cpp
    Source/Images/ImageConfiguration.cpp
    Source/Images/Internal/SymbolImage.cpp
    Source/Images/Internal/TintedImageSource.cpp
    Source/Images/Internal/HorizontallyFlippedImageSource.cpp
    Source/Images/Internal/VectorGlyphImageSource.cpp
    Source/Resources/ResourceBundle.cpp
    Source/Resources/Internal/ResourceArchive.cpp
    Source/Views/EncodedContentView/EncodedContentView.cpp
    Source/Views/ImageView/ImageView.cpp
    Source/Views/ImageView/Internal/ImageContentLayout.cpp
    Source/Views/Label/Label.cpp
    Source/Views/BackgroundConfiguration/BackgroundConfiguration.cpp
    Source/Views/BackgroundConfiguration/Internal/SystemBackgroundView.cpp
    Source/Views/CollectionViewList/Internal/ListLayoutSection.cpp
    Source/Views/CollectionViewList/Internal/ListBackgroundView.cpp
    Source/Views/CollectionViewList/Internal/ListSeparatorView.cpp
    Source/Views/ListContent/ListContentConfiguration.cpp
    Source/Views/ListContent/ListContentView.cpp
    Source/Views/CollectionViewListCell/CellAccessory.cpp
    Source/Views/CollectionViewListCell/CollectionViewListCell.cpp
    Source/Views/CollectionViewListCell/Internal/AccessoryView.cpp
    Source/Application/Application.cpp
    Source/Application/Pasteboard.cpp
    Source/Application/Internal/GlobalState.cpp
    Source/Application/Window.cpp
    Source/Application/WindowScene.cpp
    Source/Events/Responder.cpp
    Source/Events/Event.cpp
    Source/Events/EventDispatcher.cpp
    Source/Events/Internal/TouchesEvent/TouchesEvent.cpp
    Source/Events/Internal/HoverEvent/HoverEvent.cpp
    Source/Events/Internal/ScrollEvent/ScrollEvent.cpp
    Source/Events/Internal/TransformEvent/TransformEvent.cpp
    Source/Events/Timer/Timer.cpp
    Source/Gestures/HoverGestureRecognizer/HoverGestureRecognizer.cpp
    Source/Gestures/ScreenEdgePanGestureRecognizer/ScreenEdgePanGestureRecognizer.cpp
    Source/Gestures/ScreenEdgePanGestureRecognizer/Internal/GestureFeature.cpp
    Source/Gestures/GestureRecognizer.cpp
    Source/Gestures/TapGestureRecognizer/TapGestureRecognizer.cpp
    Source/Gestures/SwipeGestureRecognizer/SwipeGestureRecognizer.cpp
    Source/Gestures/PanGestureRecognizer/PanGestureRecognizer.cpp
    Source/Gestures/LongPressGestureRecognizer/LongPressGestureRecognizer.cpp
    Source/Gestures/PinchGestureRecognizer/PinchGestureRecognizer.cpp
    Source/Gestures/RotationGestureRecognizer/RotationGestureRecognizer.cpp
    Source/Gestures/ContinuousSelectionGestureRecognizer/ContinuousSelectionGestureRecognizer.cpp
    Source/Gestures/Internal/GestureEnvironment.cpp
    Source/Gestures/Internal/GestureDelayedEventComponentDispatcher/GestureDelayedEventComponentDispatcher.cpp
    Source/Gestures/Internal/GestureNode/GestureNode.cpp
    Source/Gestures/Internal/GestureNodeCoordinator/GestureNodeCoordinator.cpp
    Source/Animation/ViewAnimation/ViewAnimation.cpp
    Source/Animation/Spring.cpp
    Source/Interactions/Interaction.cpp
    Source/Feedback/FeedbackGenerator/FeedbackGenerator.cpp
    Source/Feedback/ImpactFeedbackGenerator/ImpactFeedbackGenerator.cpp
    Source/Feedback/SelectionFeedbackGenerator/SelectionFeedbackGenerator.cpp
    Source/Feedback/NotificationFeedbackGenerator/NotificationFeedbackGenerator.cpp
    Source/Feedback/CanvasFeedbackGenerator/CanvasFeedbackGenerator.cpp
    Source/Feedback/ClickFeedbackGenerator/ClickFeedbackGenerator.cpp
    Source/Interactions/FlexInteraction/FlexInteraction.cpp
    Source/Interactions/FlexInteraction/FlexPanGestureRecognizer.cpp
    Source/Animation/VelocityIntegrator/VelocityIntegrator.cpp
    Source/Interactions/FlexInteraction/FlexAnimation.cpp
    Source/Controllers/ViewController/ViewController.cpp
    Source/Controllers/ViewController/ViewControllerTransition.cpp
    Source/Controllers/Transition/TransitionContext.cpp
    Source/Controllers/Transition/TransitionCoordinator.cpp
    Source/Controllers/Transition/PercentDrivenInteractiveTransition.cpp
    Source/Controllers/Transition/Internal/TransitionView.cpp
    Source/Controllers/Transition/Internal/DefaultTransitionAnimator.cpp
    Source/Controllers/Presentation/PresentationController.cpp
    Source/Controllers/Presentation/SheetPresentationController.cpp
    Source/Controllers/Presentation/PopoverPresentationController.cpp
    Source/Controllers/Presentation/Internal/SheetLayout.cpp
    Source/Controllers/AlertController/AlertController.cpp
    Source/Controllers/RoutePickerController/RoutePickerController.cpp
    Source/Controllers/PageViewController/PageViewController.cpp
    Source/Controllers/TabBarController/Tab.cpp
    Source/Controllers/TabBarController/TabBarController.cpp
    Source/Controllers/TabBarController/Internal/MoreController.cpp
    Source/Controllers/TabBarController/Internal/SidebarMorph.cpp
    Source/Controllers/TabBarController/Internal/TabItemContent.cpp
    Source/Text/CalendarLocale/CalendarLocale.cpp
    Source/Controllers/CollectionViewController/CollectionViewController.cpp
    Source/Controllers/NavigationController/NavigationController.cpp
    Source/Controllers/SplitViewController/SplitViewController.cpp
    Source/Controllers/NavigationController/Internal/NavigationTransitionAnimator.cpp
    Source/Controllers/NavigationController/Internal/ParallaxDimmingView.cpp
    Source/Controllers/NavigationController/Internal/ParallaxTransitionCardView.cpp
    Source/Controllers/NavigationController/Internal/VisualEffectBackdropView.cpp
    Source/Controllers/NavigationController/Internal/LargeTitleView.cpp
    Source/Controllers/NavigationController/Internal/NavigationInteractionController.cpp
    Source/Controllers/NavigationController/Internal/NavigationPopGestureRecognizer.cpp
    Source/Controllers/NavigationController/Internal/NavigationContentPopGestureRecognizer.cpp
    Source/Animation/Morph/MorphAnimationSettings/MorphAnimationSettings.cpp
    Source/Animation/Morph/MagicMorphLayer/MagicMorphLayer.cpp
    Source/Animation/Morph/LiquidMorphAnimation/LiquidMorphAnimation.cpp
    Source/Glass/GlassMaterialProvider/GlassMaterialProvider.cpp
    Source/Interactions/PassthroughScrollInteraction/PassthroughScrollGestureRecognizer.cpp
    Source/Interactions/PassthroughScrollInteraction/PassthroughGateGestureRecognizer.cpp
    Source/Interactions/PassthroughScrollInteraction/PassthroughScrollInteraction.cpp
    Source/Interactions/TargetedPreview/TargetedPreview.cpp
    Source/Interactions/PointerInteraction/PointerShape.cpp
    Source/Interactions/PointerInteraction/PointerEffect.cpp
    Source/Interactions/PointerInteraction/PointerStyle.cpp
    Source/Interactions/PointerInteraction/PointerRegion.cpp
    Source/Interactions/PointerInteraction/PointerInteraction.cpp
    Source/Interactions/PointerInteraction/Internal/PointerInteractionHoverDriver/PointerInteractionHoverDriver.cpp
    Source/Interactions/PointerInteraction/Internal/PointerInteractionHoverGestureRecognizer/PointerInteractionHoverGestureRecognizer.cpp
    Source/Interactions/PointerInteraction/Internal/PointerInteractionPressGestureRecognizer/PointerInteractionPressGestureRecognizer.cpp
    Source/Interactions/PointerInteraction/Internal/ContentEffectManager/ContentEffectManager.cpp
    Source/Interactions/PointerInteraction/Internal/PointerContentEffect/PointerContentEffect.cpp
    Source/Interactions/PointerInteraction/Internal/PointerEffectPlatterView/PointerEffectPlatterView.cpp
    Source/Interactions/PointerInteraction/Internal/PointerArbiter/PointerArbiter.cpp
    Source/Interactions/PointerInteraction/Internal/DrawnPointerView/DrawnPointerView.cpp
    Source/Glass/GlassLayers/GlassLayers.cpp
    Source/Glass/GlassContainerResolver.cpp
    Source/Glass/GlassGroupView/GlassGroupView.cpp
    Source/Menus/MenuElement/MenuElement.cpp
    Source/Menus/Action/Action.cpp
    Source/Menus/Menu/Menu.cpp
    Source/Menus/DeferredMenuElement/DeferredMenuElement.cpp
    Source/Menus/ContextMenu/Internal/ListView.cpp
    Source/Menus/ContextMenu/Internal/SymbolFallback.cpp
    Source/Menus/ContextMenu/Internal/ContextMenuFlocker/ContextMenuFlocker.cpp
    Source/Menus/ContextMenu/Internal/ContextMenuLayoutArbiter/ContextMenuLayoutArbiter.cpp
    Source/Menus/ContextMenu/Internal/ContextMenuPanController/ContextMenuPanController.cpp
    Source/Menus/ContextMenu/Internal/ContextMenuView.cpp
    Source/Menus/ContextMenu/Internal/LiquidMorph/LiquidMorphAnimationContext/LiquidMorphAnimationContext.cpp
    Source/Menus/ContextMenu/Internal/LiquidMorph/MorphAnimationContainerView/MorphAnimationContainerView.cpp
    Source/Menus/ContextMenu/Internal/LiquidMorph/ReparentingView/ReparentingView.cpp
    Source/Menus/ContextMenu/Internal/LiquidMorph/SourceMorph/SourceMorph.cpp
    Source/Menus/ContextMenu/Internal/SelectionDelayGestureRecognizer.cpp
    Source/Menus/ContextMenu/Internal/ActionScrubbingHandoffGestureRecognizer/ActionScrubbingHandoffGestureRecognizer.cpp
    Source/Menus/ContextMenuConfiguration/ContextMenuConfiguration.cpp
    Source/Menus/ContextMenuInteraction/Internal/GravityWellEffect/GravityWellEffect.cpp
    Source/Menus/ContextMenuInteraction/Internal/LongPressTimeoutClickInteractionDriver/LongPressTimeoutClickInteractionDriver.cpp
    Source/Menus/ContextMenuInteraction/Internal/MorphingPlatterView/MorphingPlatterView.cpp
    Source/Menus/ContextMenuInteraction/Internal/TouchDurationObservingGestureRecognizer/TouchDurationObservingGestureRecognizer.cpp
    Source/Menus/ContextMenuInteraction/ContextMenuInteraction.cpp
    Source/Menus/ContextMenuInteraction/Internal/ClickPresentationInteraction/ClickPresentationInteraction.cpp
    Source/Menus/ContextMenuInteraction/Internal/ContextualMenuGestureRecognizer/ContextualMenuGestureRecognizer.cpp
    Source/Menus/ContextMenuInteraction/Internal/SecondaryClickDriverGestureRecognizer/SecondaryClickDriverGestureRecognizer.cpp
    Source/Menus/ContextMenuInteraction/Internal/SecondaryClickClickInteractionDriver/SecondaryClickClickInteractionDriver.cpp
    Source/Menus/ContextMenuInteraction/Internal/VariableGestureContextMenuInteraction/VariableGestureContextMenuInteraction.cpp
    Source/Views/BarButtonItem/BarButtonItem.cpp
    Source/Views/NavigationItem/NavigationItem.cpp
    Source/Views/NavigationBar/NavigationBar.cpp
    Source/Views/NavigationBar/Internal/ContentView.cpp
    Source/Views/NavigationBar/Internal/PlatterContainerView.cpp
    Source/Views/NavigationBar/Internal/PlatformGlassInteractionView.cpp
    Source/Views/NavigationBar/Internal/GlassItemID.cpp
    Source/Views/NavigationBar/Internal/LargeTitlePresentation.cpp
    Source/Views/NavigationBar/Internal/ItemButton.cpp
    Source/Views/View/View.cpp
    Source/Views/View/MultiLayer.cpp
    Source/Views/View/MonochromaticTreatment.cpp
    Source/Views/Control/Control.cpp
    Source/Views/Button/Button.cpp
    Source/Views/Button/ButtonMenu.cpp
    Source/Views/Button/Internal/Text.cpp
    Source/Views/Button/Internal/ContentTransition.cpp
    Source/Views/TabBar/TabBar.cpp
    Source/Views/TabBar/Internal/ContentView.cpp
    Source/Views/TabBar/Internal/ItemView.cpp
    Source/Views/ScrollView/ScrollView.cpp
    Source/Views/SearchBar/SearchBar.cpp
    Source/Views/ScrollView/ScrollEdgeEffect.cpp
    Source/Views/ScrollView/Internal/ScrollPhysics.cpp
    Source/Views/ScrollView/Internal/ScrollViewPanGestureRecognizer.cpp
    Source/Views/ScrollView/Internal/ScrollViewDelayedTouchesBeganGestureRecognizer.cpp
    Source/Views/ScrollView/Internal/ScrollViewKnobLongPressGestureRecognizer.cpp
    Source/Views/ScrollView/Internal/ScrollIndicatorView.cpp
    Source/Views/ScrollView/Internal/ScrollEdgeEffectView.cpp
    Source/Views/ScrollView/Internal/ScrollPocketMaskImage.cpp
    Source/Views/CollectionViewList/Internal/SwipeActionButtonView/SwipeActionButtonView.cpp
    Source/Views/CollectionViewList/Internal/SwipeActionController/SwipeActionController.cpp
    Source/Views/CollectionViewList/Internal/SwipeActionPanGestureRecognizer/SwipeActionPanGestureRecognizer.cpp
    Source/Views/CollectionViewList/Internal/SwipeDismissalGestureRecognizer/SwipeDismissalGestureRecognizer.cpp
    Source/Views/CollectionView/Internal/CollectionViewContextMenuInteraction/CollectionViewContextMenuInteraction.cpp
    Source/Views/CollectionView/CollectionView.cpp
    Source/Views/ContentUnavailable/ContentUnavailableConfiguration.cpp
    Source/Views/ContentUnavailable/ContentUnavailableView.cpp
    Source/Controllers/FontPickerViewController/FontPickerViewController.cpp
    Source/Controllers/TextFormattingViewController/TextFormattingViewController.cpp
    Source/Interactions/ColorSampler/ColorSampler.cpp
    Source/Interactions/TextLoupeSession/TextLoupeSession.cpp
    Source/Views/BackgroundExtensionView/BackgroundExtensionView.cpp
    Source/Interactions/ScrollEdgeElementContainerInteraction/ScrollEdgeElementContainerInteraction.cpp
    Source/Views/CollectionView/CollectionViewDragAndDrop.cpp
    Source/Animation/MatchedGeometry.cpp
    Source/Views/SplitView/SplitView.cpp
    Source/Controllers/TipPopoverController/TipPopoverController.cpp
    Source/Views/TipView/TipView.cpp
    Source/Tips/Tip.cpp
    Source/Views/Switch/Internal/CheckboxVisualElement.cpp
    Source/Controllers/Transition/Internal/ZoomTransitionAnimator.cpp
    Source/Interactions/ScrollTransition/ScrollTransitionInteraction.cpp
    Source/Views/TimelineView/TimelineView.cpp
    Source/Views/Canvas/Canvas.cpp
    Source/Views/Canvas/Internal/CanvasGroup.cpp
    Source/Views/ShapeView/PathDrawing.cpp
    Source/Interactions/PhaseAnimator/PhaseAnimator.cpp
    Source/Interactions/KeyframeAnimator/KeyframeAnimator.cpp
    Source/Animation/KeyframeTrack.cpp
    Source/Animation/PropertyAnimator.cpp
    Source/Animation/Animation.cpp
    Source/Views/Label/Internal/TextTransition.cpp
    Source/Views/ImageView/Internal/SymbolEffectPlayer.cpp
    Source/Images/SymbolEffect.cpp
    Source/Views/ShapeView/ShapeView.cpp
    Source/Views/ShapeView/Shape.cpp
    Source/Views/ShapeView/PathMeasure.cpp
    Source/Views/GradientView/GradientView.cpp
    Source/Colors/Internal/GradientDrawing.cpp
    Source/Colors/Gradient.cpp
    Source/Interactions/LargeContentViewerInteraction/LargeContentViewerInteraction.cpp
    Source/Views/BarButtonItem/BarButtonItemGroup.cpp
    Source/Interactions/DropInteraction/Internal/DropTracker.cpp
    Source/Interactions/DragInteraction/Internal/DragPreviewView.cpp
    Source/Interactions/DragInteraction/DragInteraction.cpp
    Source/Interactions/DragSession/DragSession.cpp
    Source/Views/CollectionView/CollectionViewFocus.cpp
    Source/Events/FocusSystem/FocusSystem.cpp
    Source/Text/TextEditing/TextSearch.cpp
    Source/Interactions/FindInteraction/FindInteraction.cpp
    Source/Views/NavigationTitleControl/NavigationTitleControl.cpp
    Source/Controllers/ActivityViewController/ActivityViewController.cpp
    Source/Events/KeyCommand/KeyCommand.cpp
    Source/Events/UndoManager/UndoManager.cpp
    Source/Controllers/InspectorController/InspectorController.cpp
    Source/Views/Table/Table.cpp
    Source/Views/OutlineView/OutlineView.cpp
    Source/Interactions/ToolTipInteraction/ToolTipInteraction.cpp
    Source/Interactions/EditMenuInteraction/EditMenuInteraction.cpp
    Source/Views/Form/Form.cpp
    Source/Views/Picker/Picker.cpp
    Source/Views/ContentConfiguration/HostingConfiguration.cpp
    Source/Views/MeshGradientView/MeshGradientView.cpp
    Source/Views/AsyncImageView/AsyncImageView.cpp
    Source/Views/LabeledContent/LabeledContent.cpp
    Source/Views/ViewThatFits/ViewThatFits.cpp
    Source/Views/GridView/GridView.cpp
    Source/Controllers/SearchController/SearchController.cpp
    Source/Views/SearchTextField/SearchTextField.cpp
    Source/Views/PasteControl/PasteControl.cpp
    Source/Views/Link/Link.cpp
    Source/Views/ControlGroup/ControlGroup.cpp
    Source/Views/GroupBox/GroupBox.cpp
    Source/Views/DisclosureGroup/DisclosureGroup.cpp
    Source/Views/Gauge/Gauge.cpp
    Source/Views/ColorWell/ColorWell.cpp
    Source/Controllers/ColorPickerViewController/Internal/ColorViews.cpp
    Source/Controllers/ColorPickerViewController/ColorPickerViewController.cpp
    Source/Controllers/TableViewController/TableViewController.cpp
    Source/Views/TableView/Internal/IndexView.cpp
    Source/Views/TableView/TableViewCell.cpp
    Source/Views/TableView/TableView.cpp
    Source/Views/CollectionView/CollectionViewUpdates.cpp
    Source/Views/CollectionView/CollectionViewSelection.cpp
    Source/Views/CollectionView/CollectionViewPrefetching.cpp
    Source/Views/CollectionView/CollectionViewTransitions.cpp
    Source/Views/CollectionView/CollectionViewLayout.cpp
    Source/Views/CollectionView/CollectionViewLayoutAttributes.cpp
    Source/Views/CollectionView/CollectionReusableView.cpp
    Source/Views/CollectionView/CollectionViewCell.cpp
    Source/Views/CollectionView/Internal/CollectionViewData.cpp
    Source/Views/CollectionView/Internal/CollectionViewUpdate.cpp
    Source/Views/CollectionView/Internal/SubviewManager.cpp
    Source/Views/CollectionView/Internal/OrthogonalScrollerSectionController.cpp
    Source/Views/CollectionViewCompositionalLayout/CollectionLayoutModel.cpp
    Source/Views/CollectionViewCompositionalLayout/CollectionViewCompositionalLayout.cpp
    Source/Views/CollectionViewCompositionalLayout/Internal/CompositionalLayoutSolver.cpp
    Source/Views/CollectionViewCompositionalLayout/Internal/ItemSolver.cpp
    Source/Views/CollectionViewDiffableDataSource/DiffableDataSourceState.cpp
    Source/Views/CollectionViewDiffableDataSource/DiffableDataSourceImpl.cpp
    Source/Views/CollectionViewFlowLayout/CollectionViewFlowLayout.cpp
    Source/Views/CollectionViewFlowLayout/Internal/FlowLayoutInfo.cpp
    Source/Views/Switch/Switch.cpp
    Source/Views/Switch/Internal/SwitchModernVisualElement.cpp
    Source/Views/Switch/Internal/SwitchMVEGestureTrackingSession.cpp
    Source/Views/SegmentedControl/SegmentedControl.cpp
    Source/Views/SegmentedControl/Internal/ContentView.cpp
    Source/Views/SegmentedControl/Internal/SegmentLabel.cpp
    Source/Views/SegmentedControl/Internal/SegmentView.cpp
    Source/Views/LiquidLens/LiquidLensView.cpp
    Source/Views/LiquidLens/Internal/MaterialView.cpp
    Source/Views/LiquidLens/Internal/MaterialUtilities.cpp
    Source/Views/TabBar/Internal/MaterialUtilities.cpp
    Source/VisualEffects/BlurEffect.cpp
    Source/VisualEffects/VibrancyEffect.cpp
    Source/VisualEffects/GlassEffect.cpp
    Source/VisualEffects/GlassContainerEffect.cpp
    Source/Views/VisualEffectView/SidebarMaterial.cpp
    Source/Views/VisualEffectView/VisualEffectView.cpp
    Source/Views/Slider/Slider.cpp
    Source/Views/StackView/StackView.cpp
    Source/Views/Slider/Internal/SliderGlassVisualElement.cpp
    Source/Views/ProgressView/ProgressView.cpp
    Source/Views/ActivityIndicatorView/ActivityIndicatorView.cpp
    Source/Views/PickerView/PickerView.cpp
    Source/Views/PickerView/Internal/PickerWheel.cpp
    Source/Views/Stepper/Stepper.cpp
    Source/Views/RefreshControl/RefreshControl.cpp
    Source/Views/Toolbar/Toolbar.cpp
    Source/Views/CalendarView/CalendarView.cpp
    Source/Views/CalendarView/Internal/MonthView.cpp
    Source/Views/DatePicker/DatePicker.cpp
    Source/Views/DatePicker/Internal/Compact.cpp
    Source/Views/DatePicker/Internal/Inline.cpp
    Source/Views/DatePicker/Internal/Wheels.cpp
    Source/Views/TextField/TextField.cpp
    Source/Views/TextView/TextView.cpp
    Source/Views/Stepper/Internal/StepperHorizontalVisualElement.cpp
    Source/Views/PageControl/PageControl.cpp
    Source/Views/HomeGrabber/LumaDodgePillView.cpp
    Source/Views/HomeGrabber/HomeGrabberView.cpp
)
include(cmake/Resources.cmake)
if(APPLE)
    enable_language(OBJCXX)
    if(CMAKE_SYSTEM_NAME STREQUAL "iOS")
        target_link_libraries(UiUi PRIVATE "-framework UIKit")
    else()
        target_link_libraries(UiUi PRIVATE "-framework AppKit")
    endif()
    target_sources(UiUi PRIVATE
        Platform/Apple/Application/DefaultWritingDirection.mm
        Platform/Apple/Images/ImageDecoder.mm
        Platform/Apple/Images/PathRasterizer.mm
        Platform/Apple/Resources/ResourceLocation.mm
    )
    set_source_files_properties(Platform/Apple/Application/DefaultWritingDirection.mm Platform/Apple/Images/PathRasterizer.mm Platform/Apple/Resources/ResourceLocation.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
    set_source_files_properties(Platform/Apple/Images/ImageDecoder.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
    target_link_libraries(UiUi PRIVATE "-framework Foundation" "-framework CoreGraphics" "-framework ImageIO")
elseif(ANDROID)
    target_sources(UiUi PRIVATE
        Platform/Android/Internal/AndroidGraphicsBridge.cpp
        Platform/Android/Application/DefaultWritingDirection.cpp
        Platform/Android/Images/ImageDecoder.cpp
        Platform/Android/Images/PathRasterizer.cpp
        Platform/Android/Resources/ResourceLocation.cpp
    )
    target_link_libraries(UiUi PRIVATE android dl jnigraphics)
elseif(EMSCRIPTEN)
    # The browser build (cmake/Web.cmake): vector glyphs through the 2D canvas, images through the
    # Emscripten SDK's stb_image, resources from the module's file system.
    target_sources(UiUi PRIVATE
        Source/Application/Internal/UnsupportedDefaultWritingDirection.cpp
        Platform/Web/Images/ImageDecoder.cpp
        Platform/Web/Images/PathRasterizer.cpp
        Platform/Web/Resources/ResourceLocation.cpp
    )
    set_source_files_properties(Platform/Web/Images/ImageDecoder.cpp PROPERTIES
        INCLUDE_DIRECTORIES "${EMSCRIPTEN_ROOT_PATH}/third_party"
        COMPILE_OPTIONS "$<$<NOT:$<CONFIG:Debug>>:-O2>")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    # Vector glyphs through Cairo, which Typeset finds with Pango, and images through stb_image, as in the
    # browser build.
    target_sources(UiUi PRIVATE
        Platform/Linux/Application/DefaultWritingDirection.cpp
        Platform/Linux/Images/PathRasterizer.cpp
        Platform/Web/Images/ImageDecoder.cpp
        Platform/Android/Resources/ResourceLocation.cpp
    )
    set_source_files_properties(Platform/Web/Images/ImageDecoder.cpp PROPERTIES
        INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/ThirdParty/stb")
    target_link_libraries(UiUi PRIVATE PkgConfig::PANGOCAIRO)
else()
    target_sources(UiUi PRIVATE
        Source/Application/Internal/UnsupportedDefaultWritingDirection.cpp
        Source/Images/Internal/UnsupportedImageDecoder.cpp
        Source/Images/Internal/UnsupportedPathRasterizer.cpp
        Source/Resources/Internal/UnsupportedResourceLocation.cpp
    )
    set(UIUI_LACKS_TEXT ON)
endif()

# Preserve scalar floating-point evaluation order in Spring, ViewAnimation, ScrollPhysics, and
# ScrollPocketMaskImage so expressions are not contracted into fused multiply-add instructions.
set_source_files_properties(Source/Animation/Spring.cpp Source/Animation/ViewAnimation/ViewAnimation.cpp Source/Views/ScrollView/Internal/ScrollPhysics.cpp Source/Views/ScrollView/Internal/ScrollPocketMaskImage.cpp PROPERTIES
    COMPILE_OPTIONS "$<$<CXX_COMPILER_ID:Clang,AppleClang,GNU>:-ffp-contract=off>"
)
add_library(UiUi::UiUi ALIAS UiUi)
target_compile_features(UiUi PUBLIC cxx_std_20)
target_include_directories(UiUi PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include" PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(UiUi PUBLIC IPRCore Typeset::Typeset)
if(EMSCRIPTEN)
    set(UIUI_POSITION_INDEPENDENT_CODE OFF)
else()
    set(UIUI_POSITION_INDEPENDENT_CODE ON)
endif()
set_target_properties(UiUi PROPERTIES
    CXX_EXTENSIONS OFF
    POSITION_INDEPENDENT_CODE ${UIUI_POSITION_INDEPENDENT_CODE}
)

option(UIUI_BUILD_TESTS "Build UiUi tests" ${UIUI_TESTS_DEFAULT})
if(UIUI_BUILD_TESTS)
    enable_testing()
    add_executable(UiUiViewAnimationTests Tests/Animation/ViewAnimation/ViewAnimationTests.cpp)
    target_link_libraries(UiUiViewAnimationTests PRIVATE UiUi::UiUi)
    target_include_directories(UiUiViewAnimationTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME UiUiViewAnimationTests COMMAND UiUiViewAnimationTests)
    add_executable(UiUiTextTests Tests/Text/TextTests.cpp)
    target_link_libraries(UiUiTextTests PRIVATE UiUi::UiUi)
    target_include_directories(UiUiTextTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME UiUiTextTests COMMAND UiUiTextTests)
    add_executable(UiUiImageTests Tests/Images/ImageTests.cpp)
    target_link_libraries(UiUiImageTests PRIVATE UiUi::UiUi)
    target_include_directories(UiUiImageTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME UiUiImageTests COMMAND UiUiImageTests)
    add_executable(UiUiSymbolImageTests Tests/Images/SymbolImageTests.cpp)
    target_link_libraries(UiUiSymbolImageTests PRIVATE UiUi::UiUi)
    target_include_directories(UiUiSymbolImageTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_compile_definitions(UiUiSymbolImageTests PRIVATE UIUI_TESTS_EXPECT_SYSTEM_RESOURCES=$<BOOL:${UIUI_BUILD_SYSTEM_RESOURCES}>)
    add_test(NAME UiUiSymbolImageTests COMMAND UiUiSymbolImageTests)
    add_executable(UiUiResourceBundleTests Tests/Resources/ResourceBundleTests.cpp)
    target_link_libraries(UiUiResourceBundleTests PRIVATE UiUi::UiUi)
    target_include_directories(UiUiResourceBundleTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_compile_definitions(UiUiResourceBundleTests PRIVATE UIUI_TESTS_EXPECT_SYSTEM_RESOURCES=$<BOOL:${UIUI_BUILD_SYSTEM_RESOURCES}>)
    add_test(NAME UiUiResourceBundleTests COMMAND UiUiResourceBundleTests)
    add_executable(UiUiVelocityIntegratorTests Tests/Animation/VelocityIntegratorTests.cpp)
    target_link_libraries(UiUiVelocityIntegratorTests PRIVATE UiUi::UiUi)
    add_test(NAME UiUiVelocityIntegratorTests COMMAND UiUiVelocityIntegratorTests)
    add_executable(UiUiUpdateLinkTests Tests/Animation/UpdateLinkTests.cpp)
    target_link_libraries(UiUiUpdateLinkTests PRIVATE UiUi::UiUi)
    add_test(NAME UiUiUpdateLinkTests COMMAND UiUiUpdateLinkTests)
    add_executable(UiUiDiffableDataSourceSnapshotTests
        Tests/Views/CollectionViewDiffableDataSource/DiffableDataSourceSnapshotTests.cpp)
    target_link_libraries(UiUiDiffableDataSourceSnapshotTests PRIVATE UiUi::UiUi)
    add_test(NAME UiUiDiffableDataSourceSnapshotTests COMMAND UiUiDiffableDataSourceSnapshotTests)
    add_executable(UiUiEncodedContentViewTests Tests/Views/EncodedContentView/EncodedContentViewTests.cpp)
    target_link_libraries(UiUiEncodedContentViewTests PRIVATE UiUi::UiUi)
    add_test(NAME UiUiEncodedContentViewTests COMMAND UiUiEncodedContentViewTests)
    add_executable(UiUiSpringTests Tests/Animation/SpringTests.cpp)
    target_link_libraries(UiUiSpringTests PRIVATE UiUi::UiUi)
    target_include_directories(UiUiSpringTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME UiUiSpringTests COMMAND UiUiSpringTests)
    add_executable(UiUiResponderTests Tests/Events/ResponderTests.cpp)
    target_link_libraries(UiUiResponderTests PRIVATE UiUi::UiUi)
    add_test(NAME UiUiResponderTests COMMAND UiUiResponderTests)
    add_executable(UiUiMultiLayerTests Tests/Views/View/MultiLayerTests.cpp)
    target_link_libraries(UiUiMultiLayerTests PRIVATE UiUi::UiUi)
    add_test(NAME UiUiMultiLayerTests COMMAND UiUiMultiLayerTests)
    add_executable(UiUiViewTests Tests/Views/View/ViewTests.cpp)
    target_link_libraries(UiUiViewTests PRIVATE UiUi::UiUi)
    add_test(NAME UiUiViewTests COMMAND UiUiViewTests)
    add_executable(UiUiMaskViewTests Tests/Views/View/MaskViewTests.cpp)
    target_link_libraries(UiUiMaskViewTests PRIVATE UiUi::UiUi)
    add_test(NAME UiUiMaskViewTests COMMAND UiUiMaskViewTests)
    add_executable(UiUiLayoutInvalidationTests Tests/Views/View/LayoutInvalidationTests.cpp)
    target_link_libraries(UiUiLayoutInvalidationTests PRIVATE UiUi::UiUi)
    add_test(NAME UiUiLayoutInvalidationTests COMMAND UiUiLayoutInvalidationTests)
    add_executable(UiUiEventTests Tests/Events/EventTests.cpp)
    target_link_libraries(UiUiEventTests PRIVATE UiUi::UiUi)
    add_test(NAME UiUiEventTests COMMAND UiUiEventTests)
    add_executable(UiUiTouchDeliveryTests Tests/Events/TouchDeliveryTests.cpp)
    target_link_libraries(UiUiTouchDeliveryTests PRIVATE UiUi::UiUi)
    add_test(NAME UiUiTouchDeliveryTests COMMAND UiUiTouchDeliveryTests)
    add_executable(UiUiTimerTests Tests/Events/TimerTests.cpp)
    target_link_libraries(UiUiTimerTests PRIVATE UiUi::UiUi)
    add_test(NAME UiUiTimerTests COMMAND UiUiTimerTests)
    add_executable(UiUiDelayedTouchDeliveryTests Tests/Events/DelayedTouchDeliveryTests.cpp)
    target_link_libraries(UiUiDelayedTouchDeliveryTests PRIVATE UiUi::UiUi)
    add_test(NAME UiUiDelayedTouchDeliveryTests COMMAND UiUiDelayedTouchDeliveryTests)
    add_executable(UiUiTouchContinuationTests Tests/Events/TouchContinuationTests.cpp)
    target_link_libraries(UiUiTouchContinuationTests PRIVATE UiUi::UiUi)
    add_test(NAME UiUiTouchContinuationTests COMMAND UiUiTouchContinuationTests)
    add_executable(UiUiTouchFrameBuilderTests Tests/Platform/TouchFrameBuilderTests.cpp)
    target_link_libraries(UiUiTouchFrameBuilderTests PRIVATE UiUi::UiUi)
    add_test(NAME UiUiTouchFrameBuilderTests COMMAND UiUiTouchFrameBuilderTests)
    add_executable(UiUiColorTests Tests/Colors/ColorTests.cpp)
    target_link_libraries(UiUiColorTests PRIVATE UiUi::UiUi)
    add_test(NAME UiUiColorTests COMMAND UiUiColorTests)
    add_executable(UiUiTraitPropagationTests Tests/Traits/TraitPropagationTests.cpp)
    target_link_libraries(UiUiTraitPropagationTests PRIVATE UiUi::UiUi)
    add_test(NAME UiUiTraitPropagationTests COMMAND UiUiTraitPropagationTests)
    add_executable(UiUiGlobalStateTests Tests/Application/GlobalStateTests.cpp)
    target_link_libraries(UiUiGlobalStateTests PRIVATE UiUi::UiUi)
    target_include_directories(UiUiGlobalStateTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME UiUiGlobalStateTests COMMAND UiUiGlobalStateTests)
    add_executable(UiUiGlassTintAmountTests Tests/Glass/GlassTintAmountTests.cpp)
    target_link_libraries(UiUiGlassTintAmountTests PRIVATE UiUi::UiUi)
    target_include_directories(UiUiGlassTintAmountTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME UiUiGlassTintAmountTests COMMAND UiUiGlassTintAmountTests)
    add_executable(UiUiRoutePickerControllerTests Tests/Controllers/RoutePickerControllerTests.cpp)
    target_link_libraries(UiUiRoutePickerControllerTests PRIVATE UiUi::UiUi)
    target_include_directories(UiUiRoutePickerControllerTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME UiUiRoutePickerControllerTests COMMAND UiUiRoutePickerControllerTests)
    function(uiui_add_component_test name source)
        add_executable(UiUi${name}Tests Tests/${source})
        target_link_libraries(UiUi${name}Tests PRIVATE UiUi::UiUi)
        target_include_directories(UiUi${name}Tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
        add_test(NAME UiUi${name}Tests COMMAND UiUi${name}Tests)
    endfunction()
    uiui_add_component_test(StackView Views/StackView/StackViewTests.cpp)
    uiui_add_component_test(PageViewController Controllers/PageViewControllerTests.cpp)
    uiui_add_component_test(TabBarController Controllers/TabBarControllerTests.cpp)
    uiui_add_component_test(RefreshControl Views/RefreshControl/RefreshControlTests.cpp)
    uiui_add_component_test(CalendarView Views/CalendarView/CalendarViewTests.cpp)
    uiui_add_component_test(Toolbar Views/Toolbar/ToolbarTests.cpp)
    uiui_add_component_test(DatePicker Views/DatePicker/DatePickerTests.cpp)
    uiui_add_component_test(TableView Views/TableView/TableViewTests.cpp)
    uiui_add_component_test(ColorWell Views/ColorWell/ColorWellTests.cpp)
    uiui_add_component_test(Gauge Views/Gauge/GaugeTests.cpp)
    uiui_add_component_test(DisclosureGroup Views/DisclosureGroup/DisclosureGroupTests.cpp)
    uiui_add_component_test(ControlGroup Views/ControlGroup/ControlGroupTests.cpp)
    uiui_add_component_test(SearchController Controllers/SearchController/SearchControllerTests.cpp)
    uiui_add_component_test(GridView Views/GridView/GridViewTests.cpp)
    uiui_add_component_test(AsyncImageView Views/AsyncImageView/AsyncImageViewTests.cpp)
    uiui_add_component_test(Form Views/Form/FormTests.cpp)
    uiui_add_component_test(Interaction Interactions/InteractionTests.cpp)
    uiui_add_component_test(CollectionViewList Views/CollectionViewList/CollectionViewListTests.cpp)
    uiui_add_component_test(OutlineView Views/OutlineView/OutlineViewTests.cpp)
    uiui_add_component_test(SegmentedControl Views/SegmentedControl/SegmentedControlTests.cpp)
    uiui_add_component_test(Slider Views/Slider/SliderTests.cpp)
uiui_add_component_test(Stepper Views/Stepper/StepperTests.cpp)
uiui_add_component_test(Table Views/Table/TableTests.cpp)
    uiui_add_component_test(UndoManager Events/UndoManager/UndoManagerTests.cpp)
    uiui_add_component_test(KeyCommand Events/KeyCommand/KeyCommandTests.cpp)
    uiui_add_component_test(ActivityViewController Controllers/ActivityViewController/ActivityViewControllerTests.cpp)
    uiui_add_component_test(NavigationTitleControl Views/NavigationTitleControl/NavigationTitleControlTests.cpp)
    uiui_add_component_test(FindInteraction Interactions/FindInteractionTests.cpp)
    uiui_add_component_test(FocusSystem Events/FocusSystem/FocusSystemTests.cpp)
    uiui_add_component_test(DragAndDrop Interactions/DragAndDropTests.cpp)
    uiui_add_component_test(BarButtonItemGroup Views/BarButtonItemGroup/BarButtonItemGroupTests.cpp)
    uiui_add_component_test(LargeContentViewer Interactions/LargeContentViewerInteractionTests.cpp)
    uiui_add_component_test(RightToLeft Views/CollectionView/RightToLeftTests.cpp)
    uiui_add_component_test(ShapeView Views/ShapeView/ShapeViewTests.cpp)
    uiui_add_component_test(SymbolEffect Views/ImageView/SymbolEffectTests.cpp)
    uiui_add_component_test(ContentTransition Views/Label/ContentTransitionTests.cpp)
    uiui_add_component_test(Animator Animation/AnimatorTests.cpp)
    uiui_add_component_test(Canvas Views/Canvas/CanvasTests.cpp)
    uiui_add_component_test(TimelineView Views/TimelineView/TimelineViewTests.cpp)
    uiui_add_component_test(ScrollTransition Interactions/ScrollTransitionTests.cpp)
    uiui_add_component_test(ZoomTransition Controllers/ZoomTransitionTests.cpp)
    uiui_add_component_test(ScrollViewZoom Views/ScrollView/ZoomTests.cpp)
    uiui_add_component_test(Checkbox Views/Switch/CheckboxTests.cpp)
    uiui_add_component_test(TipView Views/TipView/TipViewTests.cpp)
    uiui_add_component_test(SelfSizing Views/CollectionView/SelfSizingTests.cpp)
    uiui_add_component_test(SplitView Views/SplitView/SplitViewTests.cpp)
    uiui_add_component_test(MatchedGeometry Animation/MatchedGeometryTests.cpp)
    uiui_add_component_test(CollectionDragAndDrop Views/CollectionView/CollectionDragAndDropTests.cpp)
    uiui_add_component_test(ScrollEdgeEffect Views/ScrollView/ScrollEdgeEffectTests.cpp)
    uiui_add_component_test(BackgroundExtensionView Views/BackgroundExtensionView/BackgroundExtensionViewTests.cpp)
    uiui_add_component_test(CornerConfiguration Views/View/CornerConfigurationTests.cpp)
    uiui_add_component_test(SplitViewController Controllers/SplitViewController/SplitViewControllerTests.cpp)
    uiui_add_component_test(GlassTransition Glass/GlassTransitionTests.cpp)
    uiui_add_component_test(TextLoupeSession Interactions/TextLoupeSessionTests.cpp)
    uiui_add_component_test(ColorSampler Interactions/ColorSamplerTests.cpp)
    uiui_add_component_test(FontPickerViewController Controllers/FontPickerViewControllerTests.cpp)
    uiui_add_component_test(TextFormattingViewController Controllers/TextFormattingViewControllerTests.cpp)
    uiui_add_component_test(PickerView Views/PickerView/PickerViewTests.cpp)
    uiui_add_component_test(ContentUnavailable Views/ContentUnavailable/ContentUnavailableTests.cpp)
    uiui_add_component_test(PopoverPresentation Controllers/PopoverPresentationTests.cpp)
    uiui_add_component_test(AlertController Controllers/AlertControllerTests.cpp)
    uiui_add_component_test(ButtonMenu Views/Button/ButtonMenuTests.cpp)
    uiui_add_component_test(ButtonConfiguration Views/Button/ButtonConfigurationTests.cpp)
    uiui_add_component_test(TintAdjustment Views/View/TintAdjustmentTests.cpp)
    uiui_add_component_test(SearchBar Views/SearchBar/SearchBarTests.cpp)
    uiui_add_component_test(TabBar Views/TabBar/TabBarTests.cpp)
    uiui_add_component_test(TextView Views/TextView/TextViewTests.cpp)
    add_executable(UiUiTextEditorTests Tests/Text/TextEditorTests.cpp)
    target_link_libraries(UiUiTextEditorTests PRIVATE UiUi::UiUi)
    target_include_directories(UiUiTextEditorTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME UiUiTextEditorTests COMMAND UiUiTextEditorTests)
    add_executable(UiUiTextFieldTests Tests/Views/TextField/TextFieldTests.cpp)
    target_link_libraries(UiUiTextFieldTests PRIVATE UiUi::UiUi)
    add_test(NAME UiUiTextFieldTests COMMAND UiUiTextFieldTests)
    add_executable(UiUiLiquidLensTests Tests/Views/LiquidLens/LiquidLensTests.cpp)
    target_link_libraries(UiUiLiquidLensTests PRIVATE UiUi::UiUi)
    add_test(NAME UiUiLiquidLensTests COMMAND UiUiLiquidLensTests)
    add_executable(UiUiGestureTests Tests/Gestures/GestureTests.cpp)
    target_link_libraries(UiUiGestureTests PRIVATE UiUi::UiUi)
    add_test(NAME UiUiGestureTests COMMAND UiUiGestureTests)
    add_executable(UiUiGestureArbitrationTests Tests/Gestures/GestureArbitrationTests.cpp)
    target_link_libraries(UiUiGestureArbitrationTests PRIVATE UiUi::UiUi)
    add_test(NAME UiUiGestureArbitrationTests COMMAND UiUiGestureArbitrationTests)
    add_executable(UiUiHoverEventTests Tests/Events/HoverEventTests.cpp)
    target_link_libraries(UiUiHoverEventTests PRIVATE UiUi::UiUi)
    target_include_directories(UiUiHoverEventTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME UiUiHoverEventTests COMMAND UiUiHoverEventTests)
    add_executable(UiUiScrollEventTests Tests/Events/ScrollEventTests.cpp)
    target_link_libraries(UiUiScrollEventTests PRIVATE UiUi::UiUi)
    target_include_directories(UiUiScrollEventTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME UiUiScrollEventTests COMMAND UiUiScrollEventTests)
    add_executable(UiUiWheelEventInterpreterTests Tests/Platform/WheelEventInterpreterTests.cpp)
    target_link_libraries(UiUiWheelEventInterpreterTests PRIVATE UiUi::UiUi)
    target_include_directories(UiUiWheelEventInterpreterTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME UiUiWheelEventInterpreterTests COMMAND UiUiWheelEventInterpreterTests)
    add_executable(UiUiAnimationFrameLoopTests Tests/Platform/AnimationFrameLoopTests.cpp)
    target_compile_features(UiUiAnimationFrameLoopTests PRIVATE cxx_std_20)
    target_include_directories(UiUiAnimationFrameLoopTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME UiUiAnimationFrameLoopTests COMMAND UiUiAnimationFrameLoopTests)
    add_executable(UiUiPointerButtonTests Tests/Gestures/PointerButtonTests.cpp)
    target_link_libraries(UiUiPointerButtonTests PRIVATE UiUi::UiUi)
    target_include_directories(UiUiPointerButtonTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME UiUiPointerButtonTests COMMAND UiUiPointerButtonTests)
endif()


if(UIUI_BUILD_TESTS)
    find_package(Python3 COMPONENTS Interpreter)
    if(Python3_Interpreter_FOUND AND NOT CMAKE_CROSSCOMPILING)
        add_test(
            NAME UiUiWebBuildScriptTests
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/script/web/test_build.py"
        )
    endif()
    # Every suite runs its layout passes under verification: a safe area, margin or subview order
    # that a skipped visit left stale fails the test that produced it.
    get_property(UIUI_TESTS DIRECTORY PROPERTY TESTS)
    set_property(TEST ${UIUI_TESTS} APPEND PROPERTY ENVIRONMENT "UIUI_LAYOUT_VERIFY=1")
    # The invalidation suite provokes a report on purpose and counts the reports itself.
    list(REMOVE_ITEM UIUI_TESTS UiUiLayoutInvalidationTests)
    set_property(TEST ${UIUI_TESTS} APPEND PROPERTY FAIL_REGULAR_EXPRESSION "UIUI_LAYOUT_VERIFY")
endif()

set(UIUI_APPKIT_DEFAULT OFF)
if(APPLE AND CMAKE_SYSTEM_NAME STREQUAL "Darwin")
    set(UIUI_APPKIT_DEFAULT ON)
endif()
option(UIUI_BUILD_APPKIT "Build the macOS host and application" ${UIUI_APPKIT_DEFAULT})
if(UIUI_BUILD_APPKIT)
    if(NOT APPLE OR NOT CMAKE_SYSTEM_NAME STREQUAL "Darwin")
        message(FATAL_ERROR "UiUiAppKit requires macOS")
    endif()
    include(cmake/AppKit.cmake)
endif()

set(UIUI_WEB_DEFAULT OFF)
if(EMSCRIPTEN)
    set(UIUI_WEB_DEFAULT ON)
endif()
option(UIUI_BUILD_WEB "Build the browser host and KitGallery for the web" ${UIUI_WEB_DEFAULT})
if(UIUI_BUILD_WEB)
    if(NOT EMSCRIPTEN)
        message(FATAL_ERROR "The web host requires Emscripten; build it with script/web/build.py")
    endif()
    include(cmake/Web.cmake)
endif()

option(UIUI_BUILD_UIKIT "Build the iOS host and shared gallery scenes" OFF)
if(UIUI_BUILD_UIKIT)
    if(NOT CMAKE_SYSTEM_NAME STREQUAL "iOS")
        message(FATAL_ERROR "UiUiUIKit requires iOS")
    endif()
    include(cmake/UIKit.cmake)
endif()

set(UIUI_ANDROID_DEFAULT OFF)
if(ANDROID)
    set(UIUI_ANDROID_DEFAULT ON)
endif()
option(UIUI_BUILD_ANDROID "Build the Android host and KitGallery native library" ${UIUI_ANDROID_DEFAULT})
if(UIUI_BUILD_ANDROID)
    if(NOT ANDROID)
        message(FATAL_ERROR "UiUiAndroid requires Android")
    endif()
    include(cmake/Android.cmake)
endif()

if(UIUI_BUILD_SDL)
    if(APPLE OR ANDROID OR EMSCRIPTEN)
        message(FATAL_ERROR "The SDL host is for Linux and Windows; this platform has its own")
    endif()
    include(cmake/SDL.cmake)
endif()

# Tests drive contacts through the shared touch input support (Tests/Support/TouchInput.h), included
# root-relative; it builds digitizer frames with the header-only testing::TouchDigitizer.
if(UIUI_BUILD_TESTS)
    get_property(UIUI_TARGETS DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
    foreach(target IN LISTS UIUI_TARGETS)
        get_target_property(type ${target} TYPE)
        if(type STREQUAL "EXECUTABLE" AND target MATCHES "Tests$")
            target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
        endif()
    endforeach()
    if(UIUI_LACKS_TEXT)
        # They need text, images and symbols: stage 3 of Documentation/Roadmap.md.
        foreach(name IN ITEMS
            ResourceBundle Text Image SymbolImage TraitPropagation StackView Toolbar
            TabBarController CalendarView TableView Gauge DisclosureGroup SearchController
            ControlGroup Form Interaction KeyCommand ActivityViewController
            NavigationTitleControl FindInteraction FocusSystem BarButtonItemGroup GridView
            ZoomTransition TipView TextFormattingViewController Checkbox ScrollEdgeEffect RightToLeft ContentUnavailable
            PopoverPresentation SplitViewController ButtonMenu ButtonConfiguration TintAdjustment TabBar SearchBar
            TextField CollectionViewList GlassTintAmount ColorWell Stepper AlertController
        )
            set_tests_properties(UiUi${name}Tests PROPERTIES DISABLED TRUE)
        endforeach()
    endif()
endif()
