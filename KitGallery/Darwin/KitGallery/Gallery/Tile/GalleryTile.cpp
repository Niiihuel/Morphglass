//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Gallery/Tile/GalleryTile.h"
#include "KitGallery/Darwin/KitGallery/Components/DeviceCard/DeviceCardDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/Player/DemoPlayer.h"
#include "KitGallery/Darwin/KitGallery/Components/TabBar/TabBarDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Stage/GalleryStage.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Wallpaper/GalleryWallpaper.h"
#include "KitGallery/Darwin/KitGalleryIOS/Gallery/GalleryListPage.h"
#include "KitGallery/Darwin/KitGalleryIOS/Gallery/GalleryPages.h"
#include "Morphglass/Controllers/DeviceCardController/DeviceCardController.h"
#include "Morphglass/Views/HandwritingView/HandwritingView.h"
#include "Morphglass/Controllers/FontPickerViewController/FontPickerViewController.h"
#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include "Morphglass/Controllers/Presentation/PopoverPresentationController.h"
#include "Morphglass/Controllers/TextFormattingViewController/TextFormattingViewController.h"
#include "Morphglass/Images/Image.h"
#include "Morphglass/Interactions/EditMenuInteraction/EditMenuInteraction.h"
#include "Morphglass/Interactions/TextLoupeSession/TextLoupeSession.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Views/ActivityIndicatorView/ActivityIndicatorView.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/CalendarView/CalendarView.h"
#include "Morphglass/Views/ColorWell/ColorWell.h"
#include "Morphglass/Views/DatePicker/DatePicker.h"
#include "Morphglass/Views/Gauge/Gauge.h"
#include "Morphglass/Views/GradientView/GradientView.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/MeshGradientView/MeshGradientView.h"
#include "Morphglass/Views/NowPlayingView/NowPlayingView.h"
#include "Morphglass/Views/PageControl/PageControl.h"
#include "Morphglass/Views/Picker/Picker.h"
#include "Morphglass/Views/ProgressView/ProgressView.h"
#include "Morphglass/Views/SegmentedControl/SegmentedControl.h"
#include "Morphglass/Views/Slider/Slider.h"
#include "Morphglass/Views/Stepper/Stepper.h"
#include "Morphglass/Views/Switch/Switch.h"
#include "Morphglass/Views/TabBar/TabBar.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include "Morphglass/Application/Window.h"
#include <chrono>
#include <functional>
#include <utility>

using namespace morphglass;

namespace {
constexpr lightmorph::Size boardSize{320, 180};
const lightmorph::Point middle{boardSize.width / 2, boardSize.height / 2};
const lightmorph::Rect whole{0, 0, boardSize.width, boardSize.height};

Color adaptive(Color light, Color dark) {
    return Color::dynamic([light, dark](const TraitCollection &traits) {
        return traits.userInterfaceStyle == UserInterfaceStyle::Dark ? dark : light;
    });
}

// What is laid out larger than the place that it is scaled to, which is no reason to keep off its edges.
class Pane final : public View {
    protected:
    ScreenEdge edgesPropagatingSafeAreaInsetsToSubviews() const override {
        return ScreenEdge::None;
    }
};

// A page made for a tile, with one thing in the middle, and what is shown over it once it is in sight.
class SmallPage final : public ViewController {
    public:
    SmallPage(std::shared_ptr<View> content, lightmorph::Size size)
        : content_(std::move(content)), size_(size) {}

    protected:
    void viewDidLoad() override {
        ViewController::viewDidLoad();
        view()->setBackgroundColor(Color::systemGroupedBackground());
        view()->addSubview(content_);
    }

    void viewDidLayoutSubviews() override {
        ViewController::viewDidLayoutSubviews();
        const auto bounds = view()->bounds().size;
        content_->setFrame({(bounds.width - size_.width) / 2, 44, size_.width, size_.height});
    }

