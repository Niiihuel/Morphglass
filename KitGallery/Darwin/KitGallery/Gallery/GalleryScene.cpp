//
//  Created by ktiays on 2026/9/22.
//  Copyright (c) 2026 ktiays. All rights reserved.
//
#include "KitGallery/Darwin/KitGallery/Gallery/GalleryScene.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Wallpaper/GalleryWallpaper.h"
#include "Source/Application/Internal/GlobalState.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/SegmentedControl/SegmentedControl.h"
#include "Morphglass/Views/Slider/Slider.h"
#include "Morphglass/Views/Stepper/Stepper.h"
#include "Morphglass/Views/Switch/Switch.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include <algorithm>
#include <cmath>
#include <optional>

namespace {
const std::array<std::string_view, galleryCatalogSize> names = {
    "Tab Bar",
    "Segmented Control",
    "Switch",
    "Liquid Lens",
    "Control & Flex",
    "Image View",
    "View",
    "Button",
    "Text",
    "Scroll View",
    "Navigation",
    "Collection View",
    "Alert",
    "Slider",
    "Visual Effect",
    "Progress View",
    "Activity Indicator",
    "Stepper",
    "Page Control",
    "Pointer",
    "Picker View",
    "Context Menu",
    "Route Picker",
    "Text Field",
    "Stack View",
    "Page View Controller",
    "Tab Bar Controller",
    "Refresh Control",
    "Calendar View",
    "Toolbar",
    "Date Picker",
    "Content Unavailable",
    "Popover",
    "Text View",
    "Search Bar",
    "Table View",
    "Color Well",
    "Gauge",
    "Disclosure Group",
    "Control Group",
    "Search Controller",
    "Grid",
    "Async Image",
    "Mesh Gradient",
    "Form",
    "Outline",
    "Edit Menu & Tool Tips",
    "Table & Inspector",
    "Document",
    "Drag & Drop",
    "Shapes & Gradients",
    "Symbol Effects",
    "Text Transitions",
    "Animators",
    "Canvas & Timeline",
    "Scroll Transitions",
    "Zoom Transition",
    "Zooming",
    "Tips",
    "Split View",
    "Matched Geometry",
    "Dragging in Lists",
    "Scroll Edge Effects",
    "Background Extension",
    "Corners",
    "Split View Controller",
    "Glass Transitions",
    "Text Loupe",
    "Font Picker",
    "Sheet",
    "Text Formatting",
    "Video Player",
    "Now Playing",
    "Device Card",
    "Welcome",
    "File Picker",
    "Charts",
    "Control Tile",
    "Posters & Cards"
};
const std::array<std::string_view, galleryCatalogSize> descriptions = {
    "Tap a tab, or hold and drag the selection lens.",
    "Selection, disabled segments, sizing and momentary interaction.",
    "Tap or drag. Left: enabled off/on. Right: disabled off/on.",
    "Shared liquid material in switches and the tab bar. Hold and drag to lift.",
    "Press and drag to inspect deformation and spring recovery.",
    "Wallpaper: resize, aspect fit and aspect fill (left to right).",
    "Hierarchy, corner radii and clipping. Left allows its child to overflow.",
    "Stateful titles, configurations, selection toggles and disabled appearance.",
    "Native text layout: multilingual runs, wrapping, truncation and baselines. Resize to reflow.",
    "Drag vertically, or swipe the horizontal pages. Grab a moving scroll to interrupt it.",
    "Push and pop pages. Preview Back lets you inspect progress, finish, or cancel.",
    "Compositional layout: swipe the centered carousel, scroll past the pinned headers, tap to select.",
    "Present alerts with one to three actions, and preferred, destructive and disabled actions.",
    "Drag the glass thumb, inspect Control Center platter blur, tinting and value icons.",
    "All system, light, dark and classic blur materials, vibrancy hierarchy, and liquid glass over live "
    "wallpapers.",
    "Animated determinate progress in default and bar styles with custom track and fill tints.",
    "Indeterminate 8-spoke spinner in medium and large styles with color overrides and playback.",
    "Increment and decrement values with wrapping, autorepeat acceleration and disabled states.",
    "Interactive capsule page dots with prominent platters, tap stepping and continuous scrubbing.",
    "Mouse and trackpad: pointer effects and shapes, regions, bar buttons, wheel scrolling, pinch, secondary "
    "click and pointer lock.",
    "Choose a column count and row style, then spin a wheel or tap a row.",
    "Long-press or right-click targets for rich previews, compact menus, layouts, submenus, deferred loading "
    "and collection items.",
    "Open a picker, choose an output, and drag the selected one to change its volume.",
    "Type, select, copy and paste. Tab moves between the fields, and a secondary click opens their menu.",
    "Rows and columns: change the axis, distribution, alignment and spacing, and hide a view.",
    "Swipe between wallpapers, or tap and drag along the dots.",
    "Switch pages, hide the bar and show an accessory above it.",
    "Pull a list down to refresh it.",
    "Browse months and select decorated days.",
    "Actions on floating glass, grouped, prominent or in a menu.",
    "Dates, times and durations, on wheels or a calendar.",
    "What a screen says when it has nothing to show.",
    "Content on glass, next to the control it came from.",
    "Edit a note with multiple paragraphs and scroll to the selection.",
    "Filter places and collections, choose a scope and submit a query.",
    "Rows in sections, edited, moved and indexed",
    "A color, and the picker it opens",
    "Values within a range",
    "Content on demand, group boxes",
    "Joined buttons, links and paste",
    "Search a screen, with tokens",
    "Cells that line up in columns, and views that fit the room.",
    "An image that loads, with a placeholder in the meantime.",
    "Smooth colors between the points of a grid.",
    "Controls for entering data, with every kind of picker.",
    "A list whose rows expand to show what is inside.",
    "Commands beside a point, and help under the pointer.",
    "Rows of several values, with the details of one beside them.",
    "Rename, undo, find, share and shortcuts",
    "Lifted previews, piles and places to drop",
    "Outlines, lines and gradients that animate",
    "Symbols that bounce, light up and change",
    "Numbers that roll and texts that fade",
    "Animations in phases, by keyframes and by hand",
    "Drawing by code, and views that follow the clock",
    "Views that change as they come in and go",
    "Pages that grow from a view and are dragged back to it.",
    "A scroll view that makes its content larger under two fingers.",
    "Short advice next to what it is about, until it is of no use.",
    "Views with lines between them that drag.",
    "Views in different places that are the same thing.",
    "Rows and tiles that change places, go to another list and enter a folder.",
    "Content that fades under what floats over it.",
    "A picture that goes on under the sidebar.",
    "Corners that follow those around them.",
    "Columns that hide, cover, or push each other",
    "Glass that parts, joins and turns into other glass",
    "A loupe over any view while a finger moves",
    "Choose one of the platform's fonts",
    "Heights, glass and opaque sheets, and a view behind without dimming",
    "The panel that formats the selected text",
    "Tap the video for its controls. Drag the bar, choose a speed, fill the screen.",
    "Touch the picture to fill the screen. Slide the card to the left to clear it.",
    "Choose a device, as if its case were open near you. Drag the card down to close it.",
    "A line of glass writes a word by hand. Show the first screen of an app, and go on from it.",
    "Photos and files of the person, in the system's own picker.",
    "Bars, lines, areas, points and pies that move from one value to the next.",
    "The switches and buttons of a control center, in three sizes.",
    "Shelves of pictures with their titles, and cards. On a television they come closer with the focus."
};
} // namespace

