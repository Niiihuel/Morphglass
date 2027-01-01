//
//  Created by ktiays on 2026/9/25.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "KitGallery/Darwin/KitGalleryIOS/Gallery/GalleryPages.h"
#include "KitGallery/Darwin/KitGallery/Components/Alert/AlertDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/CollectionView/CollectionViewDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/Button/ButtonDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/ContextMenu/ContextMenuDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/Navigation/NavigationDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/PickerView/PickerViewDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/Pointer/PointerDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/DeviceCard/DeviceCardDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/Welcome/WelcomeDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/NowPlaying/NowPlayingDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/Player/PlayerDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/RoutePicker/RoutePickerDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/TabBar/TabBarDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/StackView/StackViewDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/PageViewController/PageViewControllerDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/TabBarController/TabBarControllerDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/RefreshControl/RefreshControlDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/CalendarView/CalendarViewDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/Toolbar/ToolbarDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/DatePicker/DatePickerDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/ContentUnavailable/ContentUnavailableDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/Popover/PopoverDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/TableView/TableViewDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/ColorWell/ColorWellDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/Gauge/GaugeDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/DisclosureGroup/DisclosureGroupDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/ControlGroup/ControlGroupDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/ControlTile/ControlTileDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/Dock/DockDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/Widget/WidgetDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/PosterView/PosterViewDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/FaceScan/FaceScanDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/SearchController/SearchControllerDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/GridView/GridViewDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/AsyncImageView/AsyncImageViewDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/MeshGradientView/MeshGradientViewDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/Form/FormDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/Outline/OutlineDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/Interactions/InteractionsDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/Table/TableDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/Document/DocumentDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/DragAndDrop/DragAndDropDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/Shapes/ShapesDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/SymbolEffects/SymbolEffectsDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/ContentTransitions/ContentTransitionsDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/Animators/AnimatorsDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/Canvas/CanvasDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/ScrollTransitions/ScrollTransitionsDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/ZoomTransition/ZoomTransitionDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/Zooming/ZoomingDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/Tips/TipsDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/SplitView/SplitViewDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/MatchedGeometry/MatchedGeometryDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/ListDragAndDrop/ListDragAndDropDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/ScrollEdges/ScrollEdgesDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/BackgroundExtension/BackgroundExtensionDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/Corners/CornersDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/SplitViewController/SplitViewControllerDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/GlassTransitions/GlassTransitionsDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/TextLoupe/TextLoupeDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/Charts/ChartsDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/FilePicker/FilePickerDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/FontPicker/FontPickerDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/Sheet/SheetDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/TextFormatting/TextFormattingDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/GalleryScene.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Stage/GalleryStage.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Wallpaper/GalleryWallpaper.h"
#include "Morphglass/Interactions/FlexInteraction/FlexInteraction.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Views/ActivityIndicatorView/ActivityIndicatorView.h"
#include "Morphglass/Views/BarButtonItem/BarButtonItem.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/Toolbar/Toolbar.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/NavigationItem/NavigationItem.h"
#include "Morphglass/Views/PageControl/PageControl.h"
#include "Morphglass/Views/ProgressView/ProgressView.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include "Morphglass/Views/SegmentedControl/SegmentedControl.h"
#include "Morphglass/Views/Slider/Slider.h"
#include "Morphglass/Views/Stepper/Stepper.h"
#include "Morphglass/Views/Switch/Switch.h"
#include "Morphglass/Views/TextField/TextField.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include "KitGallery/Darwin/KitGallery/Components/Text/TextDemo.h"
#include "Morphglass/Views/TextView/TextView.h"
#include "Morphglass/Views/SearchBar/SearchBar.h"
#include <algorithm>
#include <array>
#include <cmath>

using namespace morphglass;

namespace {
using Component = GalleryComponent;
using Pane = GalleryStagePane;

// A page whose view is supplied whole, such as a full-screen scene.
class ViewPage final : public ViewController {
    public:
    ViewPage(std::string title, std::function<std::shared_ptr<morphglass::View>()> makeView)
        : makeView_(std::move(makeView)) {
        setTitle(std::move(title));
        navigationItem()->setLargeTitleDisplayMode(LargeTitleDisplayMode::Never);
    }

    protected:
    void loadView() override {
        setView(makeView_());
    }

    private:
    std::function<std::shared_ptr<morphglass::View>()> makeView_;
};

// A vertical scroll view holding a horizontal wallpaper pager synced with a PageControl, plus feed rows.
class ScrollViewPage final : public ViewController, public ScrollViewDelegate {
    public:
    explicit ScrollViewPage(std::string title) {
        setTitle(std::move(title));
        navigationItem()->setLargeTitleDisplayMode(LargeTitleDisplayMode::Never);
    }

    void scrollViewDidScroll(morphglass::ScrollView &scrollView) override {
        if (&scrollView != pages_.get() || pages_->bounds().size.width <= 0) {
            return;
        }
        const int page =
            static_cast<int>(std::round(pages_->contentOffset().x / pages_->bounds().size.width));
        pageControl_->setCurrentPage(std::clamp(page, 0, static_cast<int>(slides_.size()) - 1));
    }