    private:
    std::shared_ptr<View> content_;
    lightmorph::Size size_;
};

std::vector<std::shared_ptr<MenuElement>>
commands(std::initializer_list<std::pair<const char *, const char *>> names) {
    std::vector<std::shared_ptr<MenuElement>> result;
    for (const auto &[title, image] : names) {
        result.push_back(Action::create(title, image ? Image::systemNamed(image) : nullptr, {}, [](Action &) {
        }));
    }
    return result;
}

class EditCommands final : public EditMenuInteractionDelegate {
    public:
    std::shared_ptr<Menu>
    menuForConfiguration(EditMenuInteraction &, const EditMenuConfiguration &) override {
        return Menu::create(
            {}, nullptr, {}, {}, commands({{"Cut", nullptr}, {"Copy", nullptr}, {"Paste", nullptr}})
        );
    }
};

class Board {
    public:
    Board(
        std::shared_ptr<View> view,
        std::vector<std::shared_ptr<void>> &kept,
        std::function<void()> &ready,
        bool presents
    )
        : view_(std::move(view)), kept_(kept), ready_(ready), presents_(presents) {}

    void add(const std::shared_ptr<View> &view, lightmorph::Rect frame) const {
        view->setFrame(frame);
        view_->addSubview(view);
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

    void text(std::string string, double size, FontWeight weight) const {
        auto label = std::make_shared<Label>();
        label->setText(std::move(string));
        label->setFont(Font::systemFont(size, weight));
        label->setTextAlignment(TextAlignment::Center);
        add(label, whole);
    }

    // The same picture in both appearances, as a photograph is.
    void photograph(lightmorph::Rect frame, double radius, GalleryWallpaper wallpaper) const {
        auto photo = std::make_shared<GalleryWallpaperView>(wallpaper);
        photo->setOverrideUserInterfaceStyle(UserInterfaceStyle::Light);
        photo->setCornerConfiguration(CornerConfiguration::corners(CornerRadius::fixed(radius)));
        photo->setClipsToBounds(true);
        add(photo, frame);
    }

    void glass(lightmorph::Rect frame, const char *symbol, GlassEffectStyle style, Color color) const {
        auto result = std::make_shared<VisualEffectView>(GlassEffect::effectWithStyle(style));
        result->setContinuousCornerRadius(26);
        auto icon = std::make_shared<ImageView>(Image::systemNamed(
            symbol, ImageSymbolConfiguration::withPointSize(28, ImageSymbolWeight::Regular)
        ));
        icon->setContentGravity(lightmorph::ContentGravity::Center);
        icon->setTintColor(color);
        icon->setFrame({0, 0, frame.size.width, frame.size.height});
        result->contentView()->addSubview(icon);
        add(result, frame);
    }

    // A sample of the component's own page. A card fills the tile, or is `width` wide, and another is on a
    // platter, as in the page.
    void sample(size_t component, size_t section, size_t row, double width = 0) const {
        const auto page = std::static_pointer_cast<GalleryListPage>(makeGalleryPage(component));
        kept_.push_back(page);
        const auto &sample = page->sections().at(section).rows.at(row);
        if (sample.style == GalleryRow::Style::Card) {
            const double height = *sample.height;
            const double fits = std::max(width, height * 16 / 9);
            addScaled(sample.view, middle, boardSize.width / fits, {fits, height});
            return;
        }
        constexpr double margin = 18;
        width = width > 0 ? width : 320;
        const double height = sample.height.value_or(sample.view->sizeThatFits({width, 1000}).height);
        auto platter = std::make_shared<View>();
        platter->setBackgroundColor(adaptive({1, 1, 1, 1}, {0.173, 0.173, 0.18, 1}));
        platter->setCornerConfiguration(CornerConfiguration::corners(CornerRadius::fixed(26)));
        platter->setClipsToBounds(true);
        sample.view->setFrame({margin, margin, width, height});
        platter->addSubview(sample.view);
        const lightmorph::Size size{width + margin * 2, height + margin * 2};
        addScaled(platter, middle, std::min(272 / size.width, 144 / size.height), size);
    }

    // What the component's page shows first, where it shows one thing at a time.
    void stage(size_t component) const {
        const auto page = makeGalleryPage(component);
        kept_.push_back(page);
        const auto &pane = firstStagePane(page);
        if (pane.photograph) {
            photograph(whole, 0, *pane.photograph);
        }
        const double scale = pane.size ? 272 / pane.size->width : 0.68;
        const auto size =
            pane.size.value_or(lightmorph::Size{boardSize.width / scale, boardSize.height / scale});
        addScaled(pane.content, middle, scale, size);
    }

    // A whole page, laid out for `width`, in a window that rises from the bottom of the tile.
    void page(const std::shared_ptr<ViewController> &page, double width) const {
        kept_.push_back(page);
        page->setDefinesPresentationContext(true);
        const lightmorph::Rect place{30, 20, boardSize.width - 60, boardSize.height - 20};
        const double scale = place.size.width / width;
        const lightmorph::Size size{width, place.size.height / scale};
        const auto top = CornerRadius::fixed(14 / scale);
        const auto corners =
            CornerConfiguration::corners(top, top, CornerRadius::fixed(0), CornerRadius::fixed(0));
        auto window = std::make_shared<Pane>();
        window->setCornerConfiguration(corners);
        window->setClipsToBounds(true);
        page->view()->setFrame({0, 0, size.width, size.height});
        window->addSubview(page->view());
        // Apart from the window, whose clip leaves its own out.
        auto shadow = std::make_shared<View>();
        shadow->setBackgroundColor(Color::systemBackground());
        shadow->setCornerConfiguration(
            CornerConfiguration::corners(
                CornerRadius::fixed(14),
                CornerRadius::fixed(14),
                CornerRadius::fixed(0),
                CornerRadius::fixed(0)
            )
        );
        shadow->layer()->setShadowOpacity(0.16f);
        shadow->layer()->setShadowRadius(14);
        shadow->layer()->setShadowOffset({0, 3});
        add(shadow, place);
        addScaled(
            window,
            {place.origin.x + place.size.width / 2, place.origin.y + place.size.height / 2},
            scale,
            size
        );
    }

    // A page with one thing in it, which presents another over it. On its own in a tile that presents
    // nothing.
    std::shared_ptr<ViewController>
    small(const std::shared_ptr<View> &content, lightmorph::Size size, double width) const {
        if (!presents_) {
            addScaled(content, middle, std::min(1.2, 240 / size.width), size);
            return nullptr;
        }
        auto page = std::make_shared<SmallPage>(content, size);
        this->page(page, width);
        return page;
    }

    void page(size_t component, double width) const {
        auto page = makeGalleryPage(component);
        auto navigation = std::make_shared<NavigationController>();
        navigation->setViewControllers({page});
        page->view();
        const auto item = page->navigationItem();
        navigation->setNavigationBarHidden(
            item->leftBarButtonItems().empty() && item->rightBarButtonItems().empty() &&
            !item->searchController() && !item->titleView()
        );
        this->page(navigation, width);
    }

    // The page, and what one of its rows presents.
    void presenting(size_t component, size_t section, size_t row, double width) const {
        const auto page = std::static_pointer_cast<GalleryListPage>(makeGalleryPage(component));
        // Wide enough for what it presents, which a tile that presents nothing has no need of.
        this->page(page, presents_ ? width : 480);
        whenReady([page = page.get(), section, row] {
            page->sections().at(section).rows.at(row).handler(nullptr);
        });
    }

    // What it presents over its window, once it is in one and has its size.
    void whenReady(std::function<void()> ready) const {
        ready_ = std::move(ready);
    }

    void keep(std::shared_ptr<void> object) const {
        kept_.push_back(std::move(object));
    }

    private:
    std::shared_ptr<View> view_;
    std::vector<std::shared_ptr<void>> &kept_;
    std::function<void()> &ready_;
    bool presents_;
};

std::shared_ptr<Button> filledButton(const char *title) {
    auto button = std::make_shared<Button>();
    auto configuration = ButtonConfiguration::glass(ButtonConfiguration::Style::ProminentGlass);
    configuration.title = title;
    button->setConfiguration(std::move(configuration));
    return button;
}

// Every tile is the component itself, or the page of the gallery that shows it.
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
        case 5: // Image View
            board.photograph({76, 30, 168, 120}, 20, GalleryWallpaper::Flowers);
            break;
        case 6: // View
            board.photograph({78, 34, 92, 72}, 20, GalleryWallpaper::Dunes);
            board.photograph({114, 54, 92, 72}, 20, GalleryWallpaper::Sky);
            board.photograph({150, 74, 92, 72}, 20, GalleryWallpaper::Sea);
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
            board.text("Aa", 92, FontWeight::Semibold);
            break;
        case 13: { // Slider
            auto slider = std::make_shared<Slider>();
            slider->setMinimumValueImage(Image::systemNamed("sun.min"));
            slider->setMaximumValueImage(Image::systemNamed("sun.max.fill"));
            slider->setValue(0.6f);
            board.addScaled(slider, middle, 1.2, {216, 34});
            break;
        }
        case 14: { // Visual Effect
            board.photograph(whole, 0, GalleryWallpaper::Sky);
            board.glass({50, 48, 104, 84}, "sparkles", GlassEffectStyle::Regular, Color::label());
            board.glass({166, 48, 104, 84}, "sparkles", GlassEffectStyle::Clear, white);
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
        case 20: { // Picker View
            auto picker = Picker::create(
                {{"Vanilla"}, {"Chocolate"}, {"Pistachio"}, {"Lemon"}, {"Hazelnut"}}, PickerStyle::Wheel
            );
            picker->setSelectedIndex(2);
            board.add(picker, {60, -10, 200, 200});
            break;
        }
        case 30: { // Date Picker
            using namespace std::chrono;
            auto picker = std::make_shared<DatePicker>();
            picker->setMode(DatePickerMode::DateAndTime);
            picker->setPreferredStyle(DatePickerStyle::Compact);
            picker->setDate(local_days{year{2026} / December / 24} + 20h);
            board.addScaled(picker, middle, 1.15, picker->sizeThatFits({300, 60}));
            break;
        }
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
        case 3:  // Liquid Lens
        case 22: // Route Picker
        case 24: // Stack View
        case 33: // Text View
        case 41: // Grid
        case 42: // Async Image
        case 54: // Canvas & Timeline
        case 55: // Scroll Transitions
        case 57: // Zooming
        case 58: // Tips
        case 76: // Charts
        case 64: // Corners
        case 66: // Glass Transitions
            board.sample(component, 0, 0);
            break;
        case 29: // Toolbar
        case 39: // Control Group
        case 77: // Control Tile
            board.stage(component);
            break;
        case 50: // Shapes & Gradients
        case 51: // Symbol Effects
            board.sample(component, 0, 0, 480);
            break;
        case 60: { // Matched Geometry
            // The player as it is before it opens, at the bottom of its card.
            const auto page = std::static_pointer_cast<GalleryListPage>(makeGalleryPage(component));
            board.keep(page);
            board.addScaled(page->sections().front().rows.front().view, {160, -54}, 0.9, {320, 400});
            break;
        }
        case 23: // Text Field
            board.sample(component, 1, 1, 260);
            break;
        case 34: // Search Bar
            board.sample(component, 1, 0, 260);
            break;
        case 52: // Text Transitions
            board.sample(component, 1, 0, 360);
            break;
        case 4:  // Control & Flex
        case 38: // Disclosure Group
        case 9:  // Scroll View
        case 10: // Navigation
        case 25: // Page View Controller
        case 26: // Tab Bar Controller
        case 31: // Content Unavailable
        case 40: // Search Controller
        case 44: // Form
        case 45: // Outline
        case 48: // Document
        case 53: // Animators
        case 56: // Zoom Transition
        case 59: // Split View
        case 62: // Scroll Edge Effects
        case 63: // Background Extension
        case 71: // Video Player
        case 78: // Posters & Cards
            board.page(component, 480);
            break;
        case 11: // Collection View
        case 19: // Pointer
        case 27: // Refresh Control
        case 35: // Table View
        case 47: // Table & Inspector
        case 49: // Drag & Drop
        case 61: // Dragging in Lists
            board.page(component, 600);
            break;
        case 12: // Alert
            board.presenting(component, 0, 1, 480);
            break;
        case 65: // Split View Controller
            board.presenting(component, 0, 0, 900);
            break;
        case 69: // Sheet
            board.presenting(component, 0, 1, 900);
            break;
        case 21: { // Context Menu
            const auto button = filledButton("Options");
            button->setMenu(
                Menu::create(
                    {},
                    nullptr,
                    {},
                    {},
                    commands(
                        {{"Copy", "doc.on.doc"},
                         {"Share", "square.and.arrow.up"},
                         {"Favorite", "star"},
                         {"Print", "printer"}}
                    )
                )
            );
            button->setShowsMenuAsPrimaryAction(true);
            board.small(button, {120, 48}, 440);
            board.whenReady([button] { button->showMenu(); });
            break;
        }
        case 28: { // Calendar View
            auto platter = std::make_shared<View>();
            platter->setBackgroundColor(adaptive({1, 1, 1, 1}, {0.173, 0.173, 0.18, 1}));
            platter->setCornerConfiguration(CornerConfiguration::corners(CornerRadius::fixed(36)));
            auto calendar = std::make_shared<CalendarView>();
            calendar->setSelectionMode(CalendarSelectionMode::SingleDay);
            calendar->setFrame({14, 10, 340, 320});
            platter->addSubview(calendar);
            board.addScaled(platter, middle, 0.47, {368, 340});
            break;
        }
        case 32: { // Popover
            const auto button = filledButton("Brightness");
            const auto root = board.small(button, {140, 48}, 440);
            board.whenReady([root = root.get(), button] {
                auto slider = std::make_shared<Slider>();
                slider->setMinimumValueImage(Image::systemNamed("sun.min"));
                slider->setMaximumValueImage(Image::systemNamed("sun.max.fill"));
                slider->setValue(0.6f);
                auto content = std::make_shared<SmallPage>(slider, lightmorph::Size{220, 34});
                content->setPreferredContentSize({260, 120});
                content->setModalPresentationStyle(PresentationStyle::Popover);
                content->popoverPresentationController()->setSourceView(button);
                content->popoverPresentationController()->setAdaptsToSheet(false);
                root->present(content, true);
            });
            break;
        }
        case 46: { // Edit Menu & Tool Tips
            auto label = std::make_shared<Label>();
            label->setText("Selection");
            label->setFont(Font::systemFont(34, FontWeight::Medium));
            label->setTextAlignment(TextAlignment::Center);
            label->setTextColor(blue);
            const auto delegate = std::make_shared<EditCommands>();
            const auto interaction = std::make_shared<EditMenuInteraction>(delegate);
            label->addInteraction(interaction);
            board.keep(delegate);
            board.small(label, {200, 150}, 440);
            board.whenReady([interaction] { interaction->presentEditMenu({"selection", {100, 52}}); });
            break;
        }
        case 67: { // Text Loupe
            auto label = std::make_shared<Label>();
            label->setText("Hold to place it");
            label->setFont(Font::systemFont(30));
            label->setTextAlignment(TextAlignment::Center);
            board.small(label, {300, 150}, 400);
            const auto session = std::make_shared<std::shared_ptr<TextLoupeSession>>();
            board.keep(session);
            board.whenReady([session, label] { *session = TextLoupeSession::begin({130, 84}, label); });
            break;
        }
        case 68: // Font Picker
            board.page(std::make_shared<FontPickerViewController>(), 480);
            break;
        case 70: // Text Formatting
            board.page(std::make_shared<TextFormattingViewController>(), 480);
            break;
        case 72: { // Now Playing
            board.photograph(whole, 0, GalleryWallpaper::Sea);
            auto player = NowPlayingView::create(std::make_shared<DemoPlayer>(201, 48));
            player->setOverrideUserInterfaceStyle(UserInterfaceStyle::Dark);
            ImageSymbolConfiguration small;
            small.displayScale = 0.75;
            const auto bundle = galleryResourceBundle();
            player->setNowPlaying(
                bundle ? Image::named("Wallpapers/CoastLight", *bundle, small) : nullptr,
                "Low Tide",
                "The Harbor Lights"
            );
            player->setTrackHandler([](bool) {});
            player->setFavoriteHandler([](bool) {});
            const double height = player->sizeThatFits({374, 1000}).height;
            board.addScaled(player, middle, 0.74, {374, height});
            break;
        }
        case 73: { // Device Card
            board.photograph(whole, 0, GalleryWallpaper::Dunes);
            const auto card = DeviceCardController::create(
                {.name = "Earbuds",
                 .parts = {
                     {.picture = devicePicture("Earbuds"), .batteryLevel = 1, .isCharging = true},
                     {.picture = devicePicture("Case"), .batteryLevel = 0.64}
                 }}
            );
            board.keep(card);
            // As tall as a phone, so that the card has all of its height.
            auto phone = std::make_shared<Pane>();
            const auto &view = card->view();
            const lightmorph::Size size{390, view->sizeThatFits({390, 0}).height};
            view->layer()->setCornerRadius(56);
            view->setFrame({0, 0, size.width, size.height});
            phone->addSubview(view);
            board.addScaled(phone, {middle.x, middle.y + (874 - size.height) * 0.2}, 0.4, {size.width, 874});
            break;
        }
        case 74: { // Welcome
            board.photograph(whole, 0, GalleryWallpaper::Waves);
            const auto word = HandwritingView::create("hello");
            word->setLetterHeight(36);
            board.add(word, whole);
            break;
        }
        case 75: // File Picker
            board.page(component, 480);
            break;
        default:
            break;
    }
}

class GalleryTileView final : public View {
    public:
    static std::shared_ptr<GalleryTileView> create(size_t component, bool presents) {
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
        tile->board_ = std::make_shared<Pane>();
        tile->board_->setBounds({0, 0, boardSize.width, boardSize.height});
        tile->addSubview(tile->board_);
        draw(Board(tile->board_, tile->kept_, tile->ready_, presents), component);
        if (!presents) {
            tile->ready_ = nullptr;
        }
        return tile;
    }

