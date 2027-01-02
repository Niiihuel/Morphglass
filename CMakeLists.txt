# Created by ktiays on 2026/9/19.
# Copyright (c) 2026 ktiays. All rights reserved.

cmake_minimum_required(VERSION 3.20)
project(Morphglass VERSION 0.0.14 LANGUAGES CXX)

set(MORPHGLASS_LIGHTMORPH_DEFAULT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/External/Lightmorph")
set(MORPHGLASS_LIGHTMORPH_SOURCE_DIR "${MORPHGLASS_LIGHTMORPH_DEFAULT_DIR}" CACHE PATH
    "Lightmorph source checkout (defaults to External/Lightmorph, fetched automatically)")
set(MORPHGLASS_LIGHTMORPH_GIT_REPOSITORY "https://github.com/Niiihuel/Lightmorph.git" CACHE STRING
    "Git repository used to fetch Lightmorph")
# script/fetch_lightmorph.py names the same commit.
set(MORPHGLASS_LIGHTMORPH_GIT_TAG "7588f79b34ddb3a8c4daaa55726e172b8188bcd6" CACHE STRING
    "Git branch, tag, or commit used to fetch Lightmorph")
option(MORPHGLASS_FETCH_LIGHTMORPH "Automatically fetch Lightmorph into External/Lightmorph when absent" ON)

option(MORPHGLASS_BUILD_SDL "Build the desktop host for Linux and Windows, over SDL 3 and Vulkan" OFF)
if(MORPHGLASS_BUILD_SDL)
    set(LIGHTMORPH_VULKAN ON)
endif()
option(MORPHGLASS_BUILD_FFMPEG "Build the player of video files, over FFmpeg and SDL 3" OFF)

if(NOT MORPHGLASS_LIGHTMORPH_SOURCE_DIR)
    set(MORPHGLASS_LIGHTMORPH_SOURCE_DIR "${MORPHGLASS_LIGHTMORPH_DEFAULT_DIR}")
endif()

if(NOT TARGET LightmorphCore)
    get_filename_component(MORPHGLASS_LIGHTMORPH_SOURCE_ABS "${MORPHGLASS_LIGHTMORPH_SOURCE_DIR}" ABSOLUTE)
    get_filename_component(MORPHGLASS_LIGHTMORPH_DEFAULT_ABS "${MORPHGLASS_LIGHTMORPH_DEFAULT_DIR}" ABSOLUTE)
    if(NOT EXISTS "${MORPHGLASS_LIGHTMORPH_SOURCE_ABS}/CMakeLists.txt")
        if(MORPHGLASS_FETCH_LIGHTMORPH AND MORPHGLASS_LIGHTMORPH_SOURCE_ABS STREQUAL MORPHGLASS_LIGHTMORPH_DEFAULT_ABS)
            find_package(Python3 REQUIRED COMPONENTS Interpreter)
            message(STATUS "Fetching Lightmorph (${MORPHGLASS_LIGHTMORPH_GIT_TAG}) into ${MORPHGLASS_LIGHTMORPH_SOURCE_ABS}...")
            execute_process(
                COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/script/fetch_lightmorph.py"
                    --dest "${MORPHGLASS_LIGHTMORPH_SOURCE_ABS}"
                    --repo "${MORPHGLASS_LIGHTMORPH_GIT_REPOSITORY}"
                    --ref "${MORPHGLASS_LIGHTMORPH_GIT_TAG}"
                RESULT_VARIABLE MORPHGLASS_FETCH_LIGHTMORPH_RESULT
            )
            if(NOT MORPHGLASS_FETCH_LIGHTMORPH_RESULT EQUAL 0)
                message(FATAL_ERROR
                    "Failed to fetch Lightmorph from ${MORPHGLASS_LIGHTMORPH_GIT_REPOSITORY} (${MORPHGLASS_LIGHTMORPH_GIT_TAG}). "
                    "Set MORPHGLASS_LIGHTMORPH_SOURCE_DIR to an existing Lightmorph checkout or check network access.")
            endif()
        else()
            message(FATAL_ERROR
                "Lightmorph checkout not found at ${MORPHGLASS_LIGHTMORPH_SOURCE_ABS}. "
                "Run `python3 script/fetch_lightmorph.py` or set MORPHGLASS_LIGHTMORPH_SOURCE_DIR to an existing Lightmorph checkout.")
        endif()
    endif()
    if(WIN32)
        # The C library keeps M_PI and M_E to itself otherwise, and names min and max as macros.
        add_compile_definitions(_USE_MATH_DEFINES NOMINMAX)
    endif()
    # Lightmorph is a dependency here and is excluded from the default build, so its test executables
    # would be listed by CTest without being built. Lightmorph's tests run from Lightmorph's own build tree.
    set(BUILD_TESTING OFF)
    add_subdirectory("${MORPHGLASS_LIGHTMORPH_SOURCE_ABS}" "${CMAKE_CURRENT_BINARY_DIR}/Lightmorph" EXCLUDE_FROM_ALL)
    unset(BUILD_TESTING)
elseif(NOT EXISTS "${MORPHGLASS_LIGHTMORPH_SOURCE_DIR}/CMakeLists.txt")
    get_target_property(MORPHGLASS_EXISTING_LIGHTMORPH_SOURCE_DIR LightmorphCore SOURCE_DIR)
    if(MORPHGLASS_EXISTING_LIGHTMORPH_SOURCE_DIR)
        set(MORPHGLASS_LIGHTMORPH_SOURCE_DIR "${MORPHGLASS_EXISTING_LIGHTMORPH_SOURCE_DIR}")
    endif()
endif()

# The tests are native executables; the browser build has none, and an application that adds this project
# does not want them.
set(MORPHGLASS_TESTS_DEFAULT OFF)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR AND NOT EMSCRIPTEN)
    set(MORPHGLASS_TESTS_DEFAULT ON)