    protected:
    void loadView() override {
        scroll_ = std::make_shared<morphglass::ScrollView>();
        scroll_->setBackgroundColor(Color::systemBackground());
        scroll_->setAlwaysBounceVertical(true);
        scroll_->setDirectionalLockEnabled(true);

        pages_ = std::make_shared<morphglass::ScrollView>();
        pages_->setPagingEnabled(true);
        pages_->setDirectionalLockEnabled(true);
        pages_->setShowsHorizontalScrollIndicator(false);
        pages_->setClipsToBounds(false);
        pages_->setDelegate(std::dynamic_pointer_cast<ScrollViewDelegate>(shared_from_this()));
        scroll_->addSubview(pages_);

        constexpr std::array wallpapers = {
            GalleryWallpaper::Sea, GalleryWallpaper::Dunes, GalleryWallpaper::Sky, GalleryWallpaper::Flowers
        };
        for (size_t index = 0; index < wallpapers.size(); ++index) {
            auto page = std::make_shared<GalleryWallpaperView>(wallpapers[index]);
            page->layer()->setCornerRadius(18);
            page->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
            auto badge = std::make_shared<morphglass::View>();
            badge->setBackgroundColor(Color::black().withAlphaComponent(0.36f));
            badge->layer()->setCornerRadius(16);
            badge->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
            auto title = std::make_shared<Label>();
            title->setFont(Font::systemFont(16, FontWeight::Semibold));
            title->setTextColor(Color::white());
            title->setText(std::string(galleryWallpaperTitle(wallpapers[index])));
            badge->addSubview(title);
            page->addSubview(badge);
            pages_->addSubview(page);
            slides_.push_back({page, badge, title});
        }

        pageControl_ = std::make_shared<PageControl>();
        pageControl_->setNumberOfPages(static_cast<int>(wallpapers.size()));
        pageControl_->setCurrentPage(0);
        pageControl_->setBackgroundStyle(PageControlBackgroundStyle::Prominent);
        const std::weak_ptr<morphglass::ScrollView> weakPages = pages_;
        const std::weak_ptr<PageControl> weakControl = pageControl_;
        pageControl_->setAction([weakPages, weakControl](auto) {
            const auto pages = weakPages.lock();
            const auto control = weakControl.lock();
            if (!pages || !control) {
                return;
            }
            // A tap steps one page and the pager animates to it; scrubbing across the control (a swipe,
            // interactionState Continuous) moves the pager to each page at once, without animation.
            const bool animated = control->interactionState() != PageControlInteractionState::Continuous;
            pages->setContentOffset({control->currentPage() * pages->bounds().size.width, 0}, animated);
        });
        scroll_->addSubview(pageControl_);

        for (unsigned index = 0; index < 24; ++index) {
            auto row = std::make_shared<morphglass::View>();
            row->setBackgroundColor(Color::secondarySystemBackground());
            row->layer()->setCornerRadius(12);
            auto title = std::make_shared<Label>();
            title->setFont(Font::preferredFont(FontTextStyle::Body));
            const size_t photograph = index % galleryWallpapers.size();
            title->setText(std::string(galleryWallpaperTitle(galleryWallpapers[photograph])));
            row->addSubview(title);
            const auto image = makeGalleryPhotograph(photograph, 8);
            image->setFrame({8, 8, 66, 44});
            row->addSubview(image);
            scroll_->addSubview(row);
            rows_.push_back({row, title});
        }
        setView(scroll_);
    }

    void viewWillLayoutSubviews() override {
        const auto size = scroll_->bounds().size;
        const auto margins = scroll_->layoutMargins();
        const double width = std::max(0.0, size.width - margins.left - margins.right);
        constexpr double pagerHeight = 196;
        pages_->setFrame({margins.left, 16, width, pagerHeight});
        for (size_t index = 0; index < slides_.size(); ++index) {
            slides_[index].page->setFrame({index * width + 4, 0, std::max(0.0, width - 8), pagerHeight});
            const auto measured = slides_[index].title->sizeThatFits({std::max(0.0, width - 56), 28});
            slides_[index].badge->setFrame({16, 16, measured.width + 24, 32});
            slides_[index].title->setFrame({12, 4, measured.width + 4, 24});
        }
        pages_->setContentSize({slides_.size() * width, pagerHeight});
        const auto indicatorSize = pageControl_->sizeThatFits({width, 32});
        pageControl_->setFrame(
            {std::round(margins.left + (width - indicatorSize.width) / 2),
             16 + pagerHeight - indicatorSize.height - 10,
             indicatorSize.width,
             indicatorSize.height}
        );
        double y = 16 + pagerHeight + 20;
        for (const auto &[row, title] : rows_) {
            row->setFrame({margins.left, y, width, 60});
            title->setFrame({88, 18, std::max(0.0, width - 104), 24});
            y += 60 + 10;
        }
        scroll_->setContentSize({size.width, y + 10});
    }

    private:
    struct Slide {
        std::shared_ptr<GalleryWallpaperView> page;
        std::shared_ptr<morphglass::View> badge;
        std::shared_ptr<Label> title;
    };

    std::shared_ptr<morphglass::ScrollView> scroll_;
    std::shared_ptr<morphglass::ScrollView> pages_;
    std::shared_ptr<PageControl> pageControl_;
    std::vector<Slide> slides_;
    std::vector<std::pair<std::shared_ptr<morphglass::View>, std::shared_ptr<Label>>> rows_;
};

// An effect with its name in the middle, vibrant or not.
class TitledEffect final : public VisualEffectView {
    public:
    using VisualEffectView::VisualEffectView;

    void install(std::string title, const std::shared_ptr<VisualEffect> &vibrancy = nullptr) {
        const auto glass = std::dynamic_pointer_cast<GlassEffect>(effect());
        if (glass && glass->tintColor()) {
            label_->setTextColor(Color::white());
        }
        label_->setFont(Font::systemFont(15, FontWeight::Semibold));
        label_->setTextAlignment(TextAlignment::Center);
        label_->setText(std::move(title));
        content_ = label_;
        if (vibrancy) {
            const auto view = std::make_shared<VisualEffectView>(vibrancy);
            view->contentView()->addSubview(label_);
            content_ = view;
        }
        contentView()->addSubview(content_);
    }

    protected:
    void layoutSubviews() override {
        VisualEffectView::layoutSubviews();
        const lightmorph::Rect frame{0, 0, bounds().size.width, bounds().size.height};
        content_->setFrame(frame);
        label_->setFrame(frame);
    }