    protected:
    // A tile is its component in small, laid out in the points of a phone, also on a television.
    void didMoveToWindow() override {
        View::didMoveToWindow();
        TraitCollection traits;
        if (window() && window()->traitCollection().userInterfaceIdiom == UserInterfaceIdiom::TV) {
            traits.userInterfaceIdiom = UserInterfaceIdiom::Phone;
        }
        board_->setTraitOverrides(traits);
    }

    void layoutSubviews() override {
        const auto size = bounds().size;
        ground_->setFrame(bounds());
        const double scale = std::max(size.width / boardSize.width, size.height / boardSize.height);
        board_->setCenter({size.width / 2, size.height / 2});
        board_->setTransform(lightmorph::Transform3D::scale(scale, scale));
        if (ready_) {
            setNeedsAnimationUpdate();
        }
    }

    // In the frame after the layout, when what presents is in its place.
    bool advanceAnimations(double timestamp) override {
        const bool animates = View::advanceAnimations(timestamp);
        if (ready_ && window()) {
            std::exchange(ready_, nullptr)();
        }
        return animates;
    }

    private:
    std::shared_ptr<GradientView> ground_;
    std::shared_ptr<View> board_;
    std::vector<std::shared_ptr<void>> kept_;
    std::function<void()> ready_;
};
} // namespace

std::shared_ptr<View> makeGalleryTile(size_t component, bool presents) {
    return GalleryTileView::create(component, presents);
}
