//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Gallery/Tile/GalleryTile.h"
#include "KitGallery/Darwin/KitGallery/Components/DeviceCard/DeviceCardDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/TabBar/TabBarDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Wallpaper/GalleryWallpaper.h"
#include "Morphglass/Images/Image.h"
#include "Morphglass/Views/ActivityIndicatorView/ActivityIndicatorView.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/Canvas/Canvas.h"
#include "Morphglass/Views/ColorWell/ColorWell.h"
#include "Morphglass/Views/DatePicker/DatePicker.h"
#include "Morphglass/Views/Gauge/Gauge.h"
#include "Morphglass/Views/GradientView/GradientView.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/MeshGradientView/MeshGradientView.h"
#include "Morphglass/Views/PageControl/PageControl.h"
#include "Morphglass/Views/Picker/Picker.h"
#include "Morphglass/Views/ProgressView/ProgressView.h"
#include "Morphglass/Views/SegmentedControl/SegmentedControl.h"
#include "Morphglass/Views/ShapeView/ShapeView.h"
#include "Morphglass/Views/Slider/Slider.h"
#include "Morphglass/Views/Stepper/Stepper.h"
#include "Morphglass/Views/Switch/Switch.h"
#include "Morphglass/Views/TabBar/TabBar.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include "Morphglass/VisualEffects/GlassContainerEffect.h"
#include <chrono>
#include <cmath>
#include <numbers>

using namespace morphglass;

namespace {
constexpr lightmorph::Size boardSize{320, 180};

Color adaptive(Color light, Color dark) {
    return Color::dynamic([light, dark](const TraitCollection &traits) {
        return traits.userInterfaceStyle == UserInterfaceStyle::Dark ? dark : light;
    });
}

Color cardColor() {
    return adaptive({1, 1, 1, 1}, {0.227, 0.227, 0.235, 1});
}

// Stands for text that says nothing here.
Color lineColor() {
    return adaptive({0.24, 0.24, 0.26, 0.2}, {0.92, 0.92, 0.96, 0.22});
}

class Board {
    public:
    explicit Board(std::shared_ptr<View> view) : view_(std::move(view)) {}

    std::shared_ptr<View> add(const std::shared_ptr<View> &view, lightmorph::Rect frame) const {
        view->setFrame(frame);
        view_->addSubview(view);
        return view;
    }

    // At its own size, centered and drawn `scale` times larger.
    void addScaled(
        const std::shared_ptr<View> &view, lightmorph::Point center, double scale, lightmorph::Size size
    ) const {
        view->setBounds({0, 0, size.width, size.height});
        view->setCenter(center);
        view->setTransform(lightmorph::Transform3D::scale(scale, scale));
        view_->addSubview(view);
    }

    std::shared_ptr<Label> text(
        std::string string,
        lightmorph::Rect frame,
        double size = 15,
        FontWeight weight = FontWeight::Regular,
        Color color = Color::label(),
        TextAlignment alignment = TextAlignment::Left
    ) const {
        auto label = std::make_shared<Label>();
        label->setText(std::move(string));
        label->setFont(Font::systemFont(size, weight));
        label->setTextColor(color);
        label->setTextAlignment(alignment);
        add(label, frame);
        return label;
    }

    std::shared_ptr<ImageView>
    symbol(const char *name, lightmorph::Point center, double size, Color color = Color::label()) const {
        auto icon = std::make_shared<ImageView>(Image::systemNamed(
            name, ImageSymbolConfiguration::withPointSize(size, ImageSymbolWeight::Regular)
        ));
        icon->setContentGravity(lightmorph::ContentGravity::Center);
        icon->setTintColor(color);
        add(icon, {center.x - size, center.y - size, size * 2, size * 2});
        return icon;
    }

    std::shared_ptr<View> block(lightmorph::Rect frame, double radius, Color color) const {
        auto result = std::make_shared<View>();
        result->setBackgroundColor(color);
        result->setCornerConfiguration(CornerConfiguration::corners(CornerRadius::fixed(radius)));
        return add(result, frame);
    }

    void line(double x, double y, double width, double height = 8) const {
        block({x, y, width, height}, height / 2, lineColor());
    }

    // A piece of a window, on which to place more.
    Board card(lightmorph::Rect frame, double radius = 18) const {
        auto result = block(frame, radius, cardColor());
        result->setClipsToBounds(true);
        return Board(result);
    }

    Board
    glass(lightmorph::Rect frame, double radius, GlassEffectStyle style = GlassEffectStyle::Regular) const {
        auto result = std::make_shared<VisualEffectView>(GlassEffect::effectWithStyle(style));
        result->setContinuousCornerRadius(radius);
        add(result, frame);
        return Board(result->contentView());
    }

    void
    glassSymbols(const std::vector<const char *> &symbols, double x, double y, double height = 48) const {
        const double cell = symbols.size() == 1 ? height : height * 1.02;
        const auto capsule = glass({x, y, cell * symbols.size(), height}, height / 2);
        for (size_t i = 0; i < symbols.size(); ++i) {
            capsule.symbol(symbols[i], {cell * (i + 0.5), height / 2}, height * 0.44);
        }
    }