    private:
    std::shared_ptr<Label> label_ = std::make_shared<Label>();
    std::shared_ptr<morphglass::View> content_;
};

std::shared_ptr<Switch> makeSwitch(bool on, bool enabled) {
    auto control = std::make_shared<Switch>();
    control->setOn(on);
    control->setEnabled(enabled);
    return control;
}

std::shared_ptr<Switch> makeCheckbox(std::string title, bool on) {
    auto box = std::make_shared<Switch>();
    box->setPreferredStyle(SwitchStyle::Checkbox);
    box->setTitle(std::move(title));
    box->setOn(on);
    return box;
}

// One box for all, mixed while they are not alike.
Pane checkboxes() {
    const auto all = makeCheckbox("All notifications", false);
    const std::vector boxes{makeCheckbox("Sounds", true), makeCheckbox("Badges", false)};
    // The boxes keep this: it cannot keep them.
    const auto update = [all = std::weak_ptr(all),
                         weak =
                             std::vector<std::weak_ptr<Switch>>(boxes.begin(), boxes.end())](bool animated) {
        const auto on = std::ranges::count_if(weak, [](const auto &box) {
            const auto view = box.lock();
            return view && view->isOn();
        });
        if (const auto view = all.lock()) {
            view->setOn(on != 0, animated);
            view->setMixed(on != 0 && on != static_cast<std::ptrdiff_t>(weak.size()), animated);
        }
    };
    all->addAction(
        [boxes](const std::shared_ptr<Control> &sender) {
            for (const auto &box : boxes) {
                box->setOn(std::static_pointer_cast<Switch>(sender)->isOn(), true);
            }
        },
        ControlEvent::ValueChanged
    );
    for (const auto &box : boxes) {
        box->addAction(
            [update](const std::shared_ptr<Control> &) { update(true); }, ControlEvent::ValueChanged
        );
    }
    update(false);
    return Pane::column("Checkbox", {{all, {180, 24}}, {boxes[0], {180, 24}}, {boxes[1], {180, 24}}});
}

std::shared_ptr<ViewController> switchPage() {
    return makeGalleryStage(
        {Pane::grid(
             "Switch",
             {makeSwitch(true, true),
              makeSwitch(false, true),
              makeSwitch(true, false),
              makeSwitch(false, false)},
             2,
             {63, 28}
         ),
         checkboxes()}
    );
}

std::shared_ptr<SegmentedControl>
makeSegmentedControl(std::vector<Segment> segments, std::optional<size_t> selected) {
    auto control = std::make_shared<SegmentedControl>();
    control->setSegments(std::move(segments));
    if (selected) {
        control->setSelectedSegmentIndex(*selected);
    }
    return control;
}

std::shared_ptr<ViewController> segmentedControlPage() {
    const auto symbol = [](const char *name) { return Image::systemNamed(name); };
    auto momentary = makeSegmentedControl({{"Undo"}, {"Redo"}, {"Disabled", nullptr, false}}, std::nullopt);
    momentary->setMomentary(true);
    constexpr lightmorph::Size size{320, 36};
    return makeGalleryStage({Pane::column(
        {},
        {{makeSegmentedControl({{"Day"}, {"Week"}, {"Month"}}, 0), size},
         {makeSegmentedControl(
              {{"Home", symbol("house.fill")},
               {"Search", symbol("magnifyingglass")},
               {"Account", symbol("person.crop.circle")}},
              1
          ),
          size},
         {momentary, size}}
    )});
}

std::shared_ptr<VisualEffectView>
makeGlass(std::shared_ptr<VisualEffect> effect, std::string title, double radius) {
    auto view = std::make_shared<TitledEffect>(std::move(effect));
    view->install(std::move(title));
    view->setContinuousCornerRadius(radius);
    return view;
}

std::shared_ptr<ViewController> liquidLensPage() {
    auto pane = Pane::column(
        {},
        {{makeGlass(GlassEffect::effectWithStyle(GlassEffectStyle::Regular), "Liquid Glass", 28), {220, 56}},
         {makeSwitch(true, true), {63, 28}}}
    );
    pane.photograph = GalleryWallpaper::Sea;
    return makeGalleryStage({std::move(pane)});
}

// Its photograph fills it.
class FlexControl final : public Control {
    protected:
    void layoutSubviews() override {
        Control::layoutSubviews();
        subviews().front()->setFrame({0, 0, bounds().size.width, bounds().size.height});
    }
};

std::shared_ptr<Control> makeFlexControl(size_t photograph, double cornerRadius) {
    auto control = std::make_shared<FlexControl>();
    control->layer()->setCornerRadius(cornerRadius);
    control->setClipsToBounds(true);
    control->addInteraction(std::make_shared<FlexInteraction>());
    const auto image = makeGalleryPhotograph(photograph, 0);
    image->setUserInteractionEnabled(false);
    control->addSubview(image);
    return control;
}

std::shared_ptr<ViewController> flexPage() {
    auto pane = Pane::column(
        {},
        {{makeFlexControl(0, 20), {90, 70}},
         {makeFlexControl(1, 20), {400, 60}},
         {makeFlexControl(2, 24), {400, 160}}}
    );
    pane.caption = makeStageCaption("Press and drag");
    return makeGalleryStage({std::move(pane)});
}

std::shared_ptr<morphglass::View> makeWallpaperImageSample(lightmorph::ContentGravity gravity) {
    auto image = std::make_shared<GalleryWallpaperView>(GalleryWallpaper::Sky);
    image->setContentGravity(gravity);
    image->setBackgroundColor(Color::tertiarySystemFill());
    image->layer()->setCornerRadius(12);
    image->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
    image->setClipsToBounds(true);
    return image;
}

std::shared_ptr<morphglass::View> makeSymbolSample(const char *symbolName, Color tint) {
    auto image = std::make_shared<ImageView>(
        Image::systemNamed(symbolName, ImageSymbolConfiguration::withPointSize(38, ImageSymbolWeight::Medium))
    );
    image->setTintColor(tint);
    image->setContentGravity(lightmorph::ContentGravity::ResizeAspect);
    image->setBackgroundColor(Color::tertiarySystemFill());
    image->layer()->setCornerRadius(12);
    image->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
    return image;
}

std::shared_ptr<ViewController> imageViewPage() {
    const auto photograph = [](std::string title, lightmorph::ContentGravity gravity) {
        return Pane{
            .title = std::move(title),
            .content = makeWallpaperImageSample(gravity),
            .size = lightmorph::Size{360, 220}
        };
    };
    return makeGalleryStage(
        {photograph("Fill", lightmorph::ContentGravity::ResizeAspectFill),
         photograph("Fit", lightmorph::ContentGravity::ResizeAspect),
         photograph("Stretch", lightmorph::ContentGravity::Resize),
         Pane::grid(
             "Symbols",
             {makeSymbolSample("photo", Color::systemBlue()),
              makeSymbolSample("sparkles", Color::systemPurple()),
              makeSymbolSample("heart.fill", Color::systemPink())},
             3,
             {100, 100}
         )}
    );
}

std::shared_ptr<morphglass::View> makeClippingView(bool clips) {
    auto view = std::make_shared<morphglass::View>();
    view->setBackgroundColor(Color::tertiarySystemFill());
    view->layer()->setCornerRadius(16);
    view->setClipsToBounds(clips);
    const auto child = makeGalleryPhotograph(3, 0);
    child->setFrame({-28, 60, 100, 100});
    view->addSubview(child);
    return view;
}

std::shared_ptr<ViewController> viewPage() {
    return makeGalleryStage(
        {Pane::grid(
             "Corners",
             {makeGalleryPhotograph(0, 0), makeGalleryPhotograph(1, 20), makeGalleryPhotograph(2, 50)},
             3,
             {100, 100}
         ),
         Pane::grid("Clipping", {makeClippingView(false), makeClippingView(true)}, 2, {130, 130})}
    );
}

TextAttributes attributes(Font font, Color color) {
    TextAttributes result;
    result.font = std::move(font);
    result.foregroundColor = std::move(color);
    return result;
}

std::shared_ptr<ViewController> textPage() {
    const auto body = Font::preferredFont(FontTextStyle::Body);
    const auto label = [](FontTextStyle style, size_t lines = 0) {
        auto view = std::make_shared<Label>();
        view->setFont(Font::preferredFont(style));
        view->setAdjustsFontForContentSizeCategory(true);
        view->setNumberOfLines(lines);
        view->setTextAlignment(TextAlignment::Center);
        return view;
    };
    auto languages = label(FontTextStyle::Title2);
    languages->setText(
        "Hello 世界 · 日本語\nمرحبا بالعالم\nשלום עולם\n👩‍💻 🌍 "
        "👨‍👩‍👧‍👦"
    );
    AttributedString runs("One layout. ");
    runs.append("Bold blue.\n", attributes(body.withWeight(FontWeight::Bold), Color::systemBlue()));
    runs.append("Mixed sizes.", attributes(Font::preferredFont(FontTextStyle::Title1), Color::label()));
    auto styled = label(FontTextStyle::Body);
    styled->setAttributedText(runs);
    auto wrapping = label(FontTextStyle::Body);
    wrapping->setText("Text wraps at the width that it has, and breaks its lines between words.");
    auto truncated = label(FontTextStyle::Body, 1);
    truncated->setText("A single line ends with an ellipsis when it runs out of room.");
    constexpr double width = 300;
    return makeGalleryStage(
        {Pane::column("Languages", {{languages, {340, 220}}}),
         Pane::column("Styles", {{styled, {width, 90}}}),
         Pane::column("Lines", {{wrapping, {width, 70}}, {truncated, {width, 28}}})}
    );
}

std::shared_ptr<ViewController> sliderPage() {
    auto plain = std::make_shared<Slider>();
    plain->setValue(0.5f);
    auto volume = std::make_shared<Slider>();
    volume->setValue(0.65f);
    volume->setMinimumTrackTintColor(Color::systemOrange());
    volume->setMinimumValueImage(Image::systemNamed("speaker.fill"));
    volume->setMaximumValueImage(Image::systemNamed("speaker.wave.3.fill"));
    auto thumbless = std::make_shared<Slider>();
    thumbless->setSliderStyle(SliderStyle::Thumbless);
    thumbless->setThumblessTrack(7, 2);
    thumbless->setValue(0.3f);
    constexpr lightmorph::Size size{300, 34};
    return makeGalleryStage({Pane::column({}, {{plain, size}, {volume, size}, {thumbless, size}})});
}

std::shared_ptr<ViewController> visualEffectPage() {
    const auto glass = [](std::string title, GlassEffectStyle style, std::optional<Color> tint = {}) {
        const auto effect = GlassEffect::effectWithStyle(style);
        effect->setInteractive(true);
        effect->setTintColor(std::move(tint));
        return makeGlass(effect, std::move(title), 28);
    };
    const auto material = [](std::string title, BlurEffectStyle style) {
        return makeGlass(BlurEffect::effectWithStyle(style), std::move(title), 28);
    };
    constexpr lightmorph::Size size{160, 100};
    auto glasses = Pane::grid(
        "Glass",
        {glass("Regular", GlassEffectStyle::Regular),
         glass("Clear", GlassEffectStyle::Clear),
         glass("Tinted", GlassEffectStyle::Regular, Color::systemBlue()),
         glass("Clear Tinted", GlassEffectStyle::Clear, Color::systemPink())},
        2,
        size
    );
    glasses.photograph = GalleryWallpaper::Sky;
    auto materials = Pane::grid(
        "Materials",
        {material("Ultra Thin", BlurEffectStyle::SystemUltraThinMaterial),
         material("Thin", BlurEffectStyle::SystemThinMaterial),
         material("Regular", BlurEffectStyle::SystemMaterial),
         material("Thick", BlurEffectStyle::SystemThickMaterial)},
        2,
        size
    );
    materials.photograph = GalleryWallpaper::Coast;
    // The text of each lets more of what is behind through than the last.
    const auto blur = BlurEffect::effectWithStyle(BlurEffectStyle::SystemMaterial);
    std::vector<std::shared_ptr<morphglass::View>> labels;
    for (const auto &[title, style] :
         {std::pair("Label", VibrancyEffectStyle::Label),
          std::pair("Secondary", VibrancyEffectStyle::SecondaryLabel),
          std::pair("Tertiary", VibrancyEffectStyle::TertiaryLabel),
          std::pair("Quaternary", VibrancyEffectStyle::QuaternaryLabel)}) {
        auto platter = std::make_shared<TitledEffect>(blur);
        platter->install(title, VibrancyEffect::effectForBlurEffect(blur, style));
        platter->setContinuousCornerRadius(28);
        labels.push_back(std::move(platter));
    }
    auto vibrancy = Pane::grid("Vibrancy", std::move(labels), 2, size);
    vibrancy.photograph = GalleryWallpaper::Sunset;
    return makeGalleryStage({std::move(glasses), std::move(materials), std::move(vibrancy)});
}

std::shared_ptr<ViewController> progressViewPage() {
    auto plain = std::make_shared<ProgressView>(ProgressViewStyle::Default);
    auto tinted = std::make_shared<ProgressView>(ProgressViewStyle::Default);
    tinted->setProgressTintColor(Color::systemGreen());
    tinted->setTrackTintColor(Color::systemGreen().withAlphaComponent(0.2f));
    plain->setProgress(0.65f);
    tinted->setProgress(0.65f);
    const auto advance = [plain, tinted](const auto &) {
        const float next = plain->progress() >= 1 ? 0 : std::min(1.0f, plain->progress() + 0.25f);
        plain->setProgress(next, true);
        tinted->setProgress(next, true);
    };
    const lightmorph::Size size{300, plain->sizeThatFits({300, 20}).height};
    return makeGalleryStage({Pane::column(
        {}, {{plain, size}, {tinted, size}, {makeStageButton("Advance", advance), galleryStageButtonSize}}
    )});
}

std::shared_ptr<ViewController> activityIndicatorPage() {
    const auto spinner = [](ActivityIndicatorViewStyle style, std::optional<Color> color = {}) {
        auto view = std::make_shared<ActivityIndicatorView>(style);
        if (color) {
            view->setColor(*color);
        }
        view->startAnimating();
        return view;
    };
    return makeGalleryStage({Pane::grid(
        {},
        {spinner(ActivityIndicatorViewStyle::Medium),
         spinner(ActivityIndicatorViewStyle::Large),
         spinner(ActivityIndicatorViewStyle::Large, Color::systemBlue())},
        3,
        {60, 60}
    )});
}

// A keyboard of an application's own.
class DiceKeyboard final : public View {
    public:
    static std::shared_ptr<DiceKeyboard> create(const std::weak_ptr<morphglass::TextField> &field) {
        auto keyboard = std::make_shared<DiceKeyboard>();
        for (const char *face : {"⚀", "⚁", "⚂", "⚃", "⚄", "⚅"}) {
            auto key = std::make_shared<Button>(ButtonType::System);
            ButtonConfiguration configuration;
            configuration.style = ButtonConfiguration::Style::Gray;
            configuration.title = face;
            configuration.fontSize = 28;
            key->setConfiguration(configuration);
            key->addAction(
                [field, face](const auto &) {
                    if (const auto target = field.lock()) {
                        target->insertText(face);
                    }
                },
                ControlEvent::TouchUpInside
            );
            keyboard->addSubview(key);
            keyboard->keys_.push_back(std::move(key));
        }
        return keyboard;
    }

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override {
        return {size.width, 200};
    }

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        const double width = (bounds().size.width - 4 * 16) / 3;
        for (size_t index = 0; index < keys_.size(); ++index) {
            keys_[index]->setFrame({16 + (width + 16) * (index % 3), 16.0 + 66 * (index / 3), width, 50});
        }
    }

