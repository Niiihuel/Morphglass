//
//  Created by ktiays on 2026/9/22.
//  Copyright (c) 2026 ktiays. All rights reserved.
//
#pragma once
#include "Morphglass/Views/Control/Control.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include <array>
#include <memory>
#include <optional>
#include <string_view>

namespace morphglass {
class SegmentedControl;
class Slider;
} // namespace morphglass

class VisualEffectShowcaseView final : public morphglass::View {
    public:
    VisualEffectShowcaseView();

    ~VisualEffectShowcaseView() override;

    static std::shared_ptr<VisualEffectShowcaseView> create();

    const std::shared_ptr<morphglass::ScrollView> &scrollView() const;

    const std::shared_ptr<morphglass::Slider> &cornerRadiusSlider() const;

    const std::shared_ptr<morphglass::Slider> &spacingSlider() const;

    const std::shared_ptr<morphglass::Slider> &tintAmountSlider() const;

    const std::shared_ptr<morphglass::SegmentedControl> &wallpaperPicker() const;

    double blockCornerRadius() const;

    void applyBlockCornerRadius(double radius);

    void applyGlassSpacing(double spacing);

    // Previews a glass tint amount, clear (0) to tinted (1), in the showcase's glass alone; nullopt follows
    // the system again.
    void applyGlassTintAmount(std::optional<double> amount);

    protected:
    void layoutSubviews() override;

    void safeAreaInsetsDidChange() override;

    private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

enum class GalleryComponent : size_t {
    TabBar,
    SegmentedControl,
    Switch,
    LiquidLens,
    ControlAndFlex,
    ImageView,
    View,
    Button,
    Text,
    ScrollView,
    Navigation,
    CollectionView,
    Alert,
    Slider,
    VisualEffect,
    ProgressView,
    ActivityIndicator,
    Stepper,
    PageControl,
    Pointer,
    PickerView,
    ContextMenu,
    RoutePicker,
    TextField,
    StackView,
    PageViewController,
    TabBarController,
    RefreshControl,
    CalendarView,
    Toolbar,
    DatePicker,
    ContentUnavailable,
    Popover,
    TextView,
    SearchBar,
    TableView,
    ColorWell,
    Gauge,
    DisclosureGroup,
    ControlGroup,
    SearchController,
    GridView,
    AsyncImageView,
    MeshGradientView,
    Form,
    Outline,
    Interactions,
    Table,
    Document,
    DragAndDrop,
    Shapes,
    SymbolEffects,
    ContentTransitions,
    Animators,
    Canvas,
    ScrollTransitions,
    ZoomTransition,
    Zooming,
    Tips,
    SplitView,
    MatchedGeometry,
    ListDragAndDrop,
    ScrollEdges,
    BackgroundExtension,
    Corners,
    SplitViewController,
    GlassTransitions,
    TextLoupe,
    FontPicker,
    Sheet,
    TextFormatting,
    Player,
    NowPlaying,
    DeviceCard,
    Welcome,
    FilePicker,
    Charts,
    ControlTile,
    PosterView,
    Count
};

inline constexpr size_t galleryCatalogSize = static_cast<size_t>(GalleryComponent::Count);

size_t galleryComponentCount();

std::string_view galleryComponentName(size_t index);

// What the website says of a component.
std::string_view galleryComponentDescription(size_t index);