struct VisualEffectShowcaseView::Impl {
    struct SectionBadge {
        std::shared_ptr<morphglass::VisualEffectView> platter;
        std::shared_ptr<morphglass::VisualEffectView> vibrancy;
        std::shared_ptr<morphglass::Label> label;
    };

    struct GlassTile {
        std::shared_ptr<morphglass::VisualEffectView> card;
        std::shared_ptr<morphglass::ImageView> icon;
        std::shared_ptr<morphglass::Label> title;
        std::shared_ptr<morphglass::Label> subtitle;
    };

    struct GlassContainerPill {
        std::shared_ptr<morphglass::VisualEffectView> pill;
        std::shared_ptr<morphglass::Label> label;
    };

    struct SystemMaterialTile {
        std::shared_ptr<morphglass::VisualEffectView> card;
        std::shared_ptr<morphglass::VisualEffectView> titleVibrancy;
        std::shared_ptr<morphglass::Label> title;
        std::shared_ptr<morphglass::VisualEffectView> subtitleVibrancy;
        std::shared_ptr<morphglass::Label> subtitle;
        std::shared_ptr<morphglass::VisualEffectView> fillVibrancy;
        std::shared_ptr<morphglass::View> accentBar;
    };

    struct ClassicBlurTile {
        std::shared_ptr<morphglass::VisualEffectView> card;
        std::shared_ptr<morphglass::Label> title;
        std::shared_ptr<morphglass::VisualEffectView> subtitleVibrancy;
        std::shared_ptr<morphglass::Label> subtitle;
    };

    struct VibrancyTextRow {
        std::shared_ptr<morphglass::VisualEffectView> vibrancy;
        std::shared_ptr<morphglass::Label> title;
        std::shared_ptr<morphglass::Label> apiName;
    };

    struct VibrancyFillItem {
        std::shared_ptr<morphglass::VisualEffectView> fillVibrancy;
        std::shared_ptr<morphglass::View> swatch;
        std::shared_ptr<morphglass::VisualEffectView> labelVibrancy;
        std::shared_ptr<morphglass::Label> caption;
    };

    std::shared_ptr<GalleryWallpaperView> wallpaper;
    std::shared_ptr<morphglass::ScrollView> scroll;

    std::shared_ptr<morphglass::VisualEffectView> inspectorPlatter;
    std::shared_ptr<morphglass::VisualEffectView> inspectorPrimaryVibrancy;
    std::shared_ptr<morphglass::VisualEffectView> inspectorSecondaryVibrancy;
    std::shared_ptr<morphglass::Label> wallpaperHeading;
    std::shared_ptr<morphglass::SegmentedControl> wallpaperPicker;
    std::shared_ptr<morphglass::Label> radiusTitle;
    std::shared_ptr<morphglass::Label> radiusReadout;
    std::shared_ptr<morphglass::Slider> cornerRadiusSlider;
    std::shared_ptr<morphglass::Label> spacingTitle;
    std::shared_ptr<morphglass::Label> spacingReadout;
    std::shared_ptr<morphglass::Slider> spacingSlider;
    std::shared_ptr<morphglass::Label> tintAmountTitle;
    std::shared_ptr<morphglass::Label> tintAmountReadout;
    std::shared_ptr<morphglass::Button> tintAmountResetButton;
    std::shared_ptr<morphglass::Slider> tintAmountSlider;

    std::array<SectionBadge, 6> badges;
    std::array<GlassTile, 4> glassTiles;
    std::shared_ptr<morphglass::VisualEffectView> glassContainer;
    std::array<GlassContainerPill, 3> containerPills;
    std::array<SystemMaterialTile, 5> adaptiveTiles;
    std::array<SystemMaterialTile, 5> lightTiles;
    std::array<SystemMaterialTile, 5> darkTiles;
    std::array<ClassicBlurTile, 5> classicTiles;

    std::shared_ptr<morphglass::VisualEffectView> vibrancyPlatter;
    std::array<VibrancyTextRow, 4> vibrancyTextRows;
    std::shared_ptr<morphglass::VisualEffectView> separatorVibrancy;
    std::shared_ptr<morphglass::Label> separatorLabel;
    std::shared_ptr<morphglass::View> separatorLine;
    std::array<VibrancyFillItem, 3> vibrancyFills;

    double blockCornerRadius = 20.0;
    double glassSpacing = 24.0;
    // The amount previewed in place of the system's.
    std::optional<double> tintAmountOverride;
    morphglass::detail::Subscription glassTintSubscription;

    void showTintAmount() {
        const double amount =
            tintAmountOverride.value_or(morphglass::detail::GlobalState::shared().glassTintAmount());
        tintAmountSlider->setValue(static_cast<float>(amount));
        tintAmountReadout->setText(std::to_string(static_cast<int>(std::round(amount * 100.0))) + "%");
        tintAmountResetButton->setHidden(!tintAmountOverride);
    }
};

VisualEffectShowcaseView::VisualEffectShowcaseView() : impl_(std::make_unique<Impl>()) {}

VisualEffectShowcaseView::~VisualEffectShowcaseView() = default;