    private:
    std::vector<std::shared_ptr<Button>> keys_;
};

std::shared_ptr<ViewController> textFieldPage() {
    const auto field = [](std::string placeholder,
                          TextFieldBorderStyle border = TextFieldBorderStyle::RoundedRect) {
        auto view = std::make_shared<morphglass::TextField>();
        view->setPlaceholder(std::move(placeholder));
        view->setBorderStyle(border);
        view->setClearButtonMode(TextFieldViewMode::WhileEditing);
        return view;
    };
    const auto none = AutocapitalizationType::None;
    auto email = field("Email");
    email->setText("ana@example.com");
    email->setClearButtonMode(TextFieldViewMode::Always);
    email->setTextInputTraits(
        {KeyboardType::EmailAddress, ReturnKeyType::Next, none, false, TextContentType::EmailAddress}
    );
    auto password = field("Password");
    password->setSecureTextEntry(true);
    password->setTextInputTraits(
        {KeyboardType::Default, ReturnKeyType::Done, none, false, TextContentType::Password}
    );

    // A field with a bar over the keyboard, and one with keys of its own.
    auto amount = field("Amount");
    amount->setTextInputTraits(
        {KeyboardType::DecimalPad, ReturnKeyType::Default, none, false, TextContentType::Unspecified}
    );
    const auto bar = std::make_shared<Toolbar>();
    bar->setItems(
        {BarButtonItem::flexibleSpace(),
         BarButtonItem::systemItem(BarButtonSystemItem::Done, [weak = std::weak_ptr(amount)] {
             if (const auto self = weak.lock()) {
                 self->resignFirstResponder();
             }
         })}
    );
    amount->setInputAccessoryView(bar);
    auto dice = field("Dice");
    dice->setInputView(DiceKeyboard::create(dice));

    constexpr lightmorph::Size size{300, 40};
    return makeGalleryStage(
        {Pane::column("Account", {{email, size}, {password, size}}),
         Pane::column(
             "Borders",
             {{field("Rounded"), size},
              {field("Line", TextFieldBorderStyle::Line), size},
              {field("Bezel", TextFieldBorderStyle::Bezel), size}}
         ),
         Pane::column("Keyboards", {{amount, size}, {dice, size}})}
    );
}

