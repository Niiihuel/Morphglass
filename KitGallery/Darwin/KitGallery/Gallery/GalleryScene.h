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
    Count
};

inline constexpr size_t galleryCatalogSize = static_cast<size_t>(GalleryComponent::Count);

class GalleryScene : public morphglass::View {
    public:
    static std::shared_ptr<GalleryScene> create();

    size_t selectedIndex() const;

    std::shared_ptr<morphglass::View> preview() const;

    void selectComponent(size_t index);

    protected:
    void layoutSubviews() override;

    private:
    void configure();

    size_t selectedIndex_ = 0;
    std::shared_ptr<morphglass::View> sidebar_;
    std::shared_ptr<morphglass::ScrollView> sidebarScroll_;
    std::shared_ptr<morphglass::Label> heading_;
    std::shared_ptr<morphglass::Label> title_;
    std::shared_ptr<morphglass::Label> detail_;
    std::shared_ptr<morphglass::Control> reset_;
    std::array<std::shared_ptr<morphglass::Control>, galleryCatalogSize> items_;
    std::shared_ptr<morphglass::View> preview_;
};

size_t galleryComponentCount();

std::string_view galleryComponentName(size_t index);

std::string_view galleryComponentDescription(size_t index);

std::shared_ptr<morphglass::View> makeGalleryPreview(size_t index);