std::shared_ptr<VisualEffectShowcaseView> VisualEffectShowcaseView::create() {
    auto showcase = std::make_shared<VisualEffectShowcaseView>();
    auto &d = *showcase->impl_;

    d.wallpaper = std::make_shared<GalleryWallpaperView>(GalleryWallpaper::Coast);
    showcase->addSubview(d.wallpaper);

    d.scroll = std::make_shared<morphglass::ScrollView>();
    d.scroll->setBackgroundColor(morphglass::Color::clear());
    d.scroll->setAlwaysBounceVertical(true);
    d.scroll->setDelaysContentTouches(false);
    showcase->addSubview(d.scroll);

    const std::string wallpaperGroup =
        "VisualEffectShowcase.Wallpaper." + std::to_string(showcase->layer()->renderID());
    // Inspector platter over chrome material.
    auto inspectorBlur =
        morphglass::BlurEffect::effectWithStyle(morphglass::BlurEffectStyle::SystemChromeMaterial);
    d.inspectorPlatter = std::make_shared<morphglass::VisualEffectView>(inspectorBlur, wallpaperGroup);
    d.inspectorPlatter->setContinuousCornerRadius(22.0);
    d.scroll->addSubview(d.inspectorPlatter);

    d.inspectorPrimaryVibrancy = std::make_shared<morphglass::VisualEffectView>(
        morphglass::VibrancyEffect::effectForBlurEffect(inspectorBlur, morphglass::VibrancyEffectStyle::Label)
    );
    d.inspectorPrimaryVibrancy->setUserInteractionEnabled(false);
    d.inspectorPlatter->contentView()->addSubview(d.inspectorPrimaryVibrancy);

    d.inspectorSecondaryVibrancy =
        std::make_shared<morphglass::VisualEffectView>(morphglass::VibrancyEffect::effectForBlurEffect(
            inspectorBlur, morphglass::VibrancyEffectStyle::SecondaryLabel
        ));
    d.inspectorSecondaryVibrancy->setUserInteractionEnabled(false);
    d.inspectorPlatter->contentView()->addSubview(d.inspectorSecondaryVibrancy);

    d.wallpaperHeading = std::make_shared<morphglass::Label>();
    d.wallpaperHeading->setFont(morphglass::Font::systemFont(11, morphglass::FontWeight::Semibold));
    d.wallpaperHeading->setText("BACKDROP WALLPAPER");
    d.inspectorSecondaryVibrancy->contentView()->addSubview(d.wallpaperHeading);

    d.wallpaperPicker = std::make_shared<morphglass::SegmentedControl>();
    d.wallpaperPicker->setSegments({{"Coast"}, {"Waves"}, {"Sunset"}, {"Mountains"}});
    d.wallpaperPicker->setSelectedSegmentIndex(0);
    const std::weak_ptr<GalleryWallpaperView> weakWallpaper = d.wallpaper;
    const std::weak_ptr<morphglass::SegmentedControl> weakPicker = d.wallpaperPicker;
    d.wallpaperPicker->setAction([weakWallpaper, weakPicker](auto) {
        const auto wallpaper = weakWallpaper.lock();
        const auto picker = weakPicker.lock();
        if (!wallpaper || !picker || !picker->selectedSegmentIndex()) {
            return;
        }
        constexpr std::array<GalleryWallpaper, 4> choices = {
            GalleryWallpaper::Coast,
            GalleryWallpaper::Waves,
            GalleryWallpaper::Sunset,
            GalleryWallpaper::Mountains,
        };
        const size_t idx = std::min(*picker->selectedSegmentIndex(), choices.size() - 1);
        wallpaper->setWallpaper(choices[idx]);
    });
    d.inspectorPlatter->contentView()->addSubview(d.wallpaperPicker);

    d.radiusTitle = std::make_shared<morphglass::Label>();
    d.radiusTitle->setFont(morphglass::Font::systemFont(13, morphglass::FontWeight::Semibold));
    d.radiusTitle->setText("Block Corner Radius");
    d.inspectorPrimaryVibrancy->contentView()->addSubview(d.radiusTitle);

    d.radiusReadout = std::make_shared<morphglass::Label>();
    d.radiusReadout->setFont(morphglass::Font::systemFont(13, morphglass::FontWeight::Semibold));
    d.radiusReadout->setTextAlignment(morphglass::TextAlignment::Right);
    d.radiusReadout->setText("20 pt");
    d.inspectorSecondaryVibrancy->contentView()->addSubview(d.radiusReadout);

    d.cornerRadiusSlider = std::make_shared<morphglass::Slider>();
    d.cornerRadiusSlider->setMinimumValue(0.0f);
    d.cornerRadiusSlider->setMaximumValue(34.0f);
    d.cornerRadiusSlider->setValue(20.0f);
    d.cornerRadiusSlider->setMinimumValueImage(morphglass::Image::systemNamed("square.on.square"));
    d.cornerRadiusSlider->setMaximumValueImage(morphglass::Image::systemNamed("circlebadge.fill"));
    const std::weak_ptr<VisualEffectShowcaseView> weakShowcase = showcase;
    const std::weak_ptr<morphglass::Slider> weakRadiusSlider = d.cornerRadiusSlider;
    d.cornerRadiusSlider->setAction([weakShowcase, weakRadiusSlider](auto) {
        const auto owner = weakShowcase.lock();
        const auto slider = weakRadiusSlider.lock();
        if (owner && slider) {
            owner->applyBlockCornerRadius(slider->value());
        }
    });
    d.inspectorPlatter->contentView()->addSubview(d.cornerRadiusSlider);

    d.spacingTitle = std::make_shared<morphglass::Label>();
    d.spacingTitle->setFont(morphglass::Font::systemFont(13, morphglass::FontWeight::Semibold));
    d.spacingTitle->setText("Glass Merge Spacing");
    d.inspectorPrimaryVibrancy->contentView()->addSubview(d.spacingTitle);

    d.spacingReadout = std::make_shared<morphglass::Label>();
    d.spacingReadout->setFont(morphglass::Font::systemFont(13, morphglass::FontWeight::Semibold));
    d.spacingReadout->setTextAlignment(morphglass::TextAlignment::Right);
    d.spacingReadout->setText("24 pt");
    d.inspectorSecondaryVibrancy->contentView()->addSubview(d.spacingReadout);

    d.spacingSlider = std::make_shared<morphglass::Slider>();
    d.spacingSlider->setMinimumValue(0.0f);
    d.spacingSlider->setMaximumValue(44.0f);
    d.spacingSlider->setValue(24.0f);
    d.spacingSlider->setMinimumValueImage(morphglass::Image::systemNamed("rectangle.split.3x1"));
    d.spacingSlider->setMaximumValueImage(morphglass::Image::systemNamed("drop.halffull"));
    const std::weak_ptr<morphglass::Slider> weakSpacingSlider = d.spacingSlider;
    d.spacingSlider->setAction([weakShowcase, weakSpacingSlider](auto) {
        const auto owner = weakShowcase.lock();
        const auto slider = weakSpacingSlider.lock();
        if (owner && slider) {
            owner->applyGlassSpacing(slider->value());
        }
    });
    d.inspectorPlatter->contentView()->addSubview(d.spacingSlider);

    d.tintAmountTitle = std::make_shared<morphglass::Label>();
    d.tintAmountTitle->setFont(morphglass::Font::systemFont(13, morphglass::FontWeight::Semibold));
    d.tintAmountTitle->setText("Glass Tint Amount");
    d.inspectorPrimaryVibrancy->contentView()->addSubview(d.tintAmountTitle);

    d.tintAmountReadout = std::make_shared<morphglass::Label>();
    d.tintAmountReadout->setFont(morphglass::Font::systemFont(13, morphglass::FontWeight::Semibold));
    d.tintAmountReadout->setTextAlignment(morphglass::TextAlignment::Right);
    d.inspectorSecondaryVibrancy->contentView()->addSubview(d.tintAmountReadout);

    d.tintAmountResetButton = std::make_shared<morphglass::Button>(morphglass::ButtonType::System);
    d.tintAmountResetButton->setTitle("Reset");
    d.tintAmountResetButton->setTitleFontSize(13);
    d.tintAmountResetButton->setTitleFontWeight(morphglass::FontWeight::Semibold);
    d.tintAmountResetButton->setAction([weakShowcase](auto) {
        if (const auto owner = weakShowcase.lock()) {
            owner->applyGlassTintAmount(std::nullopt);
        }
    });
    d.inspectorPlatter->contentView()->addSubview(d.tintAmountResetButton);

    d.tintAmountSlider = std::make_shared<morphglass::Slider>();
    d.tintAmountSlider->setMinimumValueImage(morphglass::Image::systemNamed("circle"));
    d.tintAmountSlider->setMaximumValueImage(morphglass::Image::systemNamed("circle.fill"));
    const std::weak_ptr<morphglass::Slider> weakTintAmountSlider = d.tintAmountSlider;
    d.tintAmountSlider->setAction([weakShowcase, weakTintAmountSlider](auto) {
        const auto owner = weakShowcase.lock();
        const auto slider = weakTintAmountSlider.lock();
        if (owner && slider) {
            owner->applyGlassTintAmount(slider->value());
        }
    });
    d.inspectorPlatter->contentView()->addSubview(d.tintAmountSlider);
    d.showTintAmount();
    d.glassTintSubscription =
        morphglass::detail::GlobalState::shared().observeGlassTintAmount([weakShowcase] {
            if (const auto owner = weakShowcase.lock()) {
                owner->impl_->showTintAmount();
            }
        });

    // Frosted section header capsules.
    constexpr std::array<const char *, 6> sectionTitles = {
        "LIQUID GLASS",
        "ADAPTIVE SYSTEM MATERIALS",
        "LIGHT SYSTEM MATERIALS",
        "DARK SYSTEM MATERIALS",
        "CLASSIC BLUR STYLES",
        "VIBRANCY HIERARCHY",
    };
    for (size_t i = 0; i < sectionTitles.size(); ++i) {
        auto badgeBlur =
            morphglass::BlurEffect::effectWithStyle(morphglass::BlurEffectStyle::SystemChromeMaterial);
        auto platter = std::make_shared<morphglass::VisualEffectView>(badgeBlur, wallpaperGroup);
        platter->setContinuousCornerRadius(13.0);
        platter->setUserInteractionEnabled(false);
        auto vibrancy = std::make_shared<morphglass::VisualEffectView>(
            morphglass::VibrancyEffect::effectForBlurEffect(badgeBlur, morphglass::VibrancyEffectStyle::Label)
        );
        vibrancy->setUserInteractionEnabled(false);
        auto caption = std::make_shared<morphglass::Label>();
        caption->setFont(morphglass::Font::systemFont(11, morphglass::FontWeight::Semibold));
        caption->setText(sectionTitles[i]);
        vibrancy->contentView()->addSubview(caption);
        platter->contentView()->addSubview(vibrancy);
        d.scroll->addSubview(platter);
        d.badges[i] = {platter, vibrancy, caption};
    }

    // Section 1: Glass tiles + GlassContainerEffect merging stage.
    struct GlassSpec {
        const char *title;
        const char *subtitle;
        const char *symbol;
        morphglass::GlassEffectStyle style;
        bool interactive;
    };

    constexpr std::array<GlassSpec, 4> glassSpecs = {{
        {"Regular", "GlassEffectStyle::Regular", "sparkles", morphglass::GlassEffectStyle::Regular, false},
        {"Clear", "GlassEffectStyle::Clear", "drop.halffull", morphglass::GlassEffectStyle::Clear, false},
        {"Interactive Regular", "Press & drag flex", "hand.tap", morphglass::GlassEffectStyle::Regular, true},
        {"Interactive Clear", "Press & drag flex", "hand.tap", morphglass::GlassEffectStyle::Clear, true},
    }};
    for (size_t i = 0; i < glassSpecs.size(); ++i) {
        auto effect = morphglass::GlassEffect::effectWithStyle(glassSpecs[i].style);
        effect->setInteractive(glassSpecs[i].interactive);
        auto card = std::make_shared<morphglass::VisualEffectView>(effect, wallpaperGroup);
        card->setUserInteractionEnabled(glassSpecs[i].interactive);

        auto icon =
            std::make_shared<morphglass::ImageView>(morphglass::Image::systemNamed(glassSpecs[i].symbol));
        icon->setContentGravity(lightmorph::ContentGravity::ResizeAspect);
        icon->setTintColor(morphglass::Color::label());
        icon->setUserInteractionEnabled(false);
        card->contentView()->addSubview(icon);

        auto title = std::make_shared<morphglass::Label>();
        title->setFont(morphglass::Font::systemFont(14, morphglass::FontWeight::Semibold));
        title->setTextColor(morphglass::Color::label());
        title->setText(glassSpecs[i].title);
        card->contentView()->addSubview(title);

        auto subtitle = std::make_shared<morphglass::Label>();
        subtitle->setFont(morphglass::Font::systemFont(11, morphglass::FontWeight::Regular));
        subtitle->setTextColor(morphglass::Color::secondaryLabel());
        subtitle->setText(glassSpecs[i].subtitle);
        card->contentView()->addSubview(subtitle);

        d.scroll->addSubview(card);
        d.glassTiles[i] = {card, icon, title, subtitle};
    }

    d.glassContainer = std::make_shared<morphglass::VisualEffectView>(
        morphglass::GlassContainerEffect::effectWithSpacing(d.glassSpacing), wallpaperGroup
    );
    d.scroll->addSubview(d.glassContainer);

    constexpr std::array<std::pair<const char *, morphglass::GlassEffectStyle>, 3> containerSpecs = {{
        {"Regular A", morphglass::GlassEffectStyle::Regular},
        {"Regular B", morphglass::GlassEffectStyle::Regular},
        {"Clear", morphglass::GlassEffectStyle::Clear},
    }};
    for (size_t i = 0; i < containerSpecs.size(); ++i) {
        auto effect = morphglass::GlassEffect::effectWithStyle(containerSpecs[i].second);
        effect->setInteractive(true);
        auto pill = std::make_shared<morphglass::VisualEffectView>(effect);
        auto caption = std::make_shared<morphglass::Label>();
        caption->setFont(morphglass::Font::systemFont(14, morphglass::FontWeight::Semibold));
        caption->setTextColor(morphglass::Color::label());
        caption->setTextAlignment(morphglass::TextAlignment::Center);
        caption->setText(containerSpecs[i].first);
        pill->contentView()->addSubview(caption);
        d.glassContainer->contentView()->addSubview(pill);
        d.containerPills[i] = {pill, caption};
    }

    // Helper for System Material tiles (Adaptive, Light, Dark).
    const auto makeSystemTile = [&](const char *titleText,
                                    const char *subtitleText,
                                    morphglass::BlurEffectStyle style) -> Impl::SystemMaterialTile {
        auto blur = morphglass::BlurEffect::effectWithStyle(style);
        auto card = std::make_shared<morphglass::VisualEffectView>(blur, wallpaperGroup);
        card->setUserInteractionEnabled(false);

        auto titleVibrancy = std::make_shared<morphglass::VisualEffectView>(
            morphglass::VibrancyEffect::effectForBlurEffect(blur, morphglass::VibrancyEffectStyle::Label)
        );
        titleVibrancy->setUserInteractionEnabled(false);
        auto title = std::make_shared<morphglass::Label>();
        title->setFont(morphglass::Font::systemFont(14, morphglass::FontWeight::Semibold));
        title->setText(titleText);
        titleVibrancy->contentView()->addSubview(title);
        card->contentView()->addSubview(titleVibrancy);

        auto subtitleVibrancy =
            std::make_shared<morphglass::VisualEffectView>(morphglass::VibrancyEffect::effectForBlurEffect(
                blur, morphglass::VibrancyEffectStyle::SecondaryLabel
            ));
        subtitleVibrancy->setUserInteractionEnabled(false);
        auto subtitle = std::make_shared<morphglass::Label>();
        subtitle->setFont(morphglass::Font::systemFont(11, morphglass::FontWeight::Regular));
        subtitle->setText(subtitleText);
        subtitleVibrancy->contentView()->addSubview(subtitle);
        card->contentView()->addSubview(subtitleVibrancy);

        auto fillVibrancy = std::make_shared<morphglass::VisualEffectView>(
            morphglass::VibrancyEffect::effectForBlurEffect(blur, morphglass::VibrancyEffectStyle::Fill)
        );
        fillVibrancy->setUserInteractionEnabled(false);
        auto accentBar = std::make_shared<morphglass::View>();
        accentBar->setBackgroundColor(morphglass::Color::white());
        accentBar->layer()->setCornerRadius(2.0);
        accentBar->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
        fillVibrancy->contentView()->addSubview(accentBar);
        card->contentView()->addSubview(fillVibrancy);

        d.scroll->addSubview(card);
        return {card, titleVibrancy, title, subtitleVibrancy, subtitle, fillVibrancy, accentBar};
    };

    // Section 2: Adaptive System Materials (5 styles).
    constexpr std::array<std::tuple<const char *, const char *, morphglass::BlurEffectStyle>, 5>
        adaptiveSpecs = {{
            {"Ultra Thin", "systemUltraThinMaterial", morphglass::BlurEffectStyle::SystemUltraThinMaterial},
            {"Thin", "systemThinMaterial", morphglass::BlurEffectStyle::SystemThinMaterial},
            {"Regular", "systemMaterial", morphglass::BlurEffectStyle::SystemMaterial},
            {"Thick", "systemThickMaterial", morphglass::BlurEffectStyle::SystemThickMaterial},
            {"Chrome", "systemChromeMaterial", morphglass::BlurEffectStyle::SystemChromeMaterial},
        }};
    for (size_t i = 0; i < adaptiveSpecs.size(); ++i) {
        const auto &[t, s, st] = adaptiveSpecs[i];
        d.adaptiveTiles[i] = makeSystemTile(t, s, st);
    }

    // Section 3: Light System Materials (5 styles).
    constexpr std::array<std::tuple<const char *, const char *, morphglass::BlurEffectStyle>, 5> lightSpecs =
        {{
            {"Ultra Thin Light",
             "systemUltraThinMaterialLight",
             morphglass::BlurEffectStyle::SystemUltraThinMaterialLight},
            {"Thin Light", "systemThinMaterialLight", morphglass::BlurEffectStyle::SystemThinMaterialLight},
            {"Regular Light", "systemMaterialLight", morphglass::BlurEffectStyle::SystemMaterialLight},
            {"Thick Light",
             "systemThickMaterialLight",
             morphglass::BlurEffectStyle::SystemThickMaterialLight},
            {"Chrome Light",
             "systemChromeMaterialLight",
             morphglass::BlurEffectStyle::SystemChromeMaterialLight},
        }};
    for (size_t i = 0; i < lightSpecs.size(); ++i) {
        const auto &[t, s, st] = lightSpecs[i];
        d.lightTiles[i] = makeSystemTile(t, s, st);
    }

    // Section 4: Dark System Materials (5 styles).
    constexpr std::array<std::tuple<const char *, const char *, morphglass::BlurEffectStyle>, 5> darkSpecs = {
        {
            {"Ultra Thin Dark",
             "systemUltraThinMaterialDark",
             morphglass::BlurEffectStyle::SystemUltraThinMaterialDark},
            {"Thin Dark", "systemThinMaterialDark", morphglass::BlurEffectStyle::SystemThinMaterialDark},
            {"Regular Dark", "systemMaterialDark", morphglass::BlurEffectStyle::SystemMaterialDark},
            {"Thick Dark", "systemThickMaterialDark", morphglass::BlurEffectStyle::SystemThickMaterialDark},
            {"Chrome Dark",
             "systemChromeMaterialDark",
             morphglass::BlurEffectStyle::SystemChromeMaterialDark},
        }
    };
    for (size_t i = 0; i < darkSpecs.size(); ++i) {
        const auto &[t, s, st] = darkSpecs[i];
        d.darkTiles[i] = makeSystemTile(t, s, st);
    }

    // Section 5: Classic Blur Styles (5 styles).
    struct ClassicSpec {
        const char *title;
        const char *subtitle;
        morphglass::BlurEffectStyle style;
        int tone; // -1 pinned dark ink on light blur, +1 pinned light ink on dark blur, 0 adaptive
    };

    constexpr std::array<ClassicSpec, 5> classicSpecs = {{
        {"Extra Light", "extraLight", morphglass::BlurEffectStyle::ExtraLight, -1},
        {"Light", "light", morphglass::BlurEffectStyle::Light, -1},
        {"Dark", "dark", morphglass::BlurEffectStyle::Dark, +1},
        {"Regular", "regular", morphglass::BlurEffectStyle::Regular, 0},
        {"Prominent", "prominent", morphglass::BlurEffectStyle::Prominent, 0},
    }};
    for (size_t i = 0; i < classicSpecs.size(); ++i) {
        auto blur = morphglass::BlurEffect::effectWithStyle(classicSpecs[i].style);
        auto card = std::make_shared<morphglass::VisualEffectView>(blur, wallpaperGroup);
        card->setUserInteractionEnabled(false);

        auto title = std::make_shared<morphglass::Label>();
        title->setFont(morphglass::Font::systemFont(14, morphglass::FontWeight::Semibold));
        if (classicSpecs[i].tone < 0) {
            title->setTextColor(morphglass::Color::withWhite(0.08f, 0.92f));
        } else if (classicSpecs[i].tone > 0) {
            title->setTextColor(morphglass::Color::withWhite(1.0f, 0.94f));
        } else {
            title->setTextColor(morphglass::Color::label());
        }
        title->setText(classicSpecs[i].title);
        card->contentView()->addSubview(title);

        auto subtitleVibrancy = std::make_shared<morphglass::VisualEffectView>(
            morphglass::VibrancyEffect::effectForBlurEffect(blur)
        );
        subtitleVibrancy->setUserInteractionEnabled(false);
        auto subtitle = std::make_shared<morphglass::Label>();
        subtitle->setFont(morphglass::Font::systemFont(11, morphglass::FontWeight::Regular));
        subtitle->setText(classicSpecs[i].subtitle);
        subtitleVibrancy->contentView()->addSubview(subtitle);
        card->contentView()->addSubview(subtitleVibrancy);

        d.scroll->addSubview(card);
        d.classicTiles[i] = {card, title, subtitleVibrancy, subtitle};
    }

    // Section 6: Vibrancy Hierarchy (all 8 VibrancyEffectStyle values).
    auto vibrancyBlur = morphglass::BlurEffect::effectWithStyle(morphglass::BlurEffectStyle::SystemMaterial);
    d.vibrancyPlatter = std::make_shared<morphglass::VisualEffectView>(vibrancyBlur, wallpaperGroup);
    d.vibrancyPlatter->setUserInteractionEnabled(false);
    d.scroll->addSubview(d.vibrancyPlatter);

    struct VibrancyRowSpec {
        const char *title;
        const char *apiName;
        morphglass::VibrancyEffectStyle style;
        morphglass::FontWeight weight;
    };

    constexpr std::array<VibrancyRowSpec, 4> textRowSpecs = {{
        {"Primary Label", ".label", morphglass::VibrancyEffectStyle::Label, morphglass::FontWeight::Semibold},
        {"Secondary Label",
         ".secondaryLabel",
         morphglass::VibrancyEffectStyle::SecondaryLabel,
         morphglass::FontWeight::Medium},
        {"Tertiary Label",
         ".tertiaryLabel",
         morphglass::VibrancyEffectStyle::TertiaryLabel,
         morphglass::FontWeight::Regular},
        {"Quaternary Label",
         ".quaternaryLabel",
         morphglass::VibrancyEffectStyle::QuaternaryLabel,
         morphglass::FontWeight::Regular},
    }};
    for (size_t i = 0; i < textRowSpecs.size(); ++i) {
        auto vibrancy = std::make_shared<morphglass::VisualEffectView>(
            morphglass::VibrancyEffect::effectForBlurEffect(vibrancyBlur, textRowSpecs[i].style)
        );
        vibrancy->setUserInteractionEnabled(false);

        auto rowTitle = std::make_shared<morphglass::Label>();
        rowTitle->setFont(morphglass::Font::systemFont(15, textRowSpecs[i].weight));
        rowTitle->setText(textRowSpecs[i].title);
        vibrancy->contentView()->addSubview(rowTitle);

        auto apiName = std::make_shared<morphglass::Label>();
        apiName->setFont(morphglass::Font::systemFont(12, morphglass::FontWeight::Regular));
        apiName->setTextAlignment(morphglass::TextAlignment::Right);
        apiName->setText(textRowSpecs[i].apiName);
        vibrancy->contentView()->addSubview(apiName);

        d.vibrancyPlatter->contentView()->addSubview(vibrancy);
        d.vibrancyTextRows[i] = {vibrancy, rowTitle, apiName};
    }

    d.separatorVibrancy =
        std::make_shared<morphglass::VisualEffectView>(morphglass::VibrancyEffect::effectForBlurEffect(
            vibrancyBlur, morphglass::VibrancyEffectStyle::Separator
        ));
    d.separatorVibrancy->setUserInteractionEnabled(false);
    d.separatorLabel = std::make_shared<morphglass::Label>();
    d.separatorLabel->setFont(morphglass::Font::systemFont(12, morphglass::FontWeight::Medium));
    d.separatorLabel->setText("Separator (.separator)");
    d.separatorVibrancy->contentView()->addSubview(d.separatorLabel);
    d.separatorLine = std::make_shared<morphglass::View>();
    d.separatorLine->setBackgroundColor(morphglass::Color::white());
    d.separatorVibrancy->contentView()->addSubview(d.separatorLine);
    d.vibrancyPlatter->contentView()->addSubview(d.separatorVibrancy);

    constexpr std::array<std::pair<const char *, morphglass::VibrancyEffectStyle>, 3> fillSpecs = {{
        {"Fill", morphglass::VibrancyEffectStyle::Fill},
        {"Secondary Fill", morphglass::VibrancyEffectStyle::SecondaryFill},
        {"Tertiary Fill", morphglass::VibrancyEffectStyle::TertiaryFill},
    }};
    for (size_t i = 0; i < fillSpecs.size(); ++i) {
        auto fillVibrancy = std::make_shared<morphglass::VisualEffectView>(
            morphglass::VibrancyEffect::effectForBlurEffect(vibrancyBlur, fillSpecs[i].second)
        );
        fillVibrancy->setUserInteractionEnabled(false);
        auto swatch = std::make_shared<morphglass::View>();
        swatch->setBackgroundColor(morphglass::Color::white());
        swatch->layer()->setCornerRadius(10.0);
        swatch->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
        fillVibrancy->contentView()->addSubview(swatch);
        d.vibrancyPlatter->contentView()->addSubview(fillVibrancy);

        auto labelVibrancy =
            std::make_shared<morphglass::VisualEffectView>(morphglass::VibrancyEffect::effectForBlurEffect(
                vibrancyBlur, morphglass::VibrancyEffectStyle::Label
            ));
        labelVibrancy->setUserInteractionEnabled(false);
        auto caption = std::make_shared<morphglass::Label>();
        caption->setFont(morphglass::Font::systemFont(12, morphglass::FontWeight::Semibold));
        caption->setTextAlignment(morphglass::TextAlignment::Center);
        caption->setText(fillSpecs[i].first);
        labelVibrancy->contentView()->addSubview(caption);
        d.vibrancyPlatter->contentView()->addSubview(labelVibrancy);

        d.vibrancyFills[i] = {fillVibrancy, swatch, labelVibrancy, caption};
    }

    showcase->applyBlockCornerRadius(d.blockCornerRadius);
    return showcase;
}