    Board photograph(lightmorph::Rect frame, double radius, GalleryWallpaper wallpaper) const {
        auto photo = std::make_shared<GalleryWallpaperView>(wallpaper);
        // The same picture in both appearances, as a photograph is.
        photo->setOverrideUserInterfaceStyle(UserInterfaceStyle::Light);
        photo->setCornerConfiguration(CornerConfiguration::corners(CornerRadius::fixed(radius)));
        photo->setClipsToBounds(true);
        return Board(add(photo, frame));
    }

    void caret(double x, double y, double height) const {
        block({x, y, 2, height}, 1, Color::systemBlue());
    }

    const std::shared_ptr<View> &view() const {
        return view_;
    }

    private:
    std::shared_ptr<View> view_;
};

const lightmorph::Point middle{boardSize.width / 2, boardSize.height / 2};
const lightmorph::Rect whole{0, 0, boardSize.width, boardSize.height};

struct Row {
    const char *symbol;
    const char *title;
};

void rows(
    const Board &board, const std::vector<Row> &rows, double width, double height, bool chevrons = false
) {
    for (size_t i = 0; i < rows.size(); ++i) {
        const double y = height * i;
        board.symbol(rows[i].symbol, {24, y + height / 2}, 15, Color::systemBlue());
        board.text(rows[i].title, {46, y, width - 76, height}, 15);
        if (chevrons) {
            board.symbol("chevron.forward", {width - 18, y + height / 2}, 10, Color::tertiaryLabel());
        }
        if (i + 1 < rows.size()) {
            board.block({46, y + height - 0.5, width - 46, 0.5}, 0, Color::separator());
        }
    }
}

void draw(const Board &board, size_t component) {
    const auto white = Color::white();
    const auto blue = Color::systemBlue();
    switch (component) {
        case 0: { // Tab Bar
            auto tabs = std::make_shared<TabBar>();
            auto items = makeDemoTabItems();
            for (auto &item : items) {
                item.badgeValue.reset();
            }
            tabs->setItems(std::move(items));
            tabs->setSelectedIndex(0);
            board.add(tabs, {20, 59, 280, 62});
            break;
        }
        case 1: { // Segmented Control
            auto segments = std::make_shared<SegmentedControl>();
            segments->setSegments({{"Day"}, {"Week"}, {"Month"}});
            segments->setSelectedSegmentIndex(1);
            board.addScaled(segments, middle, 1.2, {210, 36});
            break;
        }
        case 2: { // Switch
            auto control = std::make_shared<Switch>();
            control->setOn(true);
            board.addScaled(control, middle, 1.9, control->sizeThatFits({}));
            break;
        }
        case 3: // Liquid Lens
            board.text("Lens", whole, 76, FontWeight::Semibold, blue, TextAlignment::Center);
            board.glass({128, 46, 124, 88}, 44, GlassEffectStyle::Clear);
            break;
        case 4: // Control & Flex
            board.glassSymbols({"hand.tap"}, 112, 42, 96);
            break;
        case 5: // Image View
            board.photograph({76, 30, 168, 120}, 20, GalleryWallpaper::Waves);
            break;
        case 6: // View
            board.block({78, 34, 92, 72}, 20, Color::systemIndigo());
            board.block({114, 54, 92, 72}, 20, Color::systemTeal());
            board.block({150, 74, 92, 72}, 20, blue);
            break;
        case 7: { // Button
            auto button = std::make_shared<Button>(ButtonType::System);
            auto style = ButtonConfiguration::glass(ButtonConfiguration::Style::ProminentGlass);
            style.setButtonSize(ButtonConfiguration::Size::Large);
            style.cornerRadius = ButtonConfiguration::capsule;
            style.title = "Button";
            button->setConfiguration(style);
            board.addScaled(button, middle, 1.2, {116, 50});
            break;
        }
        case 8: // Text
            board.text("Aa", whole, 92, FontWeight::Semibold, Color::label(), TextAlignment::Center);
            break;
        case 9: { // Scroll View
            const auto page = board.card({92, 22, 136, 200});
            for (int i = 0; i < 6; ++i) {
                page.line(18, 22 + i * 24, i % 3 == 2 ? 58 : 86);
            }
            board.block({216, 40, 5, 54}, 2.5, Color::secondaryLabel());
            break;
        }
        case 10: { // Navigation
            const auto page = board.card({40, 28, 240, 200}, 24);
            page.glassSymbols({"chevron.backward"}, 14, 14, 40);
            page.text(
                "Title", {60, 14, 120, 40}, 17, FontWeight::Semibold, Color::label(), TextAlignment::Center
            );
            page.glassSymbols({"ellipsis"}, 186, 14, 40);
            page.line(20, 78, 170);
            page.line(20, 100, 130);
            page.line(20, 122, 150);
            break;
        }
        case 11: // Collection View
            for (int i = 0; i < 8; ++i) {
                board.block(
                    {60.0 + i % 4 * 52, 40.0 + i / 4 * 52, 44, 44},
                    12,
                    i == 1   ? blue
                    : i == 6 ? Color::systemTeal()
                             : cardColor()
                );
            }
            break;
        case 12: { // Alert
            const auto alert = board.glass({70, 24, 180, 132}, 30);
            alert.text(
                "Alert", {0, 16, 180, 24}, 17, FontWeight::Semibold, Color::label(), TextAlignment::Center
            );
            alert.line(42, 48, 96);
            alert.line(56, 62, 68);
            alert.block({14, 84, 72, 34}, 17, Color::systemFill());
            alert.text(
                "Cancel", {14, 84, 72, 34}, 14, FontWeight::Medium, Color::label(), TextAlignment::Center
            );
            alert.block({94, 84, 72, 34}, 17, blue);
            alert.text("OK", {94, 84, 72, 34}, 14, FontWeight::Medium, white, TextAlignment::Center);
            break;
        }
        case 13: { // Slider
            auto slider = std::make_shared<Slider>();
            slider->setMinimumValueImage(Image::systemNamed("sun.min"));
            slider->setMaximumValueImage(Image::systemNamed("sun.max.fill"));
            slider->setValue(0.6f);
            board.addScaled(slider, middle, 1.2, {216, 34});
            break;
        }
        case 14: { // Visual Effect
            const auto photo = board.photograph(whole, 0, GalleryWallpaper::Coast);
            photo.glass({50, 48, 104, 84}, 26).symbol("sparkles", {52, 42}, 28);
            photo.glass({166, 48, 104, 84}, 26, GlassEffectStyle::Clear)
                .symbol("sparkles", {52, 42}, 28, white);
            break;
        }
        case 15: { // Progress View
            auto progress = std::make_shared<ProgressView>();
            progress->setProgress(0.62f);
            board.addScaled(progress, middle, 1.8, {120, progress->sizeThatFits({120, 20}).height});
            break;
        }
        case 16: { // Activity Indicator
            auto spinner = std::make_shared<ActivityIndicatorView>(ActivityIndicatorViewStyle::Large);
            spinner->setHidesWhenStopped(false);
            board.addScaled(spinner, middle, 2, spinner->sizeThatFits({}));
            break;
        }
        case 17: { // Stepper
            auto stepper = std::make_shared<Stepper>();
            stepper->setValue(2);
            board.addScaled(stepper, middle, 1.5, stepper->sizeThatFits({}));
            break;
        }
        case 18: { // Page Control
            auto pages = std::make_shared<PageControl>();
            pages->setNumberOfPages(5);
            pages->setCurrentPage(1);
            pages->setPageIndicatorTintColor(Color::tertiaryLabel());
            pages->setCurrentPageIndicatorTintColor(Color::label());
            board.addScaled(pages, middle, 1.9, pages->sizeThatFits({300, 44}));
            break;
        }
        case 19: { // Pointer
            board.block({92, 58, 136, 64}, 18, lineColor());
            board.line(118, 86, 84);
            auto arrow = board.symbol("location.fill", {204, 116}, 34);
            arrow->setTransform(lightmorph::Transform3D::rotation(-std::numbers::pi / 2, 0, 0, 1));
            break;
        }
        case 20: { // Picker View
            auto picker = Picker::create(
                {{"Vanilla"}, {"Chocolate"}, {"Pistachio"}, {"Lemon"}, {"Hazelnut"}}, PickerStyle::Wheel
            );
            picker->setSelectedIndex(2);
            board.add(picker, {60, -10, 200, 200});
            break;
        }
        case 21: { // Context Menu
            const auto menu = board.glass({72, 18, 176, 144}, 26);
            rows(
                menu,
                {{"doc.on.doc", "Copy"}, {"square.and.arrow.up", "Share"}, {"star", "Favorite"}},
                176,
                36
            );
            menu.block({46, 107.5, 130, 0.5}, 0, Color::separator());
            menu.symbol("trash", {24, 126}, 15, Color::systemRed());
            menu.text("Delete", {46, 108, 110, 36}, 15, FontWeight::Regular, Color::systemRed());
            break;
        }
        case 22: { // Route Picker
            const auto panel = board.glass({50, 28, 220, 124}, 28);
            for (int i = 0; i < 2; ++i) {
                const double y = 18 + i * 50;
                panel.block({16, y, 38, 38}, 19, i == 0 ? blue : Color::systemFill());
                panel.symbol(
                    i == 0 ? "speaker.wave.3.fill" : "iphone",
                    {35, y + 19},
                    17,
                    i == 0 ? white : Color::label()
                );
                panel.text(i == 0 ? "Living Room" : "iPhone", {66, y, 110, 38}, 15);
            }
            panel.symbol("checkmark", {196, 37}, 14, blue);
            break;
        }
        case 23: // Text Field
            board.card({50, 66, 220, 48}, 24).text("Ana Torres", {20, 0, 160, 48}, 18);
            board.caret(162, 79, 22);
            break;
        case 24: // Stack View
            for (int i = 0; i < 3; ++i) {
                board.block({76.0 + i * 58, 50, 50, 80}, 14, i == 1 ? blue : cardColor());
            }
            break;
        case 25: { // Page View Controller
            board.block({-46, 30, 110, 110}, 20, cardColor());
            board.block({256, 30, 110, 110}, 20, cardColor());
            board.photograph({78, 24, 164, 122}, 22, GalleryWallpaper::Sunset);
            for (int i = 0; i < 3; ++i) {
                board.block({144.0 + i * 13, 158, 7, 7}, 3.5, i == 1 ? Color::label() : lineColor());
            }
            break;
        }
        case 26: { // Tab Bar Controller
            const auto page = board.card({40, -40, 240, 198}, 28);
            page.line(22, 62, 150, 12);
            page.line(22, 90, 190);
            page.glassSymbols({"house.fill", "radio", "person.2"}, 28, 134, 48);
            page.glassSymbols({"magnifyingglass"}, 184, 134, 48);
            break;
        }
        case 27: { // Refresh Control
            auto spinner = std::make_shared<ActivityIndicatorView>(ActivityIndicatorViewStyle::Medium);
            spinner->setHidesWhenStopped(false);
            board.addScaled(spinner, {160, 40}, 1.5, spinner->sizeThatFits({}));
            const auto page = board.card({70, 74, 180, 140});
            for (int i = 0; i < 4; ++i) {
                page.line(20, 24 + i * 26, i % 2 ? 100 : 140);
            }
            break;
        }
        case 28: { // Calendar View
            const auto month = board.card({70, 14, 180, 152}, 22);
            for (int day = 1; day <= 28; ++day) {
                const double x = 10 + (day - 1) % 7 * 23, y = 32 + (day - 1) / 7 * 28;
                if (day == 17) {
                    month.block({x, y, 22, 22}, 11, blue);
                }
                month.text(
                    std::to_string(day),
                    {x - 3, y, 28, 22},
                    12,
                    FontWeight::Medium,
                    day == 17 ? white : Color::label(),
                    TextAlignment::Center
                );
            }
            month.text("December", {14, 8, 120, 20}, 13, FontWeight::Semibold, blue);
            break;
        }
        case 29: // Toolbar
            board.glassSymbols({"arrow.uturn.backward", "arrow.uturn.forward"}, 24, 66);
            board.glassSymbols({"bold", "italic"}, 134, 66);
            board.glassSymbols({"checkmark"}, 246, 66);
            break;
        case 30: { // Date Picker
            using namespace std::chrono;
            auto picker = std::make_shared<DatePicker>();
            picker->setMode(DatePickerMode::DateAndTime);
            picker->setPreferredStyle(DatePickerStyle::Compact);
            picker->setDate(local_days{year{2026} / December / 24} + 20h);
            board.addScaled(picker, middle, 1.15, picker->sizeThatFits({300, 60}));
            break;
        }
        case 31: // Content Unavailable
            board.symbol("tray", {160, 62}, 48, Color::secondaryLabel());
            board.text(
                "No Messages",
                {60, 98, 200, 28},
                19,
                FontWeight::Semibold,
                Color::label(),
                TextAlignment::Center
            );
            board.line(108, 134, 104);
            break;
        case 32: { // Popover
            const auto popover = board.glass({78, 18, 164, 96}, 24);
            popover.line(20, 24, 70, 10);
            popover.line(20, 48, 124);
            popover.line(20, 66, 96);
            board.block({136, 124, 48, 36}, 18, blue);
            board.symbol("ellipsis", {160, 142}, 18, white);
            break;
        }
        case 33: { // Text View
            const auto page = board.card({60, 24, 200, 200});
            page.text("Shopping", {20, 16, 160, 26}, 19, FontWeight::Bold);
            page.text("Bread, tomatoes,", {20, 46, 170, 24}, 16);
            page.text("basil", {20, 70, 160, 24}, 16);
            page.caret(60, 72, 20);
            page.line(20, 110, 150);
            page.line(20, 130, 110);
            break;
        }
        case 34: { // Search Bar
            const auto bar = board.glass({40, 65, 240, 50}, 25);
            bar.symbol("magnifyingglass", {28, 25}, 19, Color::secondaryLabel());
            bar.text("Search", {48, 0, 140, 50}, 18, FontWeight::Regular, Color::secondaryLabel());
            bar.symbol("mic.fill", {212, 25}, 18, Color::secondaryLabel());
            break;
        }
        case 35: // Table View
            rows(
                board.card({50, 24, 220, 132}, 24),
                {{"tray", "Inbox"}, {"doc", "Drafts"}, {"paperplane", "Sent"}},
                220,
                44,
                true
            );
            break;
        case 36: { // Color Well
            auto well = std::make_shared<ColorWell>();
            well->setSelectedColor(Color::systemIndigo());
            board.addScaled(well, middle, 2.8, well->sizeThatFits({}));
            break;
        }
        case 37: { // Gauge
            auto gauge = std::make_shared<Gauge>();
            gauge->setGaugeStyle(GaugeStyle::AccessoryCircular);
            gauge->setRange(0, 100);
            gauge->setValue(72);
            gauge->setCurrentValueText("72");
            gauge->setTintColors({Color::systemGreen(), Color::systemYellow(), Color::systemRed()});
            board.addScaled(gauge, middle, 2, gauge->sizeThatFits({}));
            break;
        }
        case 38: { // Disclosure Group
            const auto group = board.card({60, 30, 200, 120}, 22);
            group.text("Camera", {20, 10, 130, 36}, 17, FontWeight::Semibold);
            group.symbol("chevron.down", {176, 28}, 13, blue);
            group.line(20, 58, 150);
            group.line(20, 78, 120);
            group.line(20, 98, 136);
            break;
        }
        case 39: { // Control Group
            const auto group = board.glass({68, 62, 184, 56}, 28);
            const std::array symbols = {"minus", "arrow.clockwise", "plus"};
            for (size_t i = 0; i < symbols.size(); ++i) {
                group.symbol(symbols[i], {61.33 * i + 30.67, 28}, 21);
                if (i > 0) {
                    group.block({61.33 * i, 16, 1, 24}, 0, Color::separator());
                }
            }
            break;
        }
        case 40: { // Search Controller
            const auto bar = board.glass({50, 22, 220, 42}, 21);
            bar.symbol("magnifyingglass", {24, 21}, 16, Color::secondaryLabel());
            bar.text("Ana", {42, 0, 60, 42}, 16);
            board.caret(122, 33, 20);
            rows(
                board.card({50, 76, 220, 140}, 22),
                {{"person.crop.circle", "Ana Torres"},
                 {"person.crop.circle", "Anabel Ruiz"},
                 {"person.crop.circle", "Mariana Paz"}},
                220,
                42
            );
            break;
        }
        case 41: // Grid
            board.block({66, 32, 58, 54}, 14, cardColor());
            board.block({132, 32, 122, 54}, 14, blue);
            board.block({66, 94, 122, 54}, 14, cardColor());
            board.block({196, 94, 58, 54}, 14, cardColor());
            break;
        case 42: { // Async Image
            const auto frame = board.card({76, 30, 168, 120}, 20);
            frame.symbol("photo", {84, 50}, 40, Color::tertiaryLabel());
            frame.block({44, 88, 80, 6}, 3, lineColor());
            frame.block({44, 88, 48, 6}, 3, blue);
            break;
        }
        case 43: { // Mesh Gradient
            auto mesh = MeshGradientView::create(
                3,
                3,
                {{0, 0}, {0.5, 0}, {1, 0}, {0, 0.5}, {0.62, 0.42}, {1, 0.5}, {0, 1}, {0.5, 1}, {1, 1}},
                {Color::systemIndigo(),
                 Color::systemBlue(),
                 Color::systemTeal(),
                 Color::systemPurple(),
                 Color::systemPink(),
                 Color::systemMint(),
                 Color::systemOrange(),
                 Color::systemYellow(),
                 Color::systemCyan()}
            );
            board.add(mesh, whole);
            break;
        }
        case 44: { // Form
            const auto form = board.card({50, 24, 220, 132}, 24);
            const std::array titles = {"Name", "Show Online", "Language"};
            for (size_t i = 0; i < titles.size(); ++i) {
                form.text(titles[i], {20, 44.0 * i, 130, 44}, 15);
                if (i > 0) {
                    form.block({20, 44.0 * i, 200, 0.5}, 0, Color::separator());
                }
            }
            form.text(
                "Ana",
                {120, 0, 82, 44},
                15,
                FontWeight::Regular,
                Color::secondaryLabel(),
                TextAlignment::Right
            );
            auto control = std::make_shared<Switch>();
            control->setOn(true);
            form.addScaled(control, {176, 66}, 0.8, control->sizeThatFits({}));
            form.text(
                "English",
                {110, 88, 76, 44},
                15,
                FontWeight::Regular,
                Color::secondaryLabel(),
                TextAlignment::Right
            );
            form.symbol("chevron.up.chevron.down", {197, 110}, 11, Color::secondaryLabel());
            break;
        }
        case 45: { // Outline
            const auto list = board.card({60, 20, 200, 140}, 22);
            const std::array<std::pair<Row, double>, 4> nodes = {
                {{{"folder.fill", "Projects"}, 0},
                 {{"doc", "Website"}, 26},
                 {{"doc", "App"}, 26},
                 {{"folder.fill", "Archive"}, 0}}
            };
            for (size_t i = 0; i < nodes.size(); ++i) {
                const auto &[row, indent] = nodes[i];
                const double y = 6 + 32.0 * i;
                if (indent == 0) {
                    list.symbol(
                        i == 0 ? "chevron.down" : "chevron.forward", {18, y + 16}, 10, Color::secondaryLabel()
                    );
                }
                list.symbol(row.symbol, {40 + indent, y + 16}, 15, blue);
                list.text(row.title, {60 + indent, y, 110, 32}, 15);
            }
            break;
        }
        case 46: { // Edit Menu & Tool Tips
            const auto menu = board.glass({56, 34, 208, 44}, 22);
            const std::array titles = {"Cut", "Copy", "Paste"};
            for (size_t i = 0; i < titles.size(); ++i) {
                menu.text(
                    titles[i],
                    {4 + 66.67 * i, 0, 66.67, 44},
                    15,
                    FontWeight::Medium,
                    Color::label(),
                    TextAlignment::Center
                );
                if (i > 0) {
                    menu.block({4 + 66.67 * i, 13, 1, 18}, 0, Color::separator());
                }
            }
            board.block({107, 100, 106, 34}, 4, adaptive({0, 0.48, 1, 0.24}, {0.04, 0.52, 1, 0.4}));
            board.text(
                "Selection",
                {60, 100, 200, 34},
                23,
                FontWeight::Regular,
                Color::label(),
                TextAlignment::Center
            );
            break;
        }
        case 47: { // Table & Inspector
            const auto window = board.card({36, 26, 248, 170}, 20);
            window.block({0, 0, 168, 34}, 0, Color::quaternarySystemFill());
            window.text("Name", {18, 0, 60, 34}, 13, FontWeight::Semibold);
            window.text("Size", {112, 0, 50, 34}, 13, FontWeight::Semibold);
            for (int i = 0; i < 4; ++i) {
                window.line(18, 48 + i * 26, i % 2 ? 52 : 70);
                window.line(112, 48 + i * 26, 30);
            }
            window.block({168, 0, 1, 170}, 0, Color::separator());
            window.block({182, 16, 52, 52}, 12, blue);
            window.line(182, 82, 52);
            window.line(182, 100, 36);
            break;
        }
        case 48: { // Document
            const auto page = board.card({104, 20, 112, 200}, 14);
            page.block({16, 18, 80, 46}, 8, blue);
            for (int i = 0; i < 5; ++i) {
                page.line(16, 78 + i * 17, i % 3 == 2 ? 50 : 80, 7);
            }
            break;
        }
        case 49: { // Drag & Drop
            auto target = ShapeView::create(Shape::roundedRectangle(22), std::nullopt);
            target->setStroke(blue);
            target->setStrokeStyle({.lineWidth = 2, .dash = {7, 6}, .isInside = true});
            board.add(target, {54, 36, 136, 108});
            const auto photo = board.photograph({128, 50, 124, 88}, 16, GalleryWallpaper::Coast);
            photo.view()->setTransform(lightmorph::Transform3D::rotation(0.09, 0, 0, 1));
            board.block({238, 38, 28, 28}, 14, Color::systemGreen());
            board.symbol("plus", {252, 52}, 14, white);
            break;
        }
        case 50: { // Shapes & Gradients
            const auto shape = [&](Shape shape, Color from, Color to, lightmorph::Rect frame) {
                board.add(
                    ShapeView::create(shape, Gradient::linear({{from, 0}, {to, 1}}, {0, 0}, {1, 1})), frame
                );
            };
            shape(Shape::circle(), Color::systemOrange(), Color::systemPink(), {40, 58, 64, 64});
            shape(Shape::roundedRectangle(18), Color::systemCyan(), blue, {122, 58, 64, 64});
            shape(Shape::capsule(), Color::systemMint(), Color::systemGreen(), {204, 58, 76, 64});
            break;
        }
        case 51: { // Symbol Effects
            const auto bell = board.symbol("bell.fill", {160, 90}, 56, Color::systemOrange());
            bell->setTransform(lightmorph::Transform3D::rotation(0.26, 0, 0, 1));
            for (const double side : {-1.0, 1.0}) {
                for (int i = 0; i < 2; ++i) {
                    auto arc = ShapeView::create(Shape::circle(), std::nullopt);
                    arc->setStroke(lineColor());
                    arc->setStrokeStyle({.lineWidth = 5, .lineCap = lightmorph::path::LineCap::Round});
                    arc->setTrim(side > 0 ? 0.94 : 0.44, side > 0 ? 1 : 0.5);
                    const double radius = 52 + i * 18;
                    board.add(arc, {160 - radius, 98 - radius, radius * 2, radius * 2});
                }
            }
            break;
        }
        case 52: // Text Transitions
            board.text("4", {82, 0, 80, 180}, 88, FontWeight::Semibold, Color::label(), TextAlignment::Right);
            board.text("1", {162, -62, 60, 180}, 88, FontWeight::Semibold, Color::label())->setAlpha(0.14);
            board.text("2", {162, 0, 70, 180}, 88, FontWeight::Semibold, blue);
            board.text("3", {162, 62, 70, 180}, 88, FontWeight::Semibold, Color::label())->setAlpha(0.14);
            break;
        case 53: // Animators
            for (int i = 0; i < 7; ++i) {
                const double at = i / 6.0, arc = std::sin(at * std::numbers::pi);
                board.block({52 + at * 172, 104 - arc * 62, 44, 44}, 22, blue)
                    ->setAlpha(i == 6 ? 1 : 0.06 + 0.07 * i);
            }
            break;
        case 54: { // Canvas & Timeline
            auto chart = Canvas::create([](GraphicsContext &context, lightmorph::Size size) {
                constexpr std::array heights = {0.35, 0.55, 0.42, 0.78, 0.62, 1.0, 0.8};
                for (size_t i = 0; i < heights.size(); ++i) {
                    const double height = size.height * heights[i];
                    context.fill(
                        lightmorph::Path::roundedRectangle({i * 28.0, size.height - height, 20, height}, 7),
                        i == 5 ? Color::systemBlue() : lineColor()
                    );
                }
            });
            board.add(chart, {66, 36, 190, 108});
            break;
        }
        case 55: // Scroll Transitions
            for (const double side : {-1.0, 1.0}) {
                board.photograph({110 + side * 100, 46, 100, 88}, 18, GalleryWallpaper::Waves)
                    .view()
                    ->setAlpha(0.4);
            }
            board.photograph({96, 28, 128, 124}, 24, GalleryWallpaper::Waves);
            break;
        case 56: // Zoom Transition
            board.photograph({112, 22, 172, 136}, 22, GalleryWallpaper::Sunset).view()->setAlpha(0.45);
            board.photograph({72, 58, 128, 96}, 18, GalleryWallpaper::Sunset).view()->setAlpha(0.75);
            board.photograph({36, 92, 80, 58}, 14, GalleryWallpaper::Sunset);
            break;
        case 57: { // Zooming
            const auto photo = board.photograph({60, 24, 200, 132}, 22, GalleryWallpaper::Coast);
            const auto level = photo.glass({128, 86, 60, 36}, 18);
            level.text("2×", {0, 0, 60, 36}, 16, FontWeight::Semibold, Color::label(), TextAlignment::Center);
            break;
        }
        case 58: { // Tips
            const auto tip = board.glass({44, 46, 232, 88}, 24);
            tip.symbol("lightbulb.fill", {36, 44}, 28, Color::systemYellow());
            tip.text("Tip", {68, 14, 120, 24}, 16, FontWeight::Semibold);
            tip.line(68, 46, 132);
            tip.line(68, 62, 96);
            tip.symbol("xmark", {210, 24}, 11, Color::secondaryLabel());
            break;
        }
        case 59: { // Split View
            board.card({44, 30, 88, 120}, 18).line(16, 20, 50);
            const auto detail = board.card({148, 30, 128, 120}, 18);
            detail.line(18, 20, 86);
            detail.line(18, 38, 64);
            board.block({137.5, 72, 5, 36}, 2.5, Color::secondaryLabel());
            break;
        }
        case 60: { // Matched Geometry
            const auto small = board.card({36, 64, 100, 52}, 18);
            small.block({9, 9, 34, 34}, 9, blue);
            small.line(52, 22, 34);
            const auto large = board.card({172, 22, 112, 136}, 24);
            large.block({14, 14, 84, 84}, 14, blue);
            large.line(14, 110, 60);
            board.symbol("chevron.forward", {154, 90}, 16, Color::secondaryLabel());
            break;
        }
        case 61: { // Dragging in Lists
            const auto list = board.card({60, 22, 200, 136}, 22);
            list.line(20, 20, 100);
            list.line(20, 108, 84);
            const auto lifted = board.glass({48, 66, 236, 48}, 18);
            lifted.line(22, 20, 120);
            lifted.symbol("line.3.horizontal", {208, 24}, 17, Color::secondaryLabel());
            break;
        }
        case 62: { // Scroll Edge Effects
            const auto page = board.card({40, 20, 240, 200}, 26);
            for (int i = 0; i < 7; ++i) {
                page.line(20, 14 + i * 22, i % 3 == 2 ? 120 : 196);
            }
            auto fade = GradientView::create(
                Gradient::linear(
                    {{cardColor(), 0.35}, {adaptive({1, 1, 1, 0}, {0.20, 0.23, 0.27, 0}), 1}}, {0, 0}, {0, 1}
                )
            );
            page.add(fade, {0, 0, 240, 84});
            page.glassSymbols({"chevron.backward"}, 14, 14, 42);
            page.glassSymbols({"heart", "ellipsis"}, 140, 14, 42);
            break;
        }
        case 63: { // Background Extension
            const auto photo = board.photograph(whole, 0, GalleryWallpaper::Sunset);
            const auto sidebar = photo.glass({14, 14, 104, 152}, 22);
            for (int i = 0; i < 4; ++i) {
                sidebar.line(18, 24 + i * 24, i % 2 ? 50 : 66);
            }
            break;
        }
        case 64: // Corners
            board.block({86, 26, 400, 260}, 52, cardColor());
            board.block({104, 44, 400, 260}, 34, lineColor());
            board.block({122, 62, 400, 260}, 16, blue);
            break;
        case 65: { // Split View Controller
            const auto window = board.card({36, 24, 248, 180}, 24);
            const auto sidebar = window.glass({10, 10, 80, 180}, 16);
            sidebar.block({8, 30, 64, 22}, 8, blue);
            for (int i = 0; i < 5; ++i) {
                sidebar.block({16, 14 + i * 23.5, 44, 8}, 4, i == 1 ? white : lineColor());
            }
            window.line(110, 26, 90, 12);
            window.line(110, 56, 116);
            window.line(110, 74, 96);
            break;
        }
        case 66: { // Glass Transitions
            auto container = std::make_shared<VisualEffectView>(GlassContainerEffect::effectWithSpacing(34));
            board.photograph(whole, 0, GalleryWallpaper::Waves).add(container, whole);
            const Board group(container->contentView());
            group.glassSymbols({"plus"}, 74, 58, 64);
            group.glassSymbols({"camera", "mic"}, 142, 58, 64);
            break;
        }
        case 67: { // Text Loupe
            board.text(
                "Hold to place it",
                {40, 112, 240, 34},
                22,
                FontWeight::Regular,
                Color::label(),
                TextAlignment::Center
            );
            const auto loupe = board.glass({88, 30, 144, 66}, 33);
            loupe.text(
                "to place", {0, 0, 144, 66}, 32, FontWeight::Regular, Color::label(), TextAlignment::Center
            );
            loupe.caret(50, 14, 38);
            break;
        }
        case 68: { // Font Picker
            const auto list = board.card({60, 24, 200, 132}, 24);
            const std::array<std::pair<const char *, FontWeight>, 3> faces = {
                {{"Regular", FontWeight::Regular}, {"Medium", FontWeight::Medium}, {"Bold", FontWeight::Bold}}
            };
            for (size_t i = 0; i < faces.size(); ++i) {
                list.text(faces[i].first, {20, 44.0 * i, 130, 44}, 17, faces[i].second);
                if (i > 0) {
                    list.block({20, 44.0 * i, 180, 0.5}, 0, Color::separator());
                }
            }
            list.symbol("checkmark", {174, 66}, 14, blue);
            break;
        }
        case 69: { // Sheet
            const auto screen = board.card({84, 18, 152, 200}, 26);
            screen.line(20, 22, 80, 10);
            screen.block({0, 0, 152, 200}, 26, Color(0, 0, 0, 0.16));
            const auto sheet = board.glass({92, 70, 136, 150}, 24);
            sheet.block({54, 8, 28, 4}, 2, Color::tertiaryLabel());
            sheet.line(18, 30, 64, 10);
            sheet.line(18, 54, 100);
            sheet.line(18, 72, 82);
            break;
        }
        case 70: // Text Formatting
            board.glassSymbols({"bold", "italic", "underline", "strikethrough"}, 62, 34);
            board.glassSymbols({"text.alignleft", "text.aligncenter", "text.alignright"}, 86, 96);
            break;
        case 71: { // Video Player
            board.photograph({48, 27, 224, 126}, 16, GalleryWallpaper::Coast);
            board.glass({138, 66, 44, 44}, 22).symbol("play.fill", {22.5, 22}, 18);
            const auto bar = board.glass({58, 121, 204, 24}, 12);
            bar.block({14, 10, 176, 4}, 2, Color::label().withAlphaComponent(0.25f));
            bar.block({14, 10, 72, 4}, 2, Color::label());
            break;
        }
        case 72: { // Now Playing
            const auto card = board.glass({44, 34, 232, 112}, 22);
            card.photograph({14, 14, 40, 40}, 8, GalleryWallpaper::Sunset);
            card.line(64, 27, 92, 8);
            card.line(64, 42, 58);
            card.block({14, 66, 204, 4}, 2, Color::label().withAlphaComponent(0.25f));
            card.block({14, 66, 84, 4}, 2, Color::label());
            card.symbol("backward.fill", {72, 90}, 14);
            card.symbol("pause.fill", {116, 90}, 20);
            card.symbol("forward.fill", {160, 90}, 14);
            break;
        }
        case 73: { // Device Card
            const auto card = board.card({70, 26, 180, 140}, 26);
            card.line(56, 18, 68, 8);
            card.add(devicePicture("AirPods"), {58, 36, 64, 60});
            card.block({20, 108, 140, 18}, 9, Color::systemBlue());
            break;
        }
        default:
            break;
    }
}

class GalleryTileView final : public View {
    public:
    static std::shared_ptr<GalleryTileView> create(size_t component) {
        auto tile = std::make_shared<GalleryTileView>();
        tile->setClipsToBounds(true);
        tile->setUserInteractionEnabled(false);
        tile->ground_ = GradientView::create(
            Gradient::linear(
                {{adaptive({0.961, 0.961, 0.973, 1}, {0.141, 0.141, 0.149, 1}), 0},
                 {adaptive({0.878, 0.878, 0.902, 1}, {0.086, 0.086, 0.094, 1}), 1}},
                {0.1, 0},
                {0.9, 1}
            )
        );
        tile->addSubview(tile->ground_);
        tile->board_ = std::make_shared<View>();
        tile->board_->setBounds({0, 0, boardSize.width, boardSize.height});
        tile->addSubview(tile->board_);
        draw(Board(tile->board_), component);
        return tile;
    }

    protected:
    void layoutSubviews() override {
        const auto size = bounds().size;
        ground_->setFrame(bounds());
        const double scale = std::max(size.width / boardSize.width, size.height / boardSize.height);
        board_->setCenter({size.width / 2, size.height / 2});
        board_->setTransform(lightmorph::Transform3D::scale(scale, scale));
    }

    private:
    std::shared_ptr<GradientView> ground_;
    std::shared_ptr<View> board_;
};
} // namespace

std::shared_ptr<View> makeGalleryTile(size_t component) {
    return GalleryTileView::create(component);
}