std::shared_ptr<ViewController> stepperPage() {
    auto stepper = std::make_shared<Stepper>();
    stepper->setMaximumValue(10);
    stepper->setValue(3);
    auto value = std::make_shared<Label>();
    value->setFont(Font::systemFont(56, FontWeight::Semibold));
    value->setTextAlignment(TextAlignment::Center);
    value->setText("3");
    stepper->addAction(
        [value](const std::shared_ptr<Control> &sender) {
            value->setText(std::to_string(std::lround(std::static_pointer_cast<Stepper>(sender)->value())));
        },
        ControlEvent::ValueChanged
    );
    return makeGalleryStage({Pane::column({}, {{value, {120, 64}}, {stepper, stepper->sizeThatFits({})}})});
}

class PageControlCarouselCard final : public morphglass::View, public ScrollViewDelegate {
    public:
    static std::shared_ptr<PageControlCarouselCard> create() {
        auto card = std::make_shared<PageControlCarouselCard>();
        card->setClipsToBounds(true);
        card->setCornerConfiguration(CornerConfiguration::corners(24));
        card->scroll_ = std::make_shared<morphglass::ScrollView>();
        card->scroll_->setPagingEnabled(true);
        card->scroll_->setShowsHorizontalScrollIndicator(false);
        card->scroll_->setDelegate(std::dynamic_pointer_cast<ScrollViewDelegate>(card));
        card->addSubview(card->scroll_);

        constexpr std::array<GalleryWallpaper, 4> wallpapers = {
            GalleryWallpaper::Sea,
            GalleryWallpaper::Flowers,
            GalleryWallpaper::Sky,
            GalleryWallpaper::Mountains,
        };
        for (const auto wallpaper : wallpapers) {
            auto slide = std::make_shared<GalleryWallpaperView>(wallpaper);
            card->scroll_->addSubview(slide);
            card->slides_.push_back(slide);
        }

        card->pageControl_ = std::make_shared<PageControl>();
        card->pageControl_->setNumberOfPages(static_cast<int>(wallpapers.size()));
        card->pageControl_->setCurrentPage(0);
        card->pageControl_->setBackgroundStyle(PageControlBackgroundStyle::Prominent);
        const std::weak_ptr<morphglass::ScrollView> weakScroll = card->scroll_;
        const std::weak_ptr<PageControl> weakControl = card->pageControl_;
        card->pageControl_->setAction([weakScroll, weakControl](auto) {
            const auto scroll = weakScroll.lock();
            const auto control = weakControl.lock();
            if (!scroll || !control) {
                return;
            }
            // A tap steps one page and the pager animates to it; scrubbing across the control (a swipe,
            // interactionState Continuous) moves the pager to each page at once, without animation.
            const bool animated = control->interactionState() != PageControlInteractionState::Continuous;
            scroll->setContentOffset({control->currentPage() * scroll->bounds().size.width, 0}, animated);
        });
        card->addSubview(card->pageControl_);
        return card;
    }