const std::shared_ptr<morphglass::ScrollView> &VisualEffectShowcaseView::scrollView() const {
    return impl_->scroll;
}

const std::shared_ptr<morphglass::Slider> &VisualEffectShowcaseView::cornerRadiusSlider() const {
    return impl_->cornerRadiusSlider;
}

const std::shared_ptr<morphglass::Slider> &VisualEffectShowcaseView::spacingSlider() const {
    return impl_->spacingSlider;
}

const std::shared_ptr<morphglass::Slider> &VisualEffectShowcaseView::tintAmountSlider() const {
    return impl_->tintAmountSlider;
}

const std::shared_ptr<morphglass::SegmentedControl> &VisualEffectShowcaseView::wallpaperPicker() const {
    return impl_->wallpaperPicker;
}

double VisualEffectShowcaseView::blockCornerRadius() const {
    return impl_->blockCornerRadius;
}

void VisualEffectShowcaseView::applyBlockCornerRadius(double radius) {
    auto &d = *impl_;
    d.blockCornerRadius = std::clamp(radius, 0.0, 34.0);
    d.radiusReadout->setText(std::to_string(static_cast<int>(std::round(d.blockCornerRadius))) + " pt");
    for (const auto &tile : d.glassTiles) {
        tile.card->setContinuousCornerRadius(d.blockCornerRadius);
    }
    const double pillRadius = std::min(d.blockCornerRadius, 26.0);
    for (const auto &pill : d.containerPills) {
        pill.pill->setContinuousCornerRadius(pillRadius);
    }
    for (const auto *group : {&d.adaptiveTiles, &d.lightTiles, &d.darkTiles}) {
        for (const auto &tile : *group) {
            tile.card->setContinuousCornerRadius(d.blockCornerRadius);
        }
    }
    for (const auto &tile : d.classicTiles) {
        tile.card->setContinuousCornerRadius(d.blockCornerRadius);
    }
    d.vibrancyPlatter->setContinuousCornerRadius(d.blockCornerRadius);
}