endif()

# Typeset is Morphglass's text engine, a separate module with no UI dependency.
if(NOT TARGET Typeset)
    option(MORPHGLASS_BUILD_TESTS "Build Morphglass tests" ${MORPHGLASS_TESTS_DEFAULT})
    set(TYPESET_BUILD_TESTS ${MORPHGLASS_BUILD_TESTS} CACHE BOOL "Build Typeset tests" FORCE)
    add_subdirectory(Typeset)
endif()

add_library(Morphglass
    Source/Charts/Chart.cpp
    Source/Charts/Internal/AxisValues.cpp
    Source/Charts/Internal/ChartData.cpp
    Source/Charts/Internal/ChartPlan.cpp
    Source/Charts/Internal/ChartPlot.cpp
    Source/Charts/Internal/Curve.cpp
    Source/Charts/Internal/Moments.cpp
    Source/Charts/Internal/PositionScale.cpp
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
    Source/Images/Internal/SymbolAccessibilityLabel.cpp
    Source/Images/Internal/SymbolImage.cpp
    Source/Images/Internal/TintedImageSource.cpp
    Source/Images/Internal/EncodedImageSource.cpp
    Source/Images/Internal/ImageFile.cpp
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
    Source/Accessibility/AccessibilityTree.cpp
    Source/Accessibility/ViewAccessibility.cpp
    Source/Application/Application.cpp
    Source/Application/Pasteboard.cpp
    Source/Application/FilePicker.cpp
    Source/Application/Internal/LocalFile.cpp
    Source/Application/Internal/GlobalState.cpp
    Source/Application/Internal/InputWindow.cpp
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
    Source/Controllers/RoutePickerController/Internal/RoutePickerPanel.cpp
    Source/Controllers/RoutePickerController/RoutePickerController.cpp
    Source/Controllers/PageViewController/PageViewController.cpp
    Source/Controllers/TabBarController/Tab.cpp
    Source/Controllers/TabBarController/TabBarController.cpp
    Source/Controllers/TabBarController/Internal/MoreController.cpp
    Source/Controllers/TabBarController/Internal/SidebarMorph.cpp
    Source/Controllers/TabBarController/Internal/TabItemContent.cpp
    Source/Text/CalendarLocale/CalendarLocale.cpp
    Source/Text/Localization/Localization.cpp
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
    Source/Views/SearchBar/Internal/SearchKeyboard.cpp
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
    Source/Events/FocusSystem/Internal/FocusLift.cpp
    Source/Events/FocusSystem/Internal/ReadingOrder.cpp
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
    Source/Controllers/DeviceCardController/DeviceCardController.cpp
    Source/Controllers/WelcomeController/WelcomeController.cpp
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
    Source/Views/ControlTile/ControlSlider.cpp
    Source/Views/ControlTile/ControlTile.cpp
    Source/Views/Dock/Dock.cpp
    Source/Views/Dock/DockBalloon.cpp
    Source/Views/Dock/DockLayout.cpp
    Source/Views/Dock/DockMinimize.cpp
    Source/Views/Dock/DockStackView.cpp
    Source/Views/NotificationList/NotificationList.cpp
    Source/Views/NotificationList/NotificationListLayout.cpp
    Source/Views/Widget/WidgetBadge.cpp
    Source/Views/Widget/WidgetBoard.cpp
    Source/Views/Widget/WidgetBoardLayout.cpp
    Source/Views/Widget/WidgetGallery.cpp
    Source/Views/Widget/WidgetIntroduction.cpp
    Source/Views/Widget/WidgetPanel.cpp
    Source/Views/Widget/WidgetView.cpp
    Source/Views/PosterView/PosterView.cpp
    Source/Views/FaceEnrollmentView/FaceEnrollmentView.cpp
    Source/Views/FaceScanView/FaceScanView.cpp
    Source/Views/Switch/Switch.cpp
    Source/Views/Switch/Internal/SwitchModernVisualElement.cpp
    Source/Views/Switch/Internal/SwitchMVEGestureTrackingSession.cpp
    Source/Views/SegmentedControl/SegmentedControl.cpp
    Source/Views/WindowButtons/WindowButtons.cpp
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
    Source/Views/VisualEffectView/BackdropSourceView.cpp
    Source/Views/VisualEffectView/SidebarMaterial.cpp
    Source/Views/VisualEffectView/VisualEffectView.cpp
    Source/Views/WaveformView/WaveformView.cpp
    Source/Views/HandwritingView/HandwritingView.cpp
    Source/Views/HandwritingView/Internal/GlassRod.cpp
    Source/Views/HandwritingView/Internal/Letters.cpp
    Source/Media/MediaPlayer/MediaPlayer.cpp
    Source/Views/NowPlayingView/NowPlayingView.cpp
    Source/Views/PlayerView/PlayerView.cpp
    Source/Views/PlayerView/Internal/PlayerControls.cpp
    Source/Views/PlayerView/Internal/TouchControls.cpp
    Source/Views/PlayerView/Internal/DesktopControls.cpp
    Source/Controllers/PlayerViewController/PlayerViewController.cpp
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
    if(CMAKE_SYSTEM_NAME MATCHES "^(iOS|tvOS)$")
        target_link_libraries(Morphglass PRIVATE "-framework UIKit")
    else()
        target_link_libraries(Morphglass PRIVATE "-framework AppKit")
    endif()
    target_sources(Morphglass PRIVATE
        Platform/Apple/Application/DefaultWritingDirection.mm
        Platform/Apple/Images/ImageDecoder.mm
        Platform/Apple/Images/PathRasterizer.mm
        Platform/Apple/Resources/ResourceLocation.mm
    )
    set_source_files_properties(Platform/Apple/Application/DefaultWritingDirection.mm Platform/Apple/Images/PathRasterizer.mm Platform/Apple/Resources/ResourceLocation.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
    set_source_files_properties(Platform/Apple/Images/ImageDecoder.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
    target_link_libraries(Morphglass PRIVATE "-framework Foundation" "-framework CoreGraphics" "-framework ImageIO")
elseif(ANDROID)
    target_sources(Morphglass PRIVATE
        Platform/Android/Internal/AndroidGraphicsBridge.cpp
        Platform/Android/Application/DefaultWritingDirection.cpp
        Platform/Android/Images/ImageDecoder.cpp
        Platform/Android/Images/PathRasterizer.cpp
        Platform/Android/Resources/ResourceLocation.cpp
    )
    target_link_libraries(Morphglass PRIVATE android dl jnigraphics)
elseif(EMSCRIPTEN)
    # The browser build (cmake/Web.cmake): vector glyphs through the 2D canvas, images through
    # stb_image, resources from the module's file system.
    target_sources(Morphglass PRIVATE
        Source/Application/Internal/UnsupportedDefaultWritingDirection.cpp
        Platform/Web/Images/ImageDecoder.cpp
        Platform/Web/Images/PathRasterizer.cpp
        Platform/Web/Resources/ResourceLocation.cpp
    )
    set_source_files_properties(Platform/Web/Images/ImageDecoder.cpp PROPERTIES
        INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/ThirdParty/stb"
        COMPILE_OPTIONS "$<$<NOT:$<CONFIG:Debug>>:-O2>")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    # Vector glyphs through Cairo, which Typeset finds with Pango, and images through stb_image, as in the
    # browser build.
    target_sources(Morphglass PRIVATE
        Platform/Linux/Application/DefaultWritingDirection.cpp
        Platform/Linux/Images/PathRasterizer.cpp
        Platform/Web/Images/ImageDecoder.cpp
        Platform/Android/Resources/ResourceLocation.cpp
    )
    set_source_files_properties(Platform/Web/Images/ImageDecoder.cpp PROPERTIES
        INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/ThirdParty/stb")
    target_link_libraries(Morphglass PRIVATE PkgConfig::PANGOCAIRO)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(WEBP IMPORTED_TARGET libwebp)
    if(WEBP_FOUND)
        target_link_libraries(Morphglass PRIVATE PkgConfig::WEBP)
        target_compile_definitions(Morphglass PRIVATE MORPHGLASS_HAS_WEBP=1)
    endif()
elseif(WIN32)
    # Vector glyphs through Direct2D, and images through stb_image, as on Linux.
    target_sources(Morphglass PRIVATE
        Platform/Windows/Application/DefaultWritingDirection.cpp
        Platform/Windows/Images/PathRasterizer.cpp
        Platform/Windows/Resources/ResourceLocation.cpp
        Platform/Web/Images/ImageDecoder.cpp
    )
    set_source_files_properties(Platform/Web/Images/ImageDecoder.cpp PROPERTIES
        INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/ThirdParty/stb")
    include(cmake/WebP.cmake)
    target_link_libraries(Morphglass PRIVATE webpdecoder)
    target_compile_definitions(Morphglass PRIVATE MORPHGLASS_HAS_WEBP=1)
else()
    target_sources(Morphglass PRIVATE
        Source/Application/Internal/UnsupportedDefaultWritingDirection.cpp
        Source/Images/Internal/UnsupportedImageDecoder.cpp
        Source/Images/Internal/UnsupportedPathRasterizer.cpp
        Source/Resources/Internal/UnsupportedResourceLocation.cpp
    )
endif()

# Preserve scalar floating-point evaluation order in Spring, ViewAnimation, ScrollPhysics, and
# ScrollPocketMaskImage so expressions are not contracted into fused multiply-add instructions.
set_source_files_properties(Source/Animation/Spring.cpp Source/Animation/ViewAnimation/ViewAnimation.cpp Source/Views/ScrollView/Internal/ScrollPhysics.cpp Source/Views/ScrollView/Internal/ScrollPocketMaskImage.cpp PROPERTIES
    COMPILE_OPTIONS "$<$<CXX_COMPILER_ID:Clang,AppleClang,GNU>:-ffp-contract=off>"
)
add_library(Morphglass::Morphglass ALIAS Morphglass)
target_compile_features(Morphglass PUBLIC cxx_std_20)
target_include_directories(Morphglass PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include" PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(Morphglass PUBLIC LightmorphCore Typeset::Typeset)
if(EMSCRIPTEN)
    set(MORPHGLASS_POSITION_INDEPENDENT_CODE OFF)
else()
    set(MORPHGLASS_POSITION_INDEPENDENT_CODE ON)
endif()
set_target_properties(Morphglass PROPERTIES
    CXX_EXTENSIONS OFF
    POSITION_INDEPENDENT_CODE ${MORPHGLASS_POSITION_INDEPENDENT_CODE}
)

option(MORPHGLASS_BUILD_TESTS "Build Morphglass tests" ${MORPHGLASS_TESTS_DEFAULT})
if(MORPHGLASS_BUILD_TESTS)
    enable_testing()
    add_executable(MorphglassViewAnimationTests Tests/Animation/ViewAnimation/ViewAnimationTests.cpp)
    target_link_libraries(MorphglassViewAnimationTests PRIVATE Morphglass::Morphglass)
    target_include_directories(MorphglassViewAnimationTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME MorphglassViewAnimationTests COMMAND MorphglassViewAnimationTests)
    add_executable(MorphglassTextTests Tests/Text/TextTests.cpp)
    target_link_libraries(MorphglassTextTests PRIVATE Morphglass::Morphglass)
    target_include_directories(MorphglassTextTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME MorphglassTextTests COMMAND MorphglassTextTests)
    add_executable(MorphglassImageTests Tests/Images/ImageTests.cpp)
    target_link_libraries(MorphglassImageTests PRIVATE Morphglass::Morphglass)
    target_include_directories(MorphglassImageTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_compile_definitions(MorphglassImageTests PRIVATE MORPHGLASS_TESTS_EXPECT_WEBP=$<OR:$<BOOL:${WIN32}>,$<BOOL:${WEBP_FOUND}>>)
    add_test(NAME MorphglassImageTests COMMAND MorphglassImageTests)
    add_executable(MorphglassSymbolImageTests Tests/Images/SymbolImageTests.cpp)
    target_link_libraries(MorphglassSymbolImageTests PRIVATE Morphglass::Morphglass)
    target_include_directories(MorphglassSymbolImageTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_compile_definitions(MorphglassSymbolImageTests PRIVATE MORPHGLASS_TESTS_EXPECT_SYSTEM_RESOURCES=$<BOOL:${MORPHGLASS_BUILD_SYSTEM_RESOURCES}>)
    add_test(NAME MorphglassSymbolImageTests COMMAND MorphglassSymbolImageTests)
    add_executable(MorphglassResourceBundleTests Tests/Resources/ResourceBundleTests.cpp)
    target_link_libraries(MorphglassResourceBundleTests PRIVATE Morphglass::Morphglass)
    target_include_directories(MorphglassResourceBundleTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_compile_definitions(MorphglassResourceBundleTests PRIVATE MORPHGLASS_TESTS_EXPECT_SYSTEM_RESOURCES=$<BOOL:${MORPHGLASS_BUILD_SYSTEM_RESOURCES}>)
    add_test(NAME MorphglassResourceBundleTests COMMAND MorphglassResourceBundleTests)
    add_executable(MorphglassVelocityIntegratorTests Tests/Animation/VelocityIntegratorTests.cpp)
    target_link_libraries(MorphglassVelocityIntegratorTests PRIVATE Morphglass::Morphglass)
    add_test(NAME MorphglassVelocityIntegratorTests COMMAND MorphglassVelocityIntegratorTests)
    add_executable(MorphglassUpdateLinkTests Tests/Animation/UpdateLinkTests.cpp)
    target_link_libraries(MorphglassUpdateLinkTests PRIVATE Morphglass::Morphglass)
    add_test(NAME MorphglassUpdateLinkTests COMMAND MorphglassUpdateLinkTests)
    add_executable(MorphglassDiffableDataSourceSnapshotTests
        Tests/Views/CollectionViewDiffableDataSource/DiffableDataSourceSnapshotTests.cpp)
    target_link_libraries(MorphglassDiffableDataSourceSnapshotTests PRIVATE Morphglass::Morphglass)
    add_test(NAME MorphglassDiffableDataSourceSnapshotTests COMMAND MorphglassDiffableDataSourceSnapshotTests)
    add_executable(MorphglassEncodedContentViewTests Tests/Views/EncodedContentView/EncodedContentViewTests.cpp)
    target_link_libraries(MorphglassEncodedContentViewTests PRIVATE Morphglass::Morphglass)
    add_test(NAME MorphglassEncodedContentViewTests COMMAND MorphglassEncodedContentViewTests)
    add_executable(MorphglassSpringTests Tests/Animation/SpringTests.cpp)
    target_link_libraries(MorphglassSpringTests PRIVATE Morphglass::Morphglass)
    target_include_directories(MorphglassSpringTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME MorphglassSpringTests COMMAND MorphglassSpringTests)
    add_executable(MorphglassResponderTests Tests/Events/ResponderTests.cpp)
    target_link_libraries(MorphglassResponderTests PRIVATE Morphglass::Morphglass)
    add_test(NAME MorphglassResponderTests COMMAND MorphglassResponderTests)
    add_executable(MorphglassMultiLayerTests Tests/Views/View/MultiLayerTests.cpp)
    target_link_libraries(MorphglassMultiLayerTests PRIVATE Morphglass::Morphglass)
    add_test(NAME MorphglassMultiLayerTests COMMAND MorphglassMultiLayerTests)
    add_executable(MorphglassViewTests Tests/Views/View/ViewTests.cpp)
    target_link_libraries(MorphglassViewTests PRIVATE Morphglass::Morphglass)
    add_test(NAME MorphglassViewTests COMMAND MorphglassViewTests)
    add_executable(MorphglassMaskViewTests Tests/Views/View/MaskViewTests.cpp)
    target_link_libraries(MorphglassMaskViewTests PRIVATE Morphglass::Morphglass)
    add_test(NAME MorphglassMaskViewTests COMMAND MorphglassMaskViewTests)
    add_executable(MorphglassLayoutInvalidationTests Tests/Views/View/LayoutInvalidationTests.cpp)
    target_link_libraries(MorphglassLayoutInvalidationTests PRIVATE Morphglass::Morphglass)
    add_test(NAME MorphglassLayoutInvalidationTests COMMAND MorphglassLayoutInvalidationTests)
    add_executable(MorphglassEventTests Tests/Events/EventTests.cpp)
    target_link_libraries(MorphglassEventTests PRIVATE Morphglass::Morphglass)
    add_test(NAME MorphglassEventTests COMMAND MorphglassEventTests)
    add_executable(MorphglassTouchDeliveryTests Tests/Events/TouchDeliveryTests.cpp)
    target_link_libraries(MorphglassTouchDeliveryTests PRIVATE Morphglass::Morphglass)
    add_test(NAME MorphglassTouchDeliveryTests COMMAND MorphglassTouchDeliveryTests)
    add_executable(MorphglassTimerTests Tests/Events/TimerTests.cpp)
    target_link_libraries(MorphglassTimerTests PRIVATE Morphglass::Morphglass)
    add_test(NAME MorphglassTimerTests COMMAND MorphglassTimerTests)
    add_executable(MorphglassDelayedTouchDeliveryTests Tests/Events/DelayedTouchDeliveryTests.cpp)
    target_link_libraries(MorphglassDelayedTouchDeliveryTests PRIVATE Morphglass::Morphglass)
    add_test(NAME MorphglassDelayedTouchDeliveryTests COMMAND MorphglassDelayedTouchDeliveryTests)
    add_executable(MorphglassTouchContinuationTests Tests/Events/TouchContinuationTests.cpp)
    target_link_libraries(MorphglassTouchContinuationTests PRIVATE Morphglass::Morphglass)
    add_test(NAME MorphglassTouchContinuationTests COMMAND MorphglassTouchContinuationTests)
    add_executable(MorphglassTouchFrameBuilderTests Tests/Platform/TouchFrameBuilderTests.cpp)
    target_link_libraries(MorphglassTouchFrameBuilderTests PRIVATE Morphglass::Morphglass)
    add_test(NAME MorphglassTouchFrameBuilderTests COMMAND MorphglassTouchFrameBuilderTests)
    add_executable(MorphglassColorTests Tests/Colors/ColorTests.cpp)
    target_link_libraries(MorphglassColorTests PRIVATE Morphglass::Morphglass)
    add_test(NAME MorphglassColorTests COMMAND MorphglassColorTests)
    add_executable(MorphglassTraitPropagationTests Tests/Traits/TraitPropagationTests.cpp)
    target_link_libraries(MorphglassTraitPropagationTests PRIVATE Morphglass::Morphglass)
    add_test(NAME MorphglassTraitPropagationTests COMMAND MorphglassTraitPropagationTests)
    add_executable(MorphglassGlobalStateTests Tests/Application/GlobalStateTests.cpp)
    target_link_libraries(MorphglassGlobalStateTests PRIVATE Morphglass::Morphglass)
    target_include_directories(MorphglassGlobalStateTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME MorphglassGlobalStateTests COMMAND MorphglassGlobalStateTests)
    add_executable(MorphglassGlassTintAmountTests Tests/Glass/GlassTintAmountTests.cpp)
    target_link_libraries(MorphglassGlassTintAmountTests PRIVATE Morphglass::Morphglass)
    target_include_directories(MorphglassGlassTintAmountTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME MorphglassGlassTintAmountTests COMMAND MorphglassGlassTintAmountTests)
    add_executable(MorphglassRoutePickerControllerTests Tests/Controllers/RoutePickerControllerTests.cpp)
    target_link_libraries(MorphglassRoutePickerControllerTests PRIVATE Morphglass::Morphglass)
    target_include_directories(MorphglassRoutePickerControllerTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME MorphglassRoutePickerControllerTests COMMAND MorphglassRoutePickerControllerTests)
    function(morphglass_add_component_test name source)
        add_executable(Morphglass${name}Tests Tests/${source})
        target_link_libraries(Morphglass${name}Tests PRIVATE Morphglass::Morphglass)
        target_include_directories(Morphglass${name}Tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
        add_test(NAME Morphglass${name}Tests COMMAND Morphglass${name}Tests)
    endfunction()
    morphglass_add_component_test(StackView Views/StackView/StackViewTests.cpp)
    morphglass_add_component_test(PageViewController Controllers/PageViewControllerTests.cpp)
    morphglass_add_component_test(TabBarController Controllers/TabBarControllerTests.cpp)
    morphglass_add_component_test(RefreshControl Views/RefreshControl/RefreshControlTests.cpp)
    morphglass_add_component_test(CalendarView Views/CalendarView/CalendarViewTests.cpp)
    morphglass_add_component_test(Localization Text/LocalizationTests.cpp)
    morphglass_add_component_test(InputView Text/InputViewTests.cpp)
    morphglass_add_component_test(Toolbar Views/Toolbar/ToolbarTests.cpp)
    morphglass_add_component_test(DatePicker Views/DatePicker/DatePickerTests.cpp)
    morphglass_add_component_test(TableView Views/TableView/TableViewTests.cpp)
    morphglass_add_component_test(ColorWell Views/ColorWell/ColorWellTests.cpp)
    morphglass_add_component_test(Gauge Views/Gauge/GaugeTests.cpp)
    morphglass_add_component_test(ChartData Charts/ChartDataTests.cpp)
    morphglass_add_component_test(Chart Charts/ChartTests.cpp)
    morphglass_add_component_test(DisclosureGroup Views/DisclosureGroup/DisclosureGroupTests.cpp)
    morphglass_add_component_test(ControlGroup Views/ControlGroup/ControlGroupTests.cpp)
    morphglass_add_component_test(SearchController Controllers/SearchController/SearchControllerTests.cpp)
    morphglass_add_component_test(GridView Views/GridView/GridViewTests.cpp)
    morphglass_add_component_test(AsyncImageView Views/AsyncImageView/AsyncImageViewTests.cpp)
    morphglass_add_component_test(Form Views/Form/FormTests.cpp)
    morphglass_add_component_test(Interaction Interactions/InteractionTests.cpp)
    morphglass_add_component_test(CollectionViewList Views/CollectionViewList/CollectionViewListTests.cpp)
    morphglass_add_component_test(OutlineView Views/OutlineView/OutlineViewTests.cpp)
    morphglass_add_component_test(SegmentedControl Views/SegmentedControl/SegmentedControlTests.cpp)
    morphglass_add_component_test(Slider Views/Slider/SliderTests.cpp)
    morphglass_add_component_test(DeviceCardController Controllers/DeviceCardControllerTests.cpp)
    morphglass_add_component_test(HandwritingView Views/HandwritingView/HandwritingViewTests.cpp)
    morphglass_add_component_test(WelcomeController Controllers/WelcomeControllerTests.cpp)
    morphglass_add_component_test(NowPlayingView Views/NowPlayingView/NowPlayingViewTests.cpp)
    morphglass_add_component_test(PlayerView Views/PlayerView/PlayerViewTests.cpp)
morphglass_add_component_test(Stepper Views/Stepper/StepperTests.cpp)
morphglass_add_component_test(Table Views/Table/TableTests.cpp)
    morphglass_add_component_test(UndoManager Events/UndoManager/UndoManagerTests.cpp)
    morphglass_add_component_test(KeyCommand Events/KeyCommand/KeyCommandTests.cpp)
    morphglass_add_component_test(ActivityViewController Controllers/ActivityViewController/ActivityViewControllerTests.cpp)
    morphglass_add_component_test(NavigationTitleControl Views/NavigationTitleControl/NavigationTitleControlTests.cpp)
    morphglass_add_component_test(FindInteraction Interactions/FindInteractionTests.cpp)
    morphglass_add_component_test(FocusSystem Events/FocusSystem/FocusSystemTests.cpp)
    morphglass_add_component_test(Accessibility Accessibility/AccessibilityTests.cpp)
    morphglass_add_component_test(ReduceMotion Accessibility/ReduceMotionTests.cpp)
    morphglass_add_component_test(ReduceTransparency Accessibility/ReduceTransparencyTests.cpp)
    morphglass_add_component_test(DragAndDrop Interactions/DragAndDropTests.cpp)
    morphglass_add_component_test(BarButtonItemGroup Views/BarButtonItemGroup/BarButtonItemGroupTests.cpp)
    morphglass_add_component_test(LargeContentViewer Interactions/LargeContentViewerInteractionTests.cpp)
    morphglass_add_component_test(RightToLeft Views/CollectionView/RightToLeftTests.cpp)
    morphglass_add_component_test(WindowButtons Views/WindowButtons/WindowButtonsTests.cpp)
    morphglass_add_component_test(ShapeView Views/ShapeView/ShapeViewTests.cpp)
    morphglass_add_component_test(SymbolEffect Views/ImageView/SymbolEffectTests.cpp)
    morphglass_add_component_test(ContentTransition Views/Label/ContentTransitionTests.cpp)
    morphglass_add_component_test(Animator Animation/AnimatorTests.cpp)
    morphglass_add_component_test(Canvas Views/Canvas/CanvasTests.cpp)
    morphglass_add_component_test(TimelineView Views/TimelineView/TimelineViewTests.cpp)
    morphglass_add_component_test(ScrollTransition Interactions/ScrollTransitionTests.cpp)
    morphglass_add_component_test(ZoomTransition Controllers/ZoomTransitionTests.cpp)
    morphglass_add_component_test(ScrollViewZoom Views/ScrollView/ZoomTests.cpp)
    morphglass_add_component_test(ScrollEnd Views/ScrollView/ScrollEndTests.cpp)
    morphglass_add_component_test(Checkbox Views/Switch/CheckboxTests.cpp)
    morphglass_add_component_test(ControlTile Views/ControlTile/ControlTileTests.cpp)
    morphglass_add_component_test(ControlSlider Views/ControlTile/ControlSliderTests.cpp)
    morphglass_add_component_test(Dock Views/Dock/DockTests.cpp)
    morphglass_add_component_test(DockLayout Views/Dock/DockLayoutTests.cpp)
    morphglass_add_component_test(NotificationList Views/NotificationList/NotificationListTests.cpp)
    morphglass_add_component_test(WidgetView Views/Widget/WidgetViewTests.cpp)
    morphglass_add_component_test(WidgetBoardLayout Views/Widget/WidgetBoardLayoutTests.cpp)
    morphglass_add_component_test(WidgetBoard Views/Widget/WidgetBoardTests.cpp)
    morphglass_add_component_test(PosterView Views/PosterView/PosterViewTests.cpp)
    morphglass_add_component_test(FaceScanView Views/FaceScanView/FaceScanViewTests.cpp)
    morphglass_add_component_test(TipView Views/TipView/TipViewTests.cpp)
    morphglass_add_component_test(SelfSizing Views/CollectionView/SelfSizingTests.cpp)
    morphglass_add_component_test(SplitView Views/SplitView/SplitViewTests.cpp)
    morphglass_add_component_test(MatchedGeometry Animation/MatchedGeometryTests.cpp)
    morphglass_add_component_test(CollectionDragAndDrop Views/CollectionView/CollectionDragAndDropTests.cpp)
    morphglass_add_component_test(ScrollEdgeEffect Views/ScrollView/ScrollEdgeEffectTests.cpp)
    morphglass_add_component_test(BackgroundExtensionView Views/BackgroundExtensionView/BackgroundExtensionViewTests.cpp)
    morphglass_add_component_test(CornerConfiguration Views/View/CornerConfigurationTests.cpp)
    morphglass_add_component_test(SplitViewController Controllers/SplitViewController/SplitViewControllerTests.cpp)
    morphglass_add_component_test(GlassTransition Glass/GlassTransitionTests.cpp)
    morphglass_add_component_test(TextLoupeSession Interactions/TextLoupeSessionTests.cpp)
    morphglass_add_component_test(ColorSampler Interactions/ColorSamplerTests.cpp)
    morphglass_add_component_test(FontPickerViewController Controllers/FontPickerViewControllerTests.cpp)
    morphglass_add_component_test(TextFormattingViewController Controllers/TextFormattingViewControllerTests.cpp)
    morphglass_add_component_test(PickerView Views/PickerView/PickerViewTests.cpp)
    morphglass_add_component_test(ContentUnavailable Views/ContentUnavailable/ContentUnavailableTests.cpp)
    morphglass_add_component_test(PopoverPresentation Controllers/PopoverPresentationTests.cpp)
    morphglass_add_component_test(AlertController Controllers/AlertControllerTests.cpp)
    morphglass_add_component_test(ButtonMenu Views/Button/ButtonMenuTests.cpp)
    morphglass_add_component_test(ButtonConfiguration Views/Button/ButtonConfigurationTests.cpp)
    morphglass_add_component_test(TintAdjustment Views/View/TintAdjustmentTests.cpp)
    morphglass_add_component_test(FilePicker Application/FilePickerTests.cpp)
    morphglass_add_component_test(SearchBar Views/SearchBar/SearchBarTests.cpp)
    morphglass_add_component_test(TabBar Views/TabBar/TabBarTests.cpp)
    morphglass_add_component_test(TextView Views/TextView/TextViewTests.cpp)
    add_executable(MorphglassTextEditorTests Tests/Text/TextEditorTests.cpp)
    target_link_libraries(MorphglassTextEditorTests PRIVATE Morphglass::Morphglass)
    target_include_directories(MorphglassTextEditorTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME MorphglassTextEditorTests COMMAND MorphglassTextEditorTests)
    add_executable(MorphglassTextFieldTests Tests/Views/TextField/TextFieldTests.cpp)
    target_link_libraries(MorphglassTextFieldTests PRIVATE Morphglass::Morphglass)
    add_test(NAME MorphglassTextFieldTests COMMAND MorphglassTextFieldTests)
    add_executable(MorphglassLiquidLensTests Tests/Views/LiquidLens/LiquidLensTests.cpp)
    target_link_libraries(MorphglassLiquidLensTests PRIVATE Morphglass::Morphglass)
    add_test(NAME MorphglassLiquidLensTests COMMAND MorphglassLiquidLensTests)
    add_executable(MorphglassGestureTests Tests/Gestures/GestureTests.cpp)
    target_link_libraries(MorphglassGestureTests PRIVATE Morphglass::Morphglass)
    add_test(NAME MorphglassGestureTests COMMAND MorphglassGestureTests)
    add_executable(MorphglassGestureArbitrationTests Tests/Gestures/GestureArbitrationTests.cpp)
    target_link_libraries(MorphglassGestureArbitrationTests PRIVATE Morphglass::Morphglass)
    add_test(NAME MorphglassGestureArbitrationTests COMMAND MorphglassGestureArbitrationTests)
    add_executable(MorphglassHoverEventTests Tests/Events/HoverEventTests.cpp)
    target_link_libraries(MorphglassHoverEventTests PRIVATE Morphglass::Morphglass)
    target_include_directories(MorphglassHoverEventTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME MorphglassHoverEventTests COMMAND MorphglassHoverEventTests)
    add_executable(MorphglassScrollEventTests Tests/Events/ScrollEventTests.cpp)
    target_link_libraries(MorphglassScrollEventTests PRIVATE Morphglass::Morphglass)
    target_include_directories(MorphglassScrollEventTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME MorphglassScrollEventTests COMMAND MorphglassScrollEventTests)
    add_executable(MorphglassWheelEventInterpreterTests Tests/Platform/WheelEventInterpreterTests.cpp)
    target_link_libraries(MorphglassWheelEventInterpreterTests PRIVATE Morphglass::Morphglass)
    target_include_directories(MorphglassWheelEventInterpreterTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME MorphglassWheelEventInterpreterTests COMMAND MorphglassWheelEventInterpreterTests)
    add_executable(MorphglassAnimationFrameLoopTests Tests/Platform/AnimationFrameLoopTests.cpp)
    target_compile_features(MorphglassAnimationFrameLoopTests PRIVATE cxx_std_20)
    target_include_directories(MorphglassAnimationFrameLoopTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME MorphglassAnimationFrameLoopTests COMMAND MorphglassAnimationFrameLoopTests)
    add_executable(MorphglassPerformanceHintTests Tests/Platform/PerformanceHintTests.cpp)
    target_compile_features(MorphglassPerformanceHintTests PRIVATE cxx_std_20)
    target_include_directories(MorphglassPerformanceHintTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME MorphglassPerformanceHintTests COMMAND MorphglassPerformanceHintTests)
    add_executable(MorphglassPointerButtonTests Tests/Gestures/PointerButtonTests.cpp)
    target_link_libraries(MorphglassPointerButtonTests PRIVATE Morphglass::Morphglass)
    target_include_directories(MorphglassPointerButtonTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME MorphglassPointerButtonTests COMMAND MorphglassPointerButtonTests)
endif()


if(MORPHGLASS_BUILD_TESTS)
    find_package(Python3 COMPONENTS Interpreter)
    if(Python3_Interpreter_FOUND AND NOT CMAKE_CROSSCOMPILING)
        add_test(
            NAME MorphglassWebBuildScriptTests
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/script/web/test_build.py"
        )
    endif()
    find_package(Java COMPONENTS Development)
    if(Java_FOUND AND NOT CMAKE_CROSSCOMPILING)
        add_custom_target(MorphglassFrameTimesTests ALL
            COMMAND "${Java_JAVAC_EXECUTABLE}" -d "${CMAKE_CURRENT_BINARY_DIR}/FrameTimesTests"
                Platform/Android/java/io/github/niiihuel/morphglass/FrameTimes.java Tests/Platform/FrameTimesTests.java
            WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
        )
        add_test(NAME MorphglassFrameTimesTests COMMAND "${Java_JAVA_EXECUTABLE}"
            -cp "${CMAKE_CURRENT_BINARY_DIR}/FrameTimesTests" io.github.niiihuel.morphglass.FrameTimesTests
        )
    endif()
    # Every suite runs its layout passes under verification: a safe area, margin or subview order
    # that a skipped visit left stale fails the test that produced it.
    get_property(MORPHGLASS_TESTS DIRECTORY PROPERTY TESTS)
    set_property(TEST ${MORPHGLASS_TESTS} APPEND PROPERTY ENVIRONMENT "MORPHGLASS_LAYOUT_VERIFY=1")
    # The invalidation suite provokes a report on purpose and counts the reports itself.
    list(REMOVE_ITEM MORPHGLASS_TESTS MorphglassLayoutInvalidationTests)
    set_property(TEST ${MORPHGLASS_TESTS} APPEND PROPERTY FAIL_REGULAR_EXPRESSION "MORPHGLASS_LAYOUT_VERIFY")
endif()

set(MORPHGLASS_APPKIT_DEFAULT OFF)
if(APPLE AND CMAKE_SYSTEM_NAME STREQUAL "Darwin")
    set(MORPHGLASS_APPKIT_DEFAULT ON)
endif()
option(MORPHGLASS_BUILD_APPKIT "Build the macOS host and application" ${MORPHGLASS_APPKIT_DEFAULT})
if(MORPHGLASS_BUILD_APPKIT)
    if(NOT APPLE OR NOT CMAKE_SYSTEM_NAME STREQUAL "Darwin")
        message(FATAL_ERROR "MorphglassAppKit requires macOS")
    endif()
    include(cmake/AppKit.cmake)
endif()

set(MORPHGLASS_WEB_DEFAULT OFF)
if(EMSCRIPTEN)
    set(MORPHGLASS_WEB_DEFAULT ON)
endif()
option(MORPHGLASS_BUILD_WEB "Build the browser host and KitGallery for the web" ${MORPHGLASS_WEB_DEFAULT})
if(MORPHGLASS_BUILD_WEB)
    if(NOT EMSCRIPTEN)
        message(FATAL_ERROR "The web host requires Emscripten; build it with script/web/build.py")
    endif()
    include(cmake/Web.cmake)
endif()

option(MORPHGLASS_BUILD_UIKIT "Build the host of iOS and tvOS, and shared gallery scenes" OFF)
if(MORPHGLASS_BUILD_UIKIT)
    if(NOT CMAKE_SYSTEM_NAME MATCHES "^(iOS|tvOS)$")
        message(FATAL_ERROR "MorphglassUIKit requires iOS or tvOS")
    endif()
    include(cmake/UIKit.cmake)
endif()

set(MORPHGLASS_ANDROID_DEFAULT OFF)
if(ANDROID)
    set(MORPHGLASS_ANDROID_DEFAULT ON)
endif()
option(MORPHGLASS_BUILD_ANDROID "Build the Android host and KitGallery native library" ${MORPHGLASS_ANDROID_DEFAULT})
if(MORPHGLASS_BUILD_ANDROID)
    if(NOT ANDROID)
        message(FATAL_ERROR "MorphglassAndroid requires Android")
    endif()
    include(cmake/Android.cmake)
endif()

if(MORPHGLASS_BUILD_SDL)
    if(APPLE OR ANDROID OR EMSCRIPTEN)
        message(FATAL_ERROR "The SDL host is for Linux and Windows; this platform has its own")
    endif()
    include(cmake/SDL.cmake)
endif()

if(MORPHGLASS_BUILD_FFMPEG)
    include(cmake/FFmpeg.cmake)
endif()

# Tests drive contacts through the shared touch input support (Tests/Support/TouchInput.h), included
# root-relative; it builds digitizer frames with the header-only testing::TouchDigitizer.
if(MORPHGLASS_BUILD_TESTS)
    get_property(MORPHGLASS_TARGETS DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
    foreach(target IN LISTS MORPHGLASS_TARGETS)
        get_target_property(type ${target} TYPE)
        if(type STREQUAL "EXECUTABLE" AND target MATCHES "Tests$")
            target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
        endif()
    endforeach()
endif()