    void scrollViewDidScroll(morphglass::ScrollView &scrollView) override {
        if (scrollView.bounds().size.width <= 0) {
            return;
        }
        const int index =
            static_cast<int>(std::round(scrollView.contentOffset().x / scrollView.bounds().size.width));
        pageControl_->setCurrentPage(std::clamp(index, 0, static_cast<int>(slides_.size()) - 1));
    }

    protected:
    void layoutSubviews() override {
        morphglass::View::layoutSubviews();
        const auto size = bounds().size;
        scroll_->setFrame({0, 0, size.width, size.height});
        for (size_t index = 0; index < slides_.size(); ++index) {
            slides_[index]->setFrame({index * size.width, 0, size.width, size.height});
        }
        scroll_->setContentSize({slides_.size() * size.width, size.height});
        const auto fitting = pageControl_->sizeThatFits({size.width, 32});
        pageControl_->setFrame(
            {std::round((size.width - fitting.width) / 2),
             size.height - fitting.height - 12,
             fitting.width,
             fitting.height}
        );
    }

    private:
    std::shared_ptr<morphglass::ScrollView> scroll_;
    std::shared_ptr<PageControl> pageControl_;
    std::vector<std::shared_ptr<morphglass::View>> slides_;
};

std::shared_ptr<ViewController> pageControlPage() {
    const auto dots = [](int pages, PageControlBackgroundStyle style) {
        auto control = std::make_shared<PageControl>();
        control->setNumberOfPages(pages);
        control->setCurrentPage(1);
        control->setBackgroundStyle(style);
        return control;
    };
    const auto tinted = dots(5, PageControlBackgroundStyle::Minimal);
    tinted->setPageIndicatorTintColor(Color::systemGray3());
    tinted->setCurrentPageIndicatorTintColor(Color::systemBlue());
    constexpr lightmorph::Size size{300, 32};
    return makeGalleryStage(
        {{.title = "Pages", .content = PageControlCarouselCard::create(), .size = lightmorph::Size{420, 280}},
         Pane::column(
             "Dots",
             {{dots(6, PageControlBackgroundStyle::Prominent), size},
              {tinted, size},
              {dots(12, PageControlBackgroundStyle::Prominent), size}}
         )}
    );
}