void VisualEffectShowcaseView::applyGlassSpacing(double spacing) {
    auto &d = *impl_;
    d.glassSpacing = std::clamp(spacing, 0.0, 44.0);
    d.spacingReadout->setText(std::to_string(static_cast<int>(std::round(d.glassSpacing))) + " pt");
    d.glassContainer->setEffect(morphglass::GlassContainerEffect::effectWithSpacing(d.glassSpacing));
}

void VisualEffectShowcaseView::applyGlassTintAmount(std::optional<double> amount) {
    auto &d = *impl_;
    d.tintAmountOverride = amount ? std::optional(std::clamp(*amount, 0.0, 1.0)) : std::nullopt;
    for (const auto &tile : d.glassTiles) {
        tile.card->setGlassTintAmountOverride(d.tintAmountOverride);
    }
    // The container draws its pills' glass.
    d.glassContainer->setGlassTintAmountOverride(d.tintAmountOverride);
    d.showTintAmount();
}

void VisualEffectShowcaseView::safeAreaInsetsDidChange() {
    morphglass::View::safeAreaInsetsDidChange();
    setNeedsLayout();
}

void VisualEffectShowcaseView::layoutSubviews() {
    morphglass::View::layoutSubviews();
    auto &d = *impl_;
    const auto size = bounds().size;
    const auto safe = safeAreaInsets();
    const double safeLeft = safe.left;
    const double safeRight = safe.right;
    const double safeSpan = std::max(0.0, size.width - safeLeft - safeRight);

    d.wallpaper->setFrame({safeLeft, 0.0, safeSpan, size.height});
    d.scroll->setFrame({0.0, 0.0, size.width, size.height});

    const double sidePadding = safeSpan >= 640.0 ? 24.0 : 16.0;
    const double availableWidth = std::max(200.0, safeSpan - sidePadding * 2.0);
    const double contentWidth = std::min(880.0, availableWidth);
    const double startX = std::round(safeLeft + (safeSpan - contentWidth) * 0.5);
    constexpr double gridGap = 12.0;
    const size_t glassColumns = contentWidth >= 620.0 ? 4 : 2;
    const size_t materialColumns = contentWidth >= 620.0 ? 3 : 2;

    double y = 16.0;

    // Inspector platter.
    constexpr double inspectorHeight = 278.0;
    d.inspectorPlatter->setFrame({startX, y, contentWidth, inspectorHeight});
    d.inspectorPrimaryVibrancy->setFrame({0.0, 0.0, contentWidth, inspectorHeight});
    d.inspectorSecondaryVibrancy->setFrame({0.0, 0.0, contentWidth, inspectorHeight});
    const double inspectorInner = std::max(80.0, contentWidth - 36.0);
    d.wallpaperHeading->setFrame({18.0, 14.0, inspectorInner, 16.0});
    d.wallpaperPicker->setFrame({18.0, 34.0, inspectorInner, 32.0});
    d.radiusTitle->setFrame({18.0, 80.0, std::max(40.0, inspectorInner - 68.0), 18.0});
    d.radiusReadout->setFrame({18.0 + inspectorInner - 64.0, 80.0, 64.0, 18.0});
    d.cornerRadiusSlider->setFrame({18.0, 102.0, inspectorInner, 32.0});
    d.spacingTitle->setFrame({18.0, 144.0, std::max(40.0, inspectorInner - 68.0), 18.0});
    d.spacingReadout->setFrame({18.0 + inspectorInner - 64.0, 144.0, 64.0, 18.0});
    d.spacingSlider->setFrame({18.0, 166.0, inspectorInner, 32.0});
    d.tintAmountTitle->setFrame({18.0, 208.0, std::max(40.0, inspectorInner - 116.0), 18.0});
    d.tintAmountResetButton->setFrame({18.0 + inspectorInner - 112.0, 202.0, 60.0, 30.0});
    d.tintAmountReadout->setFrame({18.0 + inspectorInner - 64.0, 208.0, 64.0, 18.0});
    d.tintAmountSlider->setFrame({18.0, 230.0, inspectorInner, 32.0});
    y += inspectorHeight + 24.0;

    const auto layoutBadge = [&](size_t index) {
        const auto &badge = d.badges[index];
        const auto measured = badge.label->sizeThatFits({contentWidth - 24.0, 26.0});
        const double badgeWidth = std::min(contentWidth, std::ceil(measured.width) + 24.0);
        badge.platter->setFrame({startX, y, badgeWidth, 26.0});
        badge.vibrancy->setFrame({0.0, 0.0, badgeWidth, 26.0});
        badge.label->setFrame({12.0, 0.0, std::max(0.0, badgeWidth - 24.0), 26.0});
        y += 26.0 + 10.0;
    };

    // Section 1: Glass.
    layoutBadge(0);
    {
        constexpr double glassTileHeight = 88.0;
        const double tileWidth = std::floor(
            (contentWidth - gridGap * static_cast<double>(glassColumns - 1)) /
            static_cast<double>(glassColumns)
        );
        for (size_t i = 0; i < d.glassTiles.size(); ++i) {
            const size_t col = i % glassColumns;
            const size_t row = i / glassColumns;
            const double tx = startX + static_cast<double>(col) * (tileWidth + gridGap);
            const double ty = y + static_cast<double>(row) * (glassTileHeight + gridGap);
            d.glassTiles[i].card->setFrame({tx, ty, tileWidth, glassTileHeight});
            d.glassTiles[i].icon->setFrame({14.0, 14.0, 18.0, 18.0});
            const double textWidth = std::max(24.0, tileWidth - 28.0);
            d.glassTiles[i].title->setFrame({14.0, 38.0, textWidth, 18.0});
            d.glassTiles[i].subtitle->setFrame({14.0, 58.0, textWidth, 15.0});
        }
        const size_t rows = (d.glassTiles.size() + glassColumns - 1) / glassColumns;
        y += static_cast<double>(rows) * glassTileHeight + static_cast<double>(rows - 1) * gridGap + gridGap;

        constexpr double stageHeight = 80.0;
        d.glassContainer->setFrame({startX, y, contentWidth, stageHeight});
        constexpr double pillHeight = 52.0;
        constexpr double mergeGap = 10.0;
        constexpr double clearGap = 16.0;
        const double pillWidth =
            std::min(156.0, std::max(80.0, std::floor((contentWidth - mergeGap - clearGap - 24.0) / 3.0)));
        const double totalPillsWidth = pillWidth * 3.0 + mergeGap + clearGap;
        const double pillStartX = std::round((contentWidth - totalPillsWidth) * 0.5);
        const double pillY = std::round((stageHeight - pillHeight) * 0.5);
        const std::array<double, 3> pillX = {
            pillStartX,
            pillStartX + pillWidth + mergeGap,
            pillStartX + pillWidth * 2.0 + mergeGap + clearGap,
        };
        for (size_t i = 0; i < d.containerPills.size(); ++i) {
            d.containerPills[i].pill->setFrame({pillX[i], pillY, pillWidth, pillHeight});
            d.containerPills[i].label->setFrame({8.0, 0.0, std::max(0.0, pillWidth - 16.0), pillHeight});
        }
        y += stageHeight + 24.0;
    }

    // Helper for System Material grids (Sections 2, 3, 4).
    const auto layoutSystemGrid = [&](size_t badgeIndex,
                                      const std::array<Impl::SystemMaterialTile, 5> &tiles) {
        layoutBadge(badgeIndex);
        constexpr double tileHeight = 82.0;
        const double tileWidth = std::floor(
            (contentWidth - gridGap * static_cast<double>(materialColumns - 1)) /
            static_cast<double>(materialColumns)
        );
        for (size_t i = 0; i < tiles.size(); ++i) {
            const size_t col = i % materialColumns;
            const size_t row = i / materialColumns;
            const double tx = startX + static_cast<double>(col) * (tileWidth + gridGap);
            const double ty = y + static_cast<double>(row) * (tileHeight + gridGap);
            const auto &tile = tiles[i];
            tile.card->setFrame({tx, ty, tileWidth, tileHeight});
            tile.titleVibrancy->setFrame({0.0, 0.0, tileWidth, tileHeight});
            tile.subtitleVibrancy->setFrame({0.0, 0.0, tileWidth, tileHeight});
            tile.fillVibrancy->setFrame({0.0, 0.0, tileWidth, tileHeight});
            const double textWidth = std::max(24.0, tileWidth - 28.0);
            tile.title->setFrame({14.0, 14.0, textWidth, 18.0});
            tile.subtitle->setFrame({14.0, 35.0, textWidth, 15.0});
            tile.accentBar->setFrame({14.0, 62.0, std::min(72.0, textWidth), 4.0});
        }
        const size_t rows = (tiles.size() + materialColumns - 1) / materialColumns;
        y += static_cast<double>(rows) * tileHeight + static_cast<double>(rows - 1) * gridGap + 24.0;
    };

    layoutSystemGrid(1, d.adaptiveTiles);
    layoutSystemGrid(2, d.lightTiles);
    layoutSystemGrid(3, d.darkTiles);

    // Section 5: Classic Blur Styles.
    layoutBadge(4);
    {
        constexpr double tileHeight = 72.0;
        const double tileWidth = std::floor(
            (contentWidth - gridGap * static_cast<double>(materialColumns - 1)) /
            static_cast<double>(materialColumns)
        );
        for (size_t i = 0; i < d.classicTiles.size(); ++i) {
            const size_t col = i % materialColumns;
            const size_t row = i / materialColumns;
            const double tx = startX + static_cast<double>(col) * (tileWidth + gridGap);
            const double ty = y + static_cast<double>(row) * (tileHeight + gridGap);
            const auto &tile = d.classicTiles[i];
            tile.card->setFrame({tx, ty, tileWidth, tileHeight});
            tile.subtitleVibrancy->setFrame({0.0, 0.0, tileWidth, tileHeight});
            const double textWidth = std::max(24.0, tileWidth - 28.0);
            tile.title->setFrame({14.0, 15.0, textWidth, 18.0});
            tile.subtitle->setFrame({14.0, 38.0, textWidth, 15.0});
        }
        const size_t rows = (d.classicTiles.size() + materialColumns - 1) / materialColumns;
        y += static_cast<double>(rows) * tileHeight + static_cast<double>(rows - 1) * gridGap + 24.0;
    }

    // Section 6: Vibrancy Hierarchy platter.
    layoutBadge(5);
    {
        constexpr double platterHeight = 248.0;
        d.vibrancyPlatter->setFrame({startX, y, contentWidth, platterHeight});
        const double innerWidth = std::max(80.0, contentWidth - 36.0);
        for (size_t i = 0; i < d.vibrancyTextRows.size(); ++i) {
            const double ry = 14.0 + static_cast<double>(i) * 34.0;
            d.vibrancyTextRows[i].vibrancy->setFrame({18.0, ry, innerWidth, 28.0});
            const double apiWidth = std::min(132.0, innerWidth * 0.42);
            d.vibrancyTextRows[i].title->setFrame(
                {0.0, 0.0, std::max(20.0, innerWidth - apiWidth - 8.0), 28.0}
            );
            d.vibrancyTextRows[i].apiName->setFrame({innerWidth - apiWidth, 0.0, apiWidth, 28.0});
        }

        d.separatorVibrancy->setFrame({18.0, 152.0, innerWidth, 24.0});
        const auto sepSize = d.separatorLabel->sizeThatFits({innerWidth * 0.6, 24.0});
        const double sepLabelWidth = std::min(innerWidth - 24.0, std::ceil(sepSize.width) + 8.0);
        d.separatorLabel->setFrame({0.0, 0.0, sepLabelWidth, 24.0});
        d.separatorLine->setFrame(
            {sepLabelWidth + 8.0, 12.0, std::max(12.0, innerWidth - sepLabelWidth - 8.0), 1.0}
        );

        constexpr double swatchGap = 10.0;
        const double swatchWidth = std::floor((innerWidth - swatchGap * 2.0) / 3.0);
        for (size_t i = 0; i < d.vibrancyFills.size(); ++i) {
            const double sx = 18.0 + static_cast<double>(i) * (swatchWidth + swatchGap);
            d.vibrancyFills[i].fillVibrancy->setFrame({sx, 186.0, swatchWidth, 44.0});
            d.vibrancyFills[i].swatch->setFrame({0.0, 0.0, swatchWidth, 44.0});
            d.vibrancyFills[i].labelVibrancy->setFrame({sx, 186.0, swatchWidth, 44.0});
            d.vibrancyFills[i].caption->setFrame({6.0, 0.0, std::max(0.0, swatchWidth - 12.0), 44.0});
        }
        y += platterHeight + 28.0;
    }

    d.scroll->setContentSize({size.width, y});
}

size_t galleryComponentCount() {
    return names.size();
}

std::string_view galleryComponentName(size_t index) {
    return names.at(index);
}

std::string_view galleryComponentDescription(size_t index) {
    return descriptions.at(index);
}