std::shared_ptr<ViewController> alertPage() {
    auto result = makeStageCaption({});
    std::vector<std::shared_ptr<morphglass::View>> buttons;
    for (const auto &sample : alertDemoSamples()) {
        if (!sample.isOnPage) {
            continue;
        }
        buttons.push_back(makeStageButton(sample.name, [result, &sample](const auto &source) {
            presentDemoAlert(source->viewControllerForAncestor(), sample, [result](const std::string &title) {
                result->setText("Chose “" + title + "”");
            });
        }));
    }
    auto pane = Pane::grid({}, std::move(buttons), 1, {200, 40});
    pane.caption = result;
    return makeGalleryStage({std::move(pane)});
}

// A song, and the button that chooses where it plays.
class NowPlayingPlatter final : public VisualEffectView {
    public:
    using VisualEffectView::VisualEffectView;

    void install(const RoutePickerDemoSample &sample) {
        setContinuousCornerRadius(22);
        const auto label = [this](std::string text, Font font, Color color) {
            auto view = std::make_shared<Label>();
            view->setFont(std::move(font));
            view->setTextColor(std::move(color));
            view->setText(std::move(text));
            contentView()->addSubview(view);
            return view;
        };
        const auto picker = makeDemoRoutePicker(sample, [](const AudioRoute &) {});
        song_ = label(sample.song, Font::systemFont(17, FontWeight::Semibold), Color::label());
        artist_ = label(std::string(routePickerDemoArtist()), Font::systemFont(13), Color::secondaryLabel());
        button_ = std::make_shared<Button>(ButtonType::System);
        button_->setImage(routePickerDemoSymbol());
        button_->addAction(
            [picker, &sample](const std::shared_ptr<Control> &source) {
                presentDemoRoutePicker(source->viewControllerForAncestor(), sample, picker, source);
            },
            ControlEvent::TouchUpInside
        );
        contentView()->addSubview(button_);
    }

    protected:
    void layoutSubviews() override {
        VisualEffectView::layoutSubviews();
        const double width = bounds().size.width;
        const double textWidth = std::max(0.0, width - 18 - 68);
        song_->setFrame({18, 16, textWidth, 24});
        artist_->setFrame({18, 41, textWidth, 18});
        // The icon, half as wide as the button, ends as far from the edge as the text begins.
        button_->setFrame({width - 51, 16, 44, 44});
    }

    private:
    std::shared_ptr<Label> song_;
    std::shared_ptr<Label> artist_;
    std::shared_ptr<Button> button_;
};

std::shared_ptr<ViewController> routePickerPage() {
    const auto platter =
        std::make_shared<NowPlayingPlatter>(GlassEffect::effectWithStyle(GlassEffectStyle::Regular));
    platter->install(routePickerDemoSamples().front());
    return makeGalleryStage(
        {{.content = platter, .size = lightmorph::Size{340, 76}, .photograph = GalleryWallpaper::Waves}}
    );
}

std::shared_ptr<ViewController> textViewPage() {
    const auto editor = makeTextViewDemo();
    editor->setBackgroundColor(Color::secondarySystemGroupedBackground());
    editor->setCornerConfiguration(CornerConfiguration::corners(24));
    editor->setClipsToBounds(true);
    return makeGalleryStage({{.content = editor, .size = lightmorph::Size{360, 260}}});
}

std::shared_ptr<ViewController> titled(std::string title, std::shared_ptr<ViewController> page) {
    page->setTitle(std::move(title));
    page->navigationItem()->setLargeTitleDisplayMode(LargeTitleDisplayMode::Never);
    return page;
}
} // namespace

std::shared_ptr<ViewController> makeGalleryPage(size_t component) {
    std::string title(galleryComponentName(component));
    switch (static_cast<Component>(component)) {
        case Component::TabBar:
            return std::make_shared<ViewPage>(std::move(title), [] { return TabBarDemoScene::create(); });
        case Component::SegmentedControl:
            return titled(std::move(title), segmentedControlPage());
        case Component::Switch:
            return titled(std::move(title), switchPage());
        case Component::LiquidLens:
            return titled(std::move(title), liquidLensPage());
        case Component::ControlAndFlex:
            return titled(std::move(title), flexPage());
        case Component::ImageView:
            return titled(std::move(title), imageViewPage());
        case Component::View:
            return titled(std::move(title), viewPage());
        case Component::Button:
            return titled(std::move(title), makeButtonDemo());
        case Component::Text:
            return titled(std::move(title), textPage());
        case Component::ScrollView:
            return std::make_shared<ScrollViewPage>(std::move(title));
        case Component::Navigation: {
            auto page = makeNavigationDemoPage(std::move(title));
            page->navigationItem()->setLargeTitleDisplayMode(LargeTitleDisplayMode::Never);
            return page;
        }
        case Component::CollectionView:
            return std::make_shared<ViewPage>(std::move(title), [] { return makeCollectionViewDemo(); });
        case Component::Alert:
            return titled(std::move(title), alertPage());
        case Component::Slider:
            return titled(std::move(title), sliderPage());
        case Component::VisualEffect:
            return titled(std::move(title), visualEffectPage());
        case Component::ProgressView:
            return titled(std::move(title), progressViewPage());
        case Component::ActivityIndicator:
            return titled(std::move(title), activityIndicatorPage());
        case Component::Stepper:
            return titled(std::move(title), stepperPage());
        case Component::PageControl:
            return titled(std::move(title), pageControlPage());
        case Component::PickerView:
            return titled(std::move(title), makePickerViewDemo());
        case Component::Pointer:
            return titled(std::move(title), makePointerDemo());
        case Component::ContextMenu:
            return titled(std::move(title), makeContextMenuDemo());
        case Component::RoutePicker:
            return titled(std::move(title), routePickerPage());
        case Component::TextField:
            return titled(std::move(title), textFieldPage());
        case Component::StackView:
            return titled(std::move(title), makeStackViewDemo());
        case Component::PageViewController:
            return titled(std::move(title), makePageViewControllerDemo());
        case Component::TabBarController:
            return titled(std::move(title), makeTabBarControllerDemo());
        case Component::RefreshControl:
            return makeRefreshControlDemo(std::move(title));
        case Component::CalendarView:
            return titled(std::move(title), makeCalendarViewDemo());
        case Component::Toolbar:
            return titled(std::move(title), makeToolbarDemo());
        case Component::DatePicker:
            return titled(std::move(title), makeDatePickerDemo());
        case Component::ContentUnavailable:
            return titled(std::move(title), makeContentUnavailableDemoController());
        case Component::Popover:
            return titled(std::move(title), makePopoverDemoController());
        case Component::TextView:
            return titled(std::move(title), textViewPage());
        case Component::SearchBar:
            return titled(
                std::move(title), makeGalleryStage({Pane::column({}, {{makeSearchBarDemo(), {360, 296}}})})
            );
        case Component::TableView:
            return titled(std::move(title), makeTableViewDemoController());
        case Component::ColorWell:
            return titled(std::move(title), makeColorWellDemo());
        case Component::Gauge:
            return titled(std::move(title), makeGaugeDemo());
        case Component::DisclosureGroup:
            return titled(std::move(title), makeDisclosureGroupDemo());
        case Component::ControlTile:
            return titled(std::move(title), makeControlTileDemo());
        case Component::Dock:
            return titled(std::move(title), makeDockDemo());
        case Component::Widgets:
            return titled(std::move(title), makeWidgetDemo());
        case Component::PosterView:
            return titled(std::move(title), makePosterViewDemo());
        case Component::FaceScan:
            return titled(std::move(title), makeFaceScanDemo());
        case Component::ControlGroup:
            return titled(std::move(title), makeControlGroupDemo());
        case Component::SearchController:
            return titled(std::move(title), makeSearchControllerDemo());
        case Component::GridView:
            return titled("Grid", makeGridViewDemo());
        case Component::AsyncImageView:
            return titled("Async Image", makeAsyncImageViewDemo());
        case Component::MeshGradientView:
            return titled("Mesh Gradient", makeMeshGradientViewDemo());
        case Component::Form:
            return titled("Form", makeFormDemo());
        case Component::Outline:
            return titled("Outline", makeOutlineDemo());
        case Component::Interactions:
            return titled("Edit Menu & Tool Tips", makeInteractionsDemo());
        case Component::Table:
            return titled("Table & Inspector", makeTableDemo());
        case Component::Document:
            return titled("Document", makeDocumentDemo());
        case Component::DragAndDrop:
            return titled("Drag & Drop", makeDragAndDropDemo());
        case Component::Shapes:
            return titled("Shapes & Gradients", makeShapesDemo());
        case Component::SymbolEffects:
            return titled("Symbol Effects", makeSymbolEffectsDemo());
        case Component::ContentTransitions:
            return titled("Text Transitions", makeContentTransitionsDemo());
        case Component::Animators:
            return titled("Animators", makeAnimatorsDemo());
        case Component::Canvas:
            return titled("Canvas & Timeline", makeCanvasDemo());
        case Component::ScrollTransitions:
            return titled("Scroll Transitions", makeScrollTransitionsDemo());
        case Component::ZoomTransition:
            return titled(std::move(title), makeZoomTransitionDemoController());
        case Component::Zooming:
            return titled(std::move(title), makeZoomingDemo());
        case Component::Tips:
            return titled(std::move(title), makeTipsDemo());
        case Component::SplitView:
            return titled(std::move(title), makeSplitViewDemo());
        case Component::MatchedGeometry:
            return titled(std::move(title), makeMatchedGeometryDemo());
        case Component::ListDragAndDrop:
            return titled(std::move(title), makeListDragAndDropDemo());
        case Component::ScrollEdges:
            return titled(std::move(title), makeScrollEdgesDemoController());
        case Component::BackgroundExtension:
            return titled(std::move(title), makeBackgroundExtensionDemoController());
        case Component::Corners:
            return titled(std::move(title), makeCornersDemo());
        case Component::SplitViewController:
            return titled(std::move(title), makeSplitViewControllerDemo());
        case Component::GlassTransitions:
            return titled(std::move(title), makeGlassTransitionsDemo());
        case Component::TextLoupe:
            return titled(std::move(title), makeTextLoupeDemo());
        case Component::FontPicker:
            return titled(std::move(title), makeFontPickerDemo());
        case Component::Sheet:
            return titled(std::move(title), makeSheetDemo());
        case Component::TextFormatting:
            return titled(std::move(title), makeTextFormattingDemo());
        case Component::Player:
            return titled(std::move(title), makePlayerDemo());
        case Component::NowPlaying:
            return titled(std::move(title), makeNowPlayingDemo());
        case Component::DeviceCard:
            return titled(std::move(title), makeDeviceCardDemo());
        case Component::Welcome:
            return titled(std::move(title), makeWelcomeDemo());
        case Component::Charts:
            return titled(std::move(title), makeChartsDemo());
        case Component::FilePicker:
            return titled(std::move(title), makeFilePickerDemo());
        case Component::Count:
            break;
    }
    return nullptr;
}
