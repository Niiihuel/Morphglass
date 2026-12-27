//
//  Created by ktiays on 2026/9/25.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "KitGallery/Darwin/KitGalleryIOS/Gallery/GalleryPages.h"
#include "KitGallery/Darwin/KitGallery/Components/Alert/AlertDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/CollectionView/CollectionViewDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/ContextMenu/ContextMenuDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/Navigation/NavigationDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/PickerView/PickerViewDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/Pointer/PointerDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/DeviceCard/DeviceCardDemo.h"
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
#include "KitGallery/Darwin/KitGallery/Components/FontPicker/FontPickerDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/Sheet/SheetDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/TextFormatting/TextFormattingDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/GalleryScene.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Wallpaper/GalleryWallpaper.h"
#include "KitGallery/Darwin/KitGalleryIOS/Gallery/GalleryListPage.h"
#include "Morphglass/Interactions/FlexInteraction/FlexInteraction.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Views/ActivityIndicatorView/ActivityIndicatorView.h"
#include "Morphglass/Views/BarButtonItem/BarButtonItem.h"
#include "Morphglass/Views/Button/Button.h"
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
#include <cstdio>

using namespace morphglass;

namespace {
using Component = GalleryComponent;

// Places a view at a size inside a row: at its fitting size, centered, unless a size is given.
class AlignedSample final : public morphglass::View {
    public:
    static std::shared_ptr<AlignedSample>
    create(std::shared_ptr<morphglass::View> content, std::optional<lightmorph::Size> size, bool centered) {
        auto sample = std::make_shared<AlignedSample>();
        sample->content_ = std::move(content);
        sample->size_ = size;
        sample->centered_ = centered;
        sample->addSubview(sample->content_);
        return sample;
    }

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override {
        return {size.width, contentSize(size.width).height};
    }

    protected:
    void layoutSubviews() override {
        morphglass::View::layoutSubviews();
        const auto bounds = this->bounds().size;
        const auto size = contentSize(bounds.width);
        const double x = centered_ ? (bounds.width - size.width) / 2 : 0;
        content_->setFrame(
            {std::round(x), std::round((bounds.height - size.height) / 2), size.width, size.height}
        );
    }

    private:
    lightmorph::Size contentSize(double width) const {
        auto size = size_.value_or(content_->sizeThatFits({width, std::numeric_limits<double>::infinity()}));
        size.width = std::min(size.width, std::max(0.0, width));
        return size;
    }

    std::shared_ptr<morphglass::View> content_;
    std::optional<lightmorph::Size> size_;
    bool centered_ = true;
};

// A text field as tall as its row, so a click anywhere in the row reaches it.
class RowField final : public morphglass::View {
    public:
    static GalleryRow row(std::shared_ptr<morphglass::TextField> field, double height = 44) {
        auto view = std::make_shared<RowField>();
        view->setPreservesSuperviewLayoutMargins(true);
        view->field_ = std::move(field);
        view->addSubview(view->field_);
        return GalleryRow::card(std::move(view), height);
    }

    protected:
    void layoutSubviews() override {
        morphglass::View::layoutSubviews();
        const auto size = bounds().size;
        const auto margins = layoutMargins();
        field_->setFrame({margins.left, 0, size.width - margins.left - margins.right, size.height});
    }

    private:
    std::shared_ptr<morphglass::TextField> field_;
};

// Views side by side at equal widths.
class HorizontalSample final : public morphglass::View {
    public:
    static std::shared_ptr<HorizontalSample> create(std::vector<std::shared_ptr<morphglass::View>> views) {
        auto sample = std::make_shared<HorizontalSample>();
        sample->views_ = std::move(views);
        for (const auto &view : sample->views_) {
            sample->addSubview(view);
        }
        return sample;
    }

    protected:
    void layoutSubviews() override {
        morphglass::View::layoutSubviews();
        const auto size = bounds().size;
        constexpr double spacing = 16;
        const double count = double(views_.size());
        const double width = std::max(0.0, (size.width - spacing * (count - 1)) / count);
        for (size_t index = 0; index < views_.size(); ++index) {
            views_[index]->setFrame({index * (width + spacing), 0, width, size.height});
        }
    }

    private:
    std::vector<std::shared_ptr<morphglass::View>> views_;
};

// A right-aligned readout label with a stable accessory slot width.
class ValueReadoutLabel final : public Label {
    public:
    explicit ValueReadoutLabel(double width = 64) : width_(width) {}

    static std::shared_ptr<ValueReadoutLabel> create(std::string initialText, double width = 64) {
        auto label = std::make_shared<ValueReadoutLabel>(width);
        label->setFont(Font::systemFont(15, FontWeight::Regular));
        label->setTextColor(Color::secondaryLabel());
        label->setTextAlignment(TextAlignment::Right);
        label->setText(std::move(initialText));
        return label;
    }

    lightmorph::Size sizeThatFits(lightmorph::Size) const override {
        return {width_, 22};
    }

    private:
    double width_ = 64;
};

// A label with a line along its first baseline.
class BaselineSample final : public morphglass::View {
    public:
    static std::shared_ptr<BaselineSample> create(std::shared_ptr<Label> label) {
        auto sample = std::make_shared<BaselineSample>();
        sample->label_ = std::move(label);
        sample->addSubview(sample->label_);
        sample->line_ = std::make_shared<morphglass::View>();
        sample->line_->setBackgroundColor(Color::systemBlue().withAlphaComponent(0.45f));
        sample->line_->setUserInteractionEnabled(false);
        sample->addSubview(sample->line_);
        return sample;
    }

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override {
        return label_->sizeThatFits(size);
    }

    protected:
    void layoutSubviews() override {
        morphglass::View::layoutSubviews();
        const auto size = bounds().size;
        label_->setFrame({0, 0, size.width, size.height});
        line_->setFrame({0, label_->firstBaselineOffsetFromTop(), size.width, 0.5});
    }

    private:
    std::shared_ptr<Label> label_;
    std::shared_ptr<morphglass::View> line_;
};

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

// The mouse and trackpad page: the shared pointer demo, with bar buttons in the page's own navigation bar,
// whose bar buttons take pointer effects as the demo's embedded bar's do.
class PointerPage final : public ViewController {
    public:
    explicit PointerPage(std::string title) {
        setTitle(std::move(title));
        navigationItem()->setLargeTitleDisplayMode(LargeTitleDisplayMode::Never);
    }

    protected:
    void loadView() override {
        setView(makePointerDemo());
        auto favorite = std::make_shared<BarButtonItem>();
        favorite->setImage(Image::systemNamed("star"));
        navigationItem()->setRightBarButtonItems({std::make_shared<BarButtonItem>("Done"), favorite});
    }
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

        constexpr std::array<GalleryWallpaper, 3> wallpapers = {
            GalleryWallpaper::Waves,
            GalleryWallpaper::Coast,
            GalleryWallpaper::Sunset,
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
            title->setText(
                "Page " + std::to_string(index + 1) + " · " +
                std::string(galleryWallpaperTitle(wallpapers[index]))
            );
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
            title->setText("Item " + std::to_string(index + 1));
            row->addSubview(title);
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
            title->setFrame({16, 18, std::max(0.0, width - 32), 24});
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

std::shared_ptr<morphglass::View>
aligned(std::shared_ptr<morphglass::View> view, std::optional<lightmorph::Size> size = std::nullopt) {
    return AlignedSample::create(std::move(view), size, true);
}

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
GallerySection checkboxSection() {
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
    const auto disabled = makeCheckbox("Previews", true);
    disabled->setEnabled(false);
    return {
        "Checkbox",
        {GalleryRow::sample(all),
         GalleryRow::sample(boxes[0]),
         GalleryRow::sample(boxes[1]),
         GalleryRow::sample(disabled)},
        "A switch with the checkbox style, for lists on a desktop."
    };
}

std::vector<GallerySection> switchSections() {
    return {
        {"Enabled",
         {GalleryRow::value("Off", makeSwitch(false, true)),
          GalleryRow::value("On", makeSwitch(true, true))}},
        {"Disabled",
         {GalleryRow::value("Off", makeSwitch(false, false)),
          GalleryRow::value("On", makeSwitch(true, false))}},
        checkboxSection(),
    };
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

std::vector<GallerySection> segmentedControlSections() {
    const auto symbol = [](const char *name) { return Image::systemNamed(name); };
    auto sized = makeSegmentedControl({{"Day"}, {"Work Week"}, {"Month"}}, 0);
    sized->setApportionsSegmentWidthsByContent(true);
    auto momentary = makeSegmentedControl({{"Undo"}, {"Redo"}, {"Clear"}}, std::nullopt);
    momentary->setMomentary(true);
    const auto row = [](std::shared_ptr<morphglass::View> control) {
        return GalleryRow::sample(std::move(control), 32);
    };
    return {
        {"Titles", {row(makeSegmentedControl({{"First"}, {"Second"}, {"Third"}}, 0))}},
        {"Images",
         {row(makeSegmentedControl(
             {{"Home", symbol("house.fill")},
              {"Search", symbol("magnifyingglass")},
              {"Account", symbol("person.crop.circle")}},
             1
         ))}},
        {"Sized by Content", {row(sized)}},
        {"Disabled Segment",
         {row(makeSegmentedControl({{"Available"}, {"Disabled", nullptr, false}, {"Available"}}, 0))}},
        {"Momentary", {row(momentary)}, "A momentary control does not keep its selection."},
    };
}

class LiquidLensHeroCard final : public morphglass::View {
    public:
    static std::shared_ptr<LiquidLensHeroCard> create() {
        auto card = std::make_shared<LiquidLensHeroCard>();
        card->wallpaper_ = std::make_shared<GalleryWallpaperView>(GalleryWallpaper::Coast);
        card->addSubview(card->wallpaper_);

        card->glass_ =
            std::make_shared<VisualEffectView>(GlassEffect::effectWithStyle(GlassEffectStyle::Regular));
        card->glass_->setContinuousCornerRadius(28);
        card->addSubview(card->glass_);

        card->caption_ = std::make_shared<Label>();
        card->caption_->setFont(Font::systemFont(15, FontWeight::Semibold));
        card->caption_->setTextColor(Color::label());
        card->caption_->setTextAlignment(TextAlignment::Center);
        card->caption_->setText("Liquid Glass");
        card->glass_->contentView()->addSubview(card->caption_);

        for (size_t index = 0; index < card->switches_.size(); ++index) {
            auto control = std::make_shared<Switch>();
            control->setOn(index % 2 != 0);
            control->setEnabled(index < 2);
            card->addSubview(control);
            card->switches_[index] = control;
        }
        return card;
    }

    protected:
    void layoutSubviews() override {
        morphglass::View::layoutSubviews();
        const auto size = bounds().size;
        wallpaper_->setFrame({0, 0, size.width, size.height});
        const double lensWidth = std::min(220.0, std::max(120.0, size.width - 48.0));
        glass_->setFrame({std::round((size.width - lensWidth) / 2), 34, lensWidth, 56});
        caption_->setFrame({0, 0, lensWidth, 56});
        constexpr double spacing = 18;
        const double total = switches_.size() * 63 + (switches_.size() - 1) * spacing;
        const double left = std::round((size.width - total) / 2);
        for (size_t index = 0; index < switches_.size(); ++index) {
            switches_[index]->setFrame({left + index * (63 + spacing), 132, 63, 28});
        }
    }

    private:
    std::shared_ptr<GalleryWallpaperView> wallpaper_;
    std::shared_ptr<VisualEffectView> glass_;
    std::shared_ptr<Label> caption_;
    std::array<std::shared_ptr<Switch>, 4> switches_;
};

std::vector<GallerySection> liquidLensSections() {
    return {
        {"Refraction Backdrop",
         {GalleryRow::card(LiquidLensHeroCard::create(), 204)},
         "The photograph behind the glass shows its real-time refraction and rim highlights."},
    };
}

std::shared_ptr<Control> makeFlexControl(Color color, double cornerRadius) {
    auto control = std::make_shared<Control>();
    control->setBackgroundColor(color);
    control->layer()->setCornerRadius(cornerRadius);
    control->setClipsToBounds(true);
    control->addInteraction(std::make_shared<FlexInteraction>());
    auto mark = std::make_shared<morphglass::View>();
    mark->setFrame({16, 16, 28, 6});
    mark->setBackgroundColor({1, 1, 1, 0.8});
    mark->layer()->setCornerRadius(3);
    mark->setUserInteractionEnabled(false);
    control->addSubview(mark);
    return control;
}

// A static page holding the three Flex block sizes directly, without a scroll view, so dragging a
// block in any direction deforms it without competing with scrolling.
class ControlAndFlexView final : public morphglass::View {
    public:
    static std::shared_ptr<ControlAndFlexView> create() {
        auto view = std::make_shared<ControlAndFlexView>();
        view->setBackgroundColor(Color::systemGroupedBackground());
        view->controls_ = {
            makeFlexControl({0.3, 0.42, 0.8, 1}, 20),
            makeFlexControl({0.24, 0.6, 0.57, 1}, 20),
            makeFlexControl({0.5, 0.32, 0.68, 1}, 24),
        };
        for (const auto &control : view->controls_) {
            view->addSubview(control);
        }
        view->caption_ = std::make_shared<Label>();
        view->caption_->setFont(Font::preferredFont(FontTextStyle::Footnote));
        view->caption_->setAdjustsFontForContentSizeCategory(true);
        view->caption_->setTextColor(Color::secondaryLabel());
        view->caption_->setNumberOfLines(0);
        view->caption_->setUserInteractionEnabled(false);
        view->caption_->setText(
            "Press and drag a control to see it deform, then release it to watch the spring recover."
        );
        view->addSubview(view->caption_);
        return view;
    }

    protected:
    void traitCollectionDidChange(const TraitCollection &previous) override {
        morphglass::View::traitCollectionDidChange(previous);
        if (previous.preferredContentSizeCategory != traitCollection().preferredContentSizeCategory) {
            setNeedsLayout();
        }
    }

    void layoutSubviews() override {
        morphglass::View::layoutSubviews();
        constexpr double horizontalMargin = 32;
        constexpr double maximumWidth = 440;
        constexpr std::array<double, 3> baseHeights = {70, 60, 170};
        constexpr double baseBlockSum = 70 + 60 + 170;

        const auto size = bounds().size;
        const auto safe = safeAreaInsets();
        const double safeWidth = std::max(0.0, size.width - safe.left - safe.right);
        const double safeHeight = std::max(0.0, size.height - safe.top - safe.bottom);
        const double width = std::min(maximumWidth, std::max(0.0, safeWidth - horizontalMargin * 2));
        const double left = std::round(safe.left + (safeWidth - width) / 2);
        const double captionHeight =
            std::ceil(caption_->sizeThatFits({width, std::numeric_limits<double>::infinity()}).height);

        double topPadding = 24;
        double blockGap = 20;
        double captionGap = 16;
        if (topPadding + baseBlockSum + blockGap * 2 + captionGap + captionHeight + 16 > safeHeight) {
            topPadding = 12;
            blockGap = 12;
            captionGap = 10;
        }
        const double availableForBlocks =
            std::max(0.0, safeHeight - topPadding - blockGap * 2 - captionGap - captionHeight - 12);
        const double heightScale = std::min(1.0, availableForBlocks / baseBlockSum);

        double y = safe.top + topPadding;
        const std::array<double, 3> widths = {std::min(90.0, width), width, width};
        for (size_t index = 0; index < controls_.size(); ++index) {
            const double height = std::round(baseHeights[index] * heightScale);
            controls_[index]->setFrame({left, y, widths[index], height});
            y += height + (index + 1 < controls_.size() ? blockGap : captionGap);
        }
        caption_->setFrame({left, y, width, captionHeight});
    }

    private:
    std::array<std::shared_ptr<Control>, 3> controls_;
    std::shared_ptr<Label> caption_;
};

std::shared_ptr<morphglass::View> makeWallpaperImageSample(lightmorph::ContentGravity gravity) {
    auto image = std::make_shared<GalleryWallpaperView>(GalleryWallpaper::Mountains);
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

std::vector<GallerySection> imageViewSections() {
    return {
        {"Scale to Fill",
         {GalleryRow::sample(makeWallpaperImageSample(lightmorph::ContentGravity::Resize), 140)}},
        {"Aspect Fit",
         {GalleryRow::sample(makeWallpaperImageSample(lightmorph::ContentGravity::ResizeAspect), 140)},
         "1:1 square artwork centered without cropping."},
        {"Aspect Fill",
         {GalleryRow::sample(makeWallpaperImageSample(lightmorph::ContentGravity::ResizeAspectFill), 140)}},
        {"Symbols & Tinting",
         {GalleryRow::sample(
             HorizontalSample::create({
                 makeSymbolSample("photo", Color::systemBlue()),
                 makeSymbolSample("sparkles", Color::systemPurple()),
                 makeSymbolSample("heart.fill", Color::systemPink()),
             }),
             76
         )}},
    };
}

std::shared_ptr<morphglass::View> makeRoundedView(double radius) {
    auto view = std::make_shared<morphglass::View>();
    view->setBackgroundColor(Color::systemBlue());
    view->layer()->setCornerRadius(radius);
    return view;
}

std::shared_ptr<morphglass::View> makeClippingView(bool clips) {
    auto view = std::make_shared<morphglass::View>();
    view->setBackgroundColor(Color::systemIndigo());
    view->layer()->setCornerRadius(16);
    view->setClipsToBounds(clips);
    auto child = std::make_shared<morphglass::View>();
    child->setFrame({60, 40, 80, 80});
    child->setBackgroundColor(Color::systemOrange().withAlphaComponent(0.85f));
    view->addSubview(child);
    return view;
}

std::vector<GallerySection> viewSections() {
    return {
        {"Corner Radius",
         {GalleryRow::sample(
             HorizontalSample::create(
                 std::vector<std::shared_ptr<morphglass::View>>{
                     makeRoundedView(0), makeRoundedView(14), makeRoundedView(28)
                 }
             ),
             80
         )}},
        {"Clipping",
         {GalleryRow::sample(
             HorizontalSample::create(
                 std::vector<std::shared_ptr<morphglass::View>>{
                     makeClippingView(false), makeClippingView(true)
                 }
             ),
             100
         )},
         "The view on the left lets its child extend past its bounds; the one on the right clips it."},
    };
}

std::shared_ptr<Button>
makeConfiguredButton(ButtonConfiguration::Style style, std::string title, std::string subtitle = {}) {
    auto button = std::make_shared<Button>(ButtonType::System);
    ButtonConfiguration configuration;
    configuration.style = style;
    configuration.title = std::move(title);
    configuration.cornerRadius = 10;
    if (!subtitle.empty()) {
        configuration.subtitle = std::move(subtitle);
        configuration.titlePadding = 3;
    }
    button->setConfiguration(configuration);
    return button;
}

// The glass styles over a photo, in two columns.
class GlassButtonsCard final : public View {
    public:
    void install() {
        wallpaper_ = std::make_shared<GalleryWallpaperView>(GalleryWallpaper::Coast);
        wallpaper_->setContentGravity(lightmorph::ContentGravity::ResizeAspectFill);
        wallpaper_->setClipsToBounds(true);
        addSubview(wallpaper_);
        using Style = ButtonConfiguration::Style;
        for (const auto &[style, title] : std::array<std::pair<Style, const char *>, 4>{
                 {{Style::Glass, "Glass"},
                  {Style::ProminentGlass, "Prominent"},
                  {Style::ClearGlass, "Clear"},
                  {Style::ProminentClearGlass, "Clear Prominent"}}
             }) {
            auto button = std::make_shared<Button>(ButtonType::System);
            auto configuration = ButtonConfiguration::glass(style);
            configuration.title = title;
            button->setConfiguration(configuration);
            addSubview(button);
            buttons_.push_back(std::move(button));
        }
        auto more = std::make_shared<Button>(ButtonType::System);
        auto configuration = ButtonConfiguration::glass();
        configuration.image = Image::systemNamed("ellipsis");
        more->setConfiguration(configuration);
        more->setShowsMenuAsPrimaryAction(true);
        more->setMenu(
            Menu::create(
                {Action::create("Share", Image::systemNamed("square.and.arrow.up"), {}, {}),
                 Action::create("Duplicate", Image::systemNamed("plus.square.on.square"), {}, {})}
            )
        );
        addSubview(more);
        buttons_.push_back(std::move(more));
    }

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        const auto size = bounds().size;
        wallpaper_->setFrame(bounds());
        constexpr double side = 44;
        const double width = std::clamp((size.width - 48) / 2, 0.0, 160.0);
        const double left = (size.width - width * 2 - 16) / 2;
        for (size_t index = 0; index < 4; ++index) {
            buttons_[index]->setFrame(
                {left + (width + 16) * static_cast<double>(index % 2), index < 2 ? 24.0 : 84.0, width, side}
            );
        }
        buttons_[4]->setFrame({(size.width - side) / 2, 144, side, side});
    }

    private:
    std::shared_ptr<GalleryWallpaperView> wallpaper_;
    std::vector<std::shared_ptr<Button>> buttons_;
};

std::vector<GallerySection> buttonSections() {
    auto system = std::make_shared<Button>(ButtonType::System);
    system->setTitle("System Action");
    auto custom = std::make_shared<Button>();
    custom->setTitle("Custom");
    custom->setTitle("Pressed", ControlState::Highlighted);
    custom->setTitleColor(Color::label());
    std::vector<GalleryRow> configurations;
    for (const auto &[style, title] : std::array<std::pair<ButtonConfiguration::Style, const char *>, 4>{
             {{ButtonConfiguration::Style::Plain, "Plain"},
              {ButtonConfiguration::Style::Gray, "Gray"},
              {ButtonConfiguration::Style::Tinted, "Tinted"},
              {ButtonConfiguration::Style::Filled, "Filled"}}
         }) {
        configurations.push_back(GalleryRow::sample(makeConfiguredButton(style, title, "Configuration"), 50));
    }
    auto toggle = makeConfiguredButton(ButtonConfiguration::Style::Tinted, "Select");
    toggle->setChangesSelectionAsPrimaryAction(true);
    toggle->setConfigurationUpdateHandler([](auto button) {
        auto configuration = *button->configuration();
        configuration.title = button->isSelected() ? "Selected" : "Select";
        configuration.style =
            button->isSelected() ? ButtonConfiguration::Style::Filled : ButtonConfiguration::Style::Tinted;
        button->setConfiguration(configuration);
    });
    auto disabled = makeConfiguredButton(ButtonConfiguration::Style::Filled, "Disabled");
    disabled->setEnabled(false);
    auto sort = makeConfiguredButton(ButtonConfiguration::Style::Tinted, "Sort");
    sort->setShowsMenuAsPrimaryAction(true);
    sort->setChangesSelectionAsPrimaryAction(true);
    sort->setMenu(
        Menu::create({Action::create("Name"), Action::create("Date Modified"), Action::create("Size")})
    );
    auto more = makeConfiguredButton(ButtonConfiguration::Style::Gray, "Actions");
    for (const auto &button : {sort, more}) {
        auto config = *button->configuration();
        config.image = Image::systemNamed(button == sort ? "chevron.up.chevron.down" : "chevron.down");
        config.imagePlacement = ButtonImagePlacement::Trailing;
        config.imagePadding = 8;
        button->setConfiguration(config);
    }
    auto result = std::make_shared<Label>();
    result->setText("Choose an action");
    result->setTextColor(Color::secondaryLabel());
    const auto chose = [weak = std::weak_ptr(result)](Action &action) {
        if (const auto label = weak.lock()) {
            label->setText(action.title());
        }
    };
    more->setShowsMenuAsPrimaryAction(true);
    more->setMenu(
        Menu::create(
            {Action::create("Share", chose),
             Action::create("Duplicate", chose),
             Action::create("Move", chose)}
        )
    );
    auto glass = std::make_shared<GlassButtonsCard>();
    glass->install();
    return {
        {"Glass", {GalleryRow::card(glass, 212)}, "The last one turns into its menu."},
        {"System", {GalleryRow::sample(aligned(system))}},
        {"Custom",
         {GalleryRow::sample(aligned(custom))},
         "The custom button changes its title while pressed."},
        {"Configurations", std::move(configurations)},
        {"Selection",
         {GalleryRow::sample(toggle, 44)},
         "The button toggles its selection as its primary action."},
        {"Disabled", {GalleryRow::sample(disabled, 44)}},
        {"Menus",
         {GalleryRow::sample(aligned(sort, lightmorph::Size{212, 44})),
          GalleryRow::sample(aligned(more, lightmorph::Size{160, 44})),
          GalleryRow::sample(result)},
         "The pop-up button shows the current sort order. The pull-down button performs an action."},
    };
}

TextAttributes attributes(Font font, Color color) {
    TextAttributes result;
    result.font = std::move(font);
    result.foregroundColor = std::move(color);
    return result;
}

std::shared_ptr<Label> makeBodyLabel(size_t lines = 0) {
    auto label = std::make_shared<Label>();
    label->setFont(Font::preferredFont(FontTextStyle::Body));
    label->setAdjustsFontForContentSizeCategory(true);
    label->setNumberOfLines(lines);
    return label;
}

std::vector<GallerySection> textSections() {
    const auto body = Font::preferredFont(FontTextStyle::Body);
    const auto emphasis = attributes(body.withWeight(FontWeight::Bold), Color::systemBlue());
    const auto large = attributes(Font::preferredFont(FontTextStyle::Title1), Color::label());
    auto multilingual = makeBodyLabel();
    multilingual->setText("Hello 世界 · 日本語\n👩‍💻 🌍 👨‍👩‍👧‍👦");
    AttributedString styledText("One layout. ");
    styledText.append("Bold blue.\n", emphasis);
    styledText.append("Mixed sizes.", large);
    auto styled = makeBodyLabel();
    styled->setAttributedText(styledText);
    auto bidirectional = makeBodyLabel();
    bidirectional->setText("مرحبا بالعالم\nשלום עולם · 123");
    auto wrapping = makeBodyLabel();
    wrapping->setText("Text layout wraps these words at the width of the row, breaking lines between words.");
    auto truncation = makeBodyLabel(1);
    truncation->setText("A single long line ends with an ellipsis when it runs out of space in the row.");
    AttributedString baselineText("Ag ", large);
    baselineText.append("世界 ");
    baselineText.append("baseline", emphasis);
    auto baseline = makeBodyLabel();
    baseline->setAttributedText(baselineText);
    return {
        {"Multilingual & Emoji", {GalleryRow::sample(multilingual)}},
        {"Styled Runs", {GalleryRow::sample(styled)}},
        {"Bidirectional Text", {GalleryRow::sample(bidirectional)}},
        {"Word Wrapping", {GalleryRow::sample(wrapping)}},
        {"Tail Truncation", {GalleryRow::sample(truncation)}},
        {"Typographic Baseline",
         {GalleryRow::sample(BaselineSample::create(baseline))},
         "The line marks the first baseline."},
    };
}

class SliderHeroCard final : public morphglass::View {
    public:
    static std::shared_ptr<SliderHeroCard> create() {
        auto card = std::make_shared<SliderHeroCard>();
        card->wallpaper_ = std::make_shared<GalleryWallpaperView>(GalleryWallpaper::Waves);
        card->addSubview(card->wallpaper_);

        card->scrim_ = std::make_shared<morphglass::View>();
        card->scrim_->setBackgroundColor(Color::black().withAlphaComponent(0.18f));
        card->scrim_->setUserInteractionEnabled(false);
        card->addSubview(card->scrim_);

        card->platter_ = std::make_shared<VisualEffectView>(
            BlurEffect::effectWithStyle(BlurEffectStyle::SystemThinMaterial)
        );
        card->platter_->setContinuousCornerRadius(22);
        card->addSubview(card->platter_);

        card->header_ = std::make_shared<Label>();
        card->header_->setFont(Font::systemFont(13, FontWeight::Semibold));
        card->header_->setTextColor(Color::secondaryLabel());
        card->header_->setText("DISPLAY BRIGHTNESS");
        card->platter_->contentView()->addSubview(card->header_);

        card->readout_ = std::make_shared<Label>();
        card->readout_->setFont(Font::systemFont(13, FontWeight::Semibold));
        card->readout_->setTextColor(Color::label());
        card->readout_->setTextAlignment(TextAlignment::Right);
        card->readout_->setText("72%");
        card->platter_->contentView()->addSubview(card->readout_);

        card->slider_ = std::make_shared<Slider>();
        card->slider_->setMinimumValue(0);
        card->slider_->setMaximumValue(1);
        card->slider_->setValue(0.72f);
        card->slider_->setMinimumValueImage(Image::systemNamed("sun.min"));
        card->slider_->setMaximumValueImage(Image::systemNamed("sun.max.fill"));
        const std::weak_ptr<Slider> weakSlider = card->slider_;
        const std::weak_ptr<Label> weakReadout = card->readout_;
        const std::weak_ptr<morphglass::View> weakScrim = card->scrim_;
        card->slider_->setAction([weakSlider, weakReadout, weakScrim](auto) {
            const auto slider = weakSlider.lock();
            if (!slider) {
                return;
            }
            const float value = slider->value();
            if (const auto readout = weakReadout.lock()) {
                readout->setText(std::to_string(static_cast<int>(std::round(value * 100.0f))) + "%");
            }
            if (const auto scrim = weakScrim.lock()) {
                scrim->setBackgroundColor(Color::black().withAlphaComponent(0.45f * (1.0f - value)));
            }
        });
        card->platter_->contentView()->addSubview(card->slider_);
        return card;
    }

    protected:
    void layoutSubviews() override {
        morphglass::View::layoutSubviews();
        const auto size = bounds().size;
        wallpaper_->setFrame({0, 0, size.width, size.height});
        scrim_->setFrame({0, 0, size.width, size.height});
        constexpr double inset = 20;
        const double platterWidth = std::max(120.0, size.width - inset * 2);
        platter_->setFrame({inset, size.height - 96 - 18, platterWidth, 96});
        header_->setFrame({18, 14, std::max(0.0, platterWidth - 96), 18});
        readout_->setFrame({platterWidth - 78, 14, 60, 18});
        slider_->setFrame({18, 44, std::max(40.0, platterWidth - 36), 34});
    }

    private:
    std::shared_ptr<GalleryWallpaperView> wallpaper_;
    std::shared_ptr<morphglass::View> scrim_;
    std::shared_ptr<VisualEffectView> platter_;
    std::shared_ptr<Label> header_;
    std::shared_ptr<Label> readout_;
    std::shared_ptr<Slider> slider_;
};

std::vector<GallerySection> sliderSections() {
    auto continuousReadout = ValueReadoutLabel::create("0.50");
    auto continuous = std::make_shared<Slider>();
    continuous->setValue(0.5f);
    const std::weak_ptr<Slider> weakContinuous = continuous;
    const std::weak_ptr<ValueReadoutLabel> weakContinuousReadout = continuousReadout;
    continuous->setAction([weakContinuous, weakContinuousReadout](auto) {
        const auto slider = weakContinuous.lock();
        const auto readout = weakContinuousReadout.lock();
        if (!slider || !readout) {
            return;
        }
        char buffer[16];
        std::snprintf(buffer, sizeof(buffer), "%.2f", slider->value());
        readout->setText(buffer);
    });

    auto releaseReadout = ValueReadoutLabel::create("50");
    auto discrete = std::make_shared<Slider>();
    discrete->setMinimumValue(0);
    discrete->setMaximumValue(100);
    discrete->setValue(50);
    discrete->setContinuous(false);
    const std::weak_ptr<Slider> weakDiscrete = discrete;
    const std::weak_ptr<ValueReadoutLabel> weakReleaseReadout = releaseReadout;
    discrete->setAction([weakDiscrete, weakReleaseReadout](auto) {
        const auto slider = weakDiscrete.lock();
        const auto readout = weakReleaseReadout.lock();
        if (!slider || !readout) {
            return;
        }
        readout->setText(std::to_string(static_cast<int>(std::round(slider->value()))));
    });

    auto tinted = std::make_shared<Slider>();
    tinted->setValue(0.65f);
    tinted->setMinimumTrackTintColor(Color::systemOrange());
    tinted->setMinimumValueImage(Image::systemNamed("speaker.fill"));
    tinted->setMaximumValueImage(Image::systemNamed("speaker.wave.3.fill"));

    auto disabled = std::make_shared<Slider>();
    disabled->setValue(0.4f);
    disabled->setEnabled(false);

    return {
        {"Control Center Platter", {GalleryRow::card(SliderHeroCard::create(), 188)}},
        {"Continuous",
         {GalleryRow::sample(continuous, 34), GalleryRow::value("Current Value", continuousReadout)}},
        {"Updates on Release",
         {GalleryRow::sample(discrete, 34), GalleryRow::value("Committed Value", releaseReadout)},
         "With isContinuous set to false, ValueChanged fires when the thumb is released."},
        {"Custom Tint & Value Images", {GalleryRow::sample(tinted, 34)}},
        {"Disabled", {GalleryRow::sample(disabled, 34)}},
    };
}

// Full-bleed wallpaper base with a vertical scroll view showcasing all system, light, dark, and
// classic blur materials, vibrancy styles, and glass effects with live corner radius and merge sliders.
class VisualEffectPage final : public ViewController {
    public:
    explicit VisualEffectPage(std::string title) {
        setTitle(std::move(title));
        navigationItem()->setLargeTitleDisplayMode(LargeTitleDisplayMode::Never);
    }

    protected:
    void loadView() override {
        showcase_ = VisualEffectShowcaseView::create();
        setView(showcase_);
        setContentScrollView(showcase_->scrollView(), ScreenEdge::Top | ScreenEdge::Bottom);
    }

    private:
    std::shared_ptr<VisualEffectShowcaseView> showcase_;
};

class ProgressHeroCard final : public morphglass::View {
    public:
    static std::shared_ptr<ProgressHeroCard> create() {
        auto card = std::make_shared<ProgressHeroCard>();
        card->wallpaper_ = std::make_shared<GalleryWallpaperView>(GalleryWallpaper::Sunset);
        card->addSubview(card->wallpaper_);

        card->platter_ = std::make_shared<VisualEffectView>(
            BlurEffect::effectWithStyle(BlurEffectStyle::SystemThinMaterial)
        );
        card->platter_->setContinuousCornerRadius(20);
        card->addSubview(card->platter_);

        card->title_ = std::make_shared<Label>();
        card->title_->setFont(Font::systemFont(15, FontWeight::Semibold));
        card->title_->setTextColor(Color::label());
        card->title_->setText("Transferring Assets…");
        card->platter_->contentView()->addSubview(card->title_);

        card->percentage_ = std::make_shared<Label>();
        card->percentage_->setFont(Font::systemFont(14, FontWeight::Semibold));
        card->percentage_->setTextColor(Color::secondaryLabel());
        card->percentage_->setTextAlignment(TextAlignment::Right);
        card->percentage_->setText("65%");
        card->platter_->contentView()->addSubview(card->percentage_);

        card->progress_ = std::make_shared<ProgressView>(ProgressViewStyle::Default);
        card->progress_->setProgress(0.65f);
        card->platter_->contentView()->addSubview(card->progress_);
        return card;
    }

    const std::shared_ptr<ProgressView> &progress() const {
        return progress_;
    }

    const std::shared_ptr<Label> &percentage() const {
        return percentage_;
    }

    protected:
    void layoutSubviews() override {
        morphglass::View::layoutSubviews();
        const auto size = bounds().size;
        wallpaper_->setFrame({0, 0, size.width, size.height});
        const double width = std::max(100.0, size.width - 40.0);
        platter_->setFrame({20, std::round((size.height - 82) / 2), width, 82});
        title_->setFrame({18, 18, std::max(0.0, width - 96), 20});
        percentage_->setFrame({width - 78, 18, 60, 20});
        const auto fitting = progress_->sizeThatFits({width - 36, 20});
        progress_->setFrame({18, 52, std::max(40.0, width - 36), fitting.height});
    }

    private:
    std::shared_ptr<GalleryWallpaperView> wallpaper_;
    std::shared_ptr<VisualEffectView> platter_;
    std::shared_ptr<Label> title_;
    std::shared_ptr<Label> percentage_;
    std::shared_ptr<ProgressView> progress_;
};

std::vector<GallerySection> progressViewSections() {
    auto hero = ProgressHeroCard::create();
    auto stepValue = std::make_shared<float>(0.65f);
    const std::weak_ptr<ProgressView> weakProgress = hero->progress();
    const std::weak_ptr<Label> weakPercentage = hero->percentage();

    auto defaultStyle = std::make_shared<ProgressView>(ProgressViewStyle::Default);
    defaultStyle->setProgress(0.65f);

    auto barStyle = std::make_shared<ProgressView>(ProgressViewStyle::Bar);
    barStyle->setProgress(0.45f);

    auto tinted = std::make_shared<ProgressView>(ProgressViewStyle::Default);
    tinted->setProgress(0.8f);
    tinted->setProgressTintColor(Color::systemGreen());
    tinted->setTrackTintColor(Color::systemGreen().withAlphaComponent(0.2f));

    return {
        {"Animated Progress",
         {GalleryRow::card(hero, 152),
          GalleryRow::action(
              "Advance (+25%)",
              [stepValue, weakProgress, weakPercentage] {
                  *stepValue = *stepValue >= 1.0f ? 0.25f : std::min(1.0f, *stepValue + 0.25f);
                  if (const auto progress = weakProgress.lock()) {
                      progress->setProgress(*stepValue, true);
                  }
                  if (const auto percentage = weakPercentage.lock()) {
                      percentage->setText(
                          std::to_string(static_cast<int>(std::round(*stepValue * 100.0f))) + "%"
                      );
                  }
              }
          ),
          GalleryRow::action(
              "Reset to Zero",
              [stepValue, weakProgress, weakPercentage] {
                  *stepValue = 0.0f;
                  if (const auto progress = weakProgress.lock()) {
                      progress->setProgress(0.0f, true);
                  }
                  if (const auto percentage = weakPercentage.lock()) {
                      percentage->setText("0%");
                  }
              }
          )}},
        {"Default Style", {GalleryRow::sample(aligned(defaultStyle), 20)}},
        {"Bar Style", {GalleryRow::sample(aligned(barStyle), 20)}},
        {"Custom Tint", {GalleryRow::sample(aligned(tinted), 20)}},
    };
}

class ActivityHeroCard final : public morphglass::View {
    public:
    static std::shared_ptr<ActivityHeroCard> create() {
        auto card = std::make_shared<ActivityHeroCard>();
        card->wallpaper_ = std::make_shared<GalleryWallpaperView>(GalleryWallpaper::Coast);
        card->addSubview(card->wallpaper_);

        card->platter_ = std::make_shared<VisualEffectView>(
            BlurEffect::effectWithStyle(BlurEffectStyle::SystemThinMaterial)
        );
        card->platter_->setContinuousCornerRadius(22);
        card->addSubview(card->platter_);

        card->indicator_ = std::make_shared<ActivityIndicatorView>(ActivityIndicatorViewStyle::Large);
        card->indicator_->startAnimating();
        card->platter_->contentView()->addSubview(card->indicator_);

        card->caption_ = std::make_shared<Label>();
        card->caption_->setFont(Font::systemFont(14, FontWeight::Medium));
        card->caption_->setTextColor(Color::secondaryLabel());
        card->caption_->setTextAlignment(TextAlignment::Center);
        card->caption_->setText("Preparing Workspace…");
        card->platter_->contentView()->addSubview(card->caption_);
        return card;
    }

    const std::shared_ptr<ActivityIndicatorView> &indicator() const {
        return indicator_;
    }

    protected:
    void layoutSubviews() override {
        morphglass::View::layoutSubviews();
        const auto size = bounds().size;
        wallpaper_->setFrame({0, 0, size.width, size.height});
        const double cardWidth = std::min(220.0, std::max(140.0, size.width - 48.0));
        platter_->setFrame(
            {std::round((size.width - cardWidth) / 2), std::round((size.height - 112) / 2), cardWidth, 112}
        );
        indicator_->setFrame({std::round((cardWidth - 37) / 2), 20, 37, 37});
        caption_->setFrame({12, 70, std::max(0.0, cardWidth - 24), 22});
    }

    private:
    std::shared_ptr<GalleryWallpaperView> wallpaper_;
    std::shared_ptr<VisualEffectView> platter_;
    std::shared_ptr<ActivityIndicatorView> indicator_;
    std::shared_ptr<Label> caption_;
};

std::vector<GallerySection> activityIndicatorSections() {
    auto hero = ActivityHeroCard::create();

    auto medium = std::make_shared<ActivityIndicatorView>(ActivityIndicatorViewStyle::Medium);
    medium->startAnimating();

    auto large = std::make_shared<ActivityIndicatorView>(ActivityIndicatorViewStyle::Large);
    large->startAnimating();

    auto blue = std::make_shared<ActivityIndicatorView>(ActivityIndicatorViewStyle::Large);
    blue->setColor(Color::systemBlue());
    blue->startAnimating();

    auto orange = std::make_shared<ActivityIndicatorView>(ActivityIndicatorViewStyle::Large);
    orange->setColor(Color::systemOrange());
    orange->startAnimating();

    auto controllable = std::make_shared<ActivityIndicatorView>(ActivityIndicatorViewStyle::Medium);
    controllable->setHidesWhenStopped(true);
    controllable->startAnimating();

    auto toggle = std::make_shared<Switch>();
    toggle->setOn(true);
    const std::weak_ptr<Switch> weakToggle = toggle;
    const std::weak_ptr<ActivityIndicatorView> weakControllable = controllable;
    const std::weak_ptr<ActivityIndicatorView> weakHeroIndicator = hero->indicator();
    toggle->setAction([weakToggle, weakControllable, weakHeroIndicator](auto) {
        const auto sw = weakToggle.lock();
        if (!sw) {
            return;
        }
        for (const auto &weak : {weakControllable, weakHeroIndicator}) {
            if (const auto indicator = weak.lock()) {
                if (sw->isOn()) {
                    indicator->startAnimating();
                } else {
                    indicator->stopAnimating();
                }
            }
        }
    });

    return {
        {"Material HUD", {GalleryRow::card(hero, 164)}},
        {"Styles", {GalleryRow::value("Medium (20 × 20)", medium), GalleryRow::sample(aligned(large), 48)}},
        {"Custom Colors",
         {GalleryRow::sample(HorizontalSample::create({aligned(blue), aligned(orange)}), 48)}},
        {"Playback & hidesWhenStopped",
         {GalleryRow::value("Animating", toggle), GalleryRow::value("Indicator", controllable)}},
    };
}

// The last rows show the last change in any of the page's fields.
std::vector<GallerySection> textFieldSections() {
    auto text = ValueReadoutLabel::create("None", 200);
    auto event = ValueReadoutLabel::create("None", 200);
    const auto makeField = [&](std::string placeholder, std::string initialText = {}) {
        auto field = std::make_shared<morphglass::TextField>();
        field->setPlaceholder(std::move(placeholder));
        field->setText(initialText);
        const auto report = [&](ControlEvent events, std::string name) {
            field->addAction(
                [weakField = std::weak_ptr<morphglass::TextField>(field), text, event, name](const auto &) {
                    if (const auto field = weakField.lock()) {
                        const auto value = field->text();
                        text->setText(
                            value.empty()                ? "Empty"
                            : field->isSecureTextEntry() ? "Hidden"
                                                         : value
                        );
                        event->setText(name);
                    }
                },
                events
            );
        };
        report(ControlEvent::EditingDidBegin, "Began Editing");
        report(ControlEvent::EditingChanged, "Changed");
        report(ControlEvent::EditingDidEnd, "Ended Editing");
        report(ControlEvent::EditingDidEndOnExit, "Return");
        return field;
    };

    auto name = makeField("Name");
    name->setClearButtonMode(TextFieldViewMode::WhileEditing);
    auto password = makeField("Password");
    password->setSecureTextEntry(true);

    auto rounded = makeField("Search or enter a name");
    rounded->setBorderStyle(TextFieldBorderStyle::RoundedRect);
    rounded->setClearButtonMode(TextFieldViewMode::WhileEditing);
    auto tinted = makeField("Tinted", "Always with a clear button");
    tinted->setBorderStyle(TextFieldBorderStyle::RoundedRect);
    tinted->setClearButtonMode(TextFieldViewMode::Always);
    tinted->setTintColor(Color::systemPink());

    auto lined = makeField("With a line");
    lined->setBorderStyle(TextFieldBorderStyle::Line);
    auto bezeled = makeField("With a bezel");
    bezeled->setBorderStyle(TextFieldBorderStyle::Bezel);

    auto centered = makeField("Centered", "Centered");
    centered->setTextAlignment(TextAlignment::Center);
    auto right = makeField("Right", "Right");
    right->setTextAlignment(TextAlignment::Right);
    auto large = makeField("Large", "Large and bold");
    large->setFont(Font::systemFont(28, FontWeight::Bold));

    auto longText = makeField(
        "Long text", "A line longer than its field scrolls to keep the caret in view while you move or type."
    );
    auto languages = makeField("Languages", "Zoë, 東京, مرحبا, 👩‍👩‍👧 and 🇦🇷");

    return {
        {"Account", {RowField::row(name), RowField::row(password)}, "Tab moves between the fields."},
        {"Rounded Border", {GalleryRow::sample(rounded), GalleryRow::sample(tinted)}},
        {"Other Borders", {GalleryRow::sample(lined), GalleryRow::sample(bezeled)}},
        {"Alignment & Font", {RowField::row(centered), RowField::row(right), RowField::row(large, 60)}},
        {"Text",
         {RowField::row(longText), RowField::row(languages)},
         "Double-tap a word and drag the handles, or hold to place the caret with the magnifier. "
         "A secondary click opens the edit menu."},
        {"Last Change", {GalleryRow::value("Text", text), GalleryRow::value("Event", event)}},
    };
}

std::vector<GallerySection> stepperSections() {
    auto standard = std::make_shared<Stepper>();
    standard->setMinimumValue(0);
    standard->setMaximumValue(10);
    standard->setStepValue(1);
    standard->setValue(3);
    auto standardLabel = std::make_shared<Label>();
    standardLabel->setFont(Font::systemFont(16, FontWeight::Semibold));
    standardLabel->setText("Quantity: 3");
    const std::weak_ptr<Stepper> weakStandard = standard;
    const std::weak_ptr<Label> weakStandardLabel = standardLabel;
    standard->setAction([weakStandard, weakStandardLabel](auto) {
        if (const auto stepper = weakStandard.lock()) {
            if (const auto label = weakStandardLabel.lock()) {
                label->setText("Quantity: " + std::to_string(static_cast<int>(stepper->value())));
            }
        }
    });

    auto wrapping = std::make_shared<Stepper>();
    wrapping->setMinimumValue(1);
    wrapping->setMaximumValue(5);
    wrapping->setStepValue(1);
    wrapping->setValue(5);
    wrapping->setWraps(true);
    auto wrappingLabel = std::make_shared<Label>();
    wrappingLabel->setFont(Font::systemFont(16, FontWeight::Regular));
    wrappingLabel->setText("Cycle (1–5): 5");
    const std::weak_ptr<Stepper> weakWrapping = wrapping;
    const std::weak_ptr<Label> weakWrappingLabel = wrappingLabel;
    wrapping->setAction([weakWrapping, weakWrappingLabel](auto) {
        if (const auto stepper = weakWrapping.lock()) {
            if (const auto label = weakWrappingLabel.lock()) {
                label->setText("Cycle (1–5): " + std::to_string(static_cast<int>(stepper->value())));
            }
        }
    });

    auto autorepeat = std::make_shared<Stepper>();
    autorepeat->setMinimumValue(0);
    autorepeat->setMaximumValue(500);
    autorepeat->setStepValue(5);
    autorepeat->setValue(100);
    autorepeat->setAutorepeat(true);
    auto autorepeatLabel = std::make_shared<Label>();
    autorepeatLabel->setFont(Font::systemFont(16, FontWeight::Regular));
    autorepeatLabel->setText("Step ×5: 100");
    const std::weak_ptr<Stepper> weakAutorepeat = autorepeat;
    const std::weak_ptr<Label> weakAutorepeatLabel = autorepeatLabel;
    autorepeat->setAction([weakAutorepeat, weakAutorepeatLabel](auto) {
        if (const auto stepper = weakAutorepeat.lock()) {
            if (const auto label = weakAutorepeatLabel.lock()) {
                label->setText("Step ×5: " + std::to_string(static_cast<int>(stepper->value())));
            }
        }
    });

    auto disabled = std::make_shared<Stepper>();
    disabled->setValue(2);
    disabled->setEnabled(false);

    return {
        {"Standard (0 to 10)",
         {GalleryRow::value("Quantity", standard), GalleryRow::sample(standardLabel, 24)}},
        {"Wrapping",
         {GalleryRow::value("Wraps Around", wrapping), GalleryRow::sample(wrappingLabel, 24)},
         "Incrementing past the maximum wraps back to the minimum."},
        {"Autorepeat (Hold +/-)",
         {GalleryRow::value("Hold to Accelerate", autorepeat), GalleryRow::sample(autorepeatLabel, 24)}},
        {"Disabled", {GalleryRow::value("Unavailable", disabled)}},
    };
}

class PageControlCarouselCard final : public morphglass::View, public ScrollViewDelegate {
    public:
    static std::shared_ptr<PageControlCarouselCard> create() {
        auto card = std::make_shared<PageControlCarouselCard>();
        card->scroll_ = std::make_shared<morphglass::ScrollView>();
        card->scroll_->setPagingEnabled(true);
        card->scroll_->setShowsHorizontalScrollIndicator(false);
        card->scroll_->setDelegate(std::dynamic_pointer_cast<ScrollViewDelegate>(card));
        card->addSubview(card->scroll_);

        constexpr std::array<GalleryWallpaper, 4> wallpapers = {
            GalleryWallpaper::Waves,
            GalleryWallpaper::Coast,
            GalleryWallpaper::Sunset,
            GalleryWallpaper::Mountains,
        };
        for (const auto wallpaper : wallpapers) {
            auto slide = std::make_shared<GalleryWallpaperView>(wallpaper);
            auto badge = std::make_shared<morphglass::View>();
            badge->setBackgroundColor(Color::black().withAlphaComponent(0.38f));
            badge->layer()->setCornerRadius(15);
            badge->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
            auto title = std::make_shared<Label>();
            title->setFont(Font::systemFont(15, FontWeight::Semibold));
            title->setTextColor(Color::white());
            title->setText(std::string(galleryWallpaperTitle(wallpaper)));
            badge->addSubview(title);
            slide->addSubview(badge);
            card->scroll_->addSubview(slide);
            card->slides_.push_back({slide, badge, title});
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
            slides_[index].view->setFrame({index * size.width, 0, size.width, size.height});
            const auto measured = slides_[index].title->sizeThatFits({std::max(0.0, size.width - 48), 24});
            slides_[index].badge->setFrame({16, 16, measured.width + 24, 30});
            slides_[index].title->setFrame({12, 3, measured.width + 4, 24});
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
    struct Slide {
        std::shared_ptr<GalleryWallpaperView> view;
        std::shared_ptr<morphglass::View> badge;
        std::shared_ptr<Label> title;
    };

    std::shared_ptr<morphglass::ScrollView> scroll_;
    std::shared_ptr<PageControl> pageControl_;
    std::vector<Slide> slides_;
};

std::vector<GallerySection> pageControlSections() {
    auto prominent = std::make_shared<PageControl>();
    prominent->setNumberOfPages(6);
    prominent->setCurrentPage(2);
    prominent->setBackgroundStyle(PageControlBackgroundStyle::Prominent);

    auto minimal = std::make_shared<PageControl>();
    minimal->setNumberOfPages(5);
    minimal->setCurrentPage(1);
    minimal->setBackgroundStyle(PageControlBackgroundStyle::Minimal);
    minimal->setPageIndicatorTintColor(Color::systemGray3());
    minimal->setCurrentPageIndicatorTintColor(Color::systemBlue());

    auto windowed = std::make_shared<PageControl>();
    windowed->setNumberOfPages(12);
    windowed->setCurrentPage(5);
    windowed->setBackgroundStyle(PageControlBackgroundStyle::Prominent);

    return {
        {"Wallpaper Pager",
         {GalleryRow::card(PageControlCarouselCard::create(), 220)},
         "Swipe pages, tap either side of the pill, or hold and scrub across the dots."},
        {"Prominent Platter", {GalleryRow::sample(aligned(prominent), 32)}},
        {"Minimal & Custom Tint", {GalleryRow::sample(aligned(minimal), 32)}},
        {"Windowed Dots (12 Pages)", {GalleryRow::sample(aligned(windowed), 32)}},
    };
}

std::shared_ptr<ViewController> listPage(std::string title, std::vector<GallerySection> sections) {
    return std::make_shared<GalleryListPage>(std::move(title), std::move(sections));
}

// Each row presents one of the shared alert samples from the page; the last row shows the action chosen.
std::shared_ptr<ViewController> alertPage(std::string title) {
    auto presenter = std::make_shared<std::weak_ptr<ViewController>>();
    auto result = makeBodyLabel(1);
    result->setTextColor(Color::secondaryLabel());
    result->setText("No action chosen yet.");
    const std::weak_ptr<Label> weakResult = result;
    std::vector<GallerySection> sections;
    for (const auto &sample : alertDemoSamples()) {
        if (sections.empty() || sections.back().header != sample.section) {
            sections.push_back({sample.section, {}});
        }
        sections.back().rows.push_back(GalleryRow::action(sample.name, [presenter, weakResult, &sample] {
            presentDemoAlert(presenter->lock(), sample, [weakResult](const std::string &title) {
                if (const auto result = weakResult.lock()) {
                    result->setText("Chose “" + title + "”.");
                }
            });
        }));
    }
    sections.front().footer = "Fewer than three actions sit side by side when their titles fit.";
    sections.push_back({"Last Action", {GalleryRow::sample(result)}});
    auto page = listPage(std::move(title), std::move(sections));
    *presenter = page;
    return page;
}

class RoutePickerHeroCard final : public morphglass::View {
    public:
    static std::shared_ptr<RoutePickerHeroCard> create(
        const std::string &song, std::function<void(const std::shared_ptr<morphglass::View> &source)> present
    ) {
        auto card = std::make_shared<RoutePickerHeroCard>();
        card->wallpaper_ = std::make_shared<GalleryWallpaperView>(GalleryWallpaper::Waves);
        card->addSubview(card->wallpaper_);

        card->platter_ = std::make_shared<VisualEffectView>(
            BlurEffect::effectWithStyle(BlurEffectStyle::SystemThinMaterial)
        );
        card->platter_->setContinuousCornerRadius(22);
        card->addSubview(card->platter_);

        card->song_ = std::make_shared<Label>();
        card->song_->setFont(Font::systemFont(17, FontWeight::Semibold));
        card->song_->setTextColor(Color::label());
        card->song_->setText(song);
        card->platter_->contentView()->addSubview(card->song_);

        card->artist_ = std::make_shared<Label>();
        card->artist_->setFont(Font::systemFont(13, FontWeight::Regular));
        card->artist_->setTextColor(Color::secondaryLabel());
        card->artist_->setText(std::string(routePickerDemoArtist()));
        card->platter_->contentView()->addSubview(card->artist_);

        card->button_ = std::make_shared<Button>(ButtonType::System);
        card->button_->setImage(routePickerDemoSymbol());
        const std::weak_ptr<Button> weakButton = card->button_;
        card->button_->setAction([present = std::move(present), weakButton](auto) {
            present(weakButton.lock());
        });
        card->platter_->contentView()->addSubview(card->button_);
        return card;
    }

    protected:
    void layoutSubviews() override {
        morphglass::View::layoutSubviews();
        const auto size = bounds().size;
        wallpaper_->setFrame({0, 0, size.width, size.height});
        constexpr double inset = 20;
        const double platterWidth = std::max(120.0, size.width - inset * 2);
        platter_->setFrame({inset, size.height - 76 - 18, platterWidth, 76});
        const double textWidth = std::max(0.0, platterWidth - 18 - 68);
        song_->setFrame({18, 16, textWidth, 24});
        artist_->setFrame({18, 41, textWidth, 18});
        // The icon, half as wide as the button, ends as far from the edge as the text begins.
        button_->setFrame({platterWidth - 51, 16, 44, 44});
    }

    private:
    std::shared_ptr<GalleryWallpaperView> wallpaper_;
    std::shared_ptr<VisualEffectView> platter_;
    std::shared_ptr<Label> song_;
    std::shared_ptr<Label> artist_;
    std::shared_ptr<Button> button_;
};

// The hero's button and each row present one of the shared picker samples from the page; the last rows show
// the output that changed last.
std::shared_ptr<ViewController> routePickerPage(std::string title) {
    auto presenter = std::make_shared<std::weak_ptr<ViewController>>();
    auto output = ValueReadoutLabel::create("", 180);
    auto volume = ValueReadoutLabel::create("");
    const auto show = [weakOutput = std::weak_ptr<Label>(output),
                       weakVolume = std::weak_ptr<Label>(volume)](const AudioRoute &route) {
        const auto output = weakOutput.lock();
        const auto volume = weakVolume.lock();
        if (output && volume) {
            output->setText(route.name);
            volume->setText(std::to_string(std::lround(route.volume * 100)) + "%");
        }
    };
    std::vector<GallerySection> sections;
    for (const auto &sample : routePickerDemoSamples()) {
        const auto picker = makeDemoRoutePicker(sample, show);
        if (sections.empty()) {
            show(picker->routes()[picker->selectedIndex()]);
            auto hero =
                RoutePickerHeroCard::create(sample.song, [presenter, picker, &sample](const auto &source) {
                    presentDemoRoutePicker(presenter->lock(), sample, picker, source);
                });
            sections.push_back({"Now Playing", {GalleryRow::card(std::move(hero), 164)}});
        }
        if (sections.back().header != sample.section) {
            sections.push_back({sample.section, {}});
        }
        sections.back().rows.push_back(GalleryRow::action(sample.name, [presenter, picker, &sample] {
            presentDemoRoutePicker(presenter->lock(), sample, picker);
        }));
    }
    sections.front().footer =
        "On a phone the picker opens over the button that presents it, and in a wide window in the middle.";
    sections.back().footer =
        "Drag the selected output to change its volume. In the changing list an output joins or "
        "leaves two seconds after the picker opens, also during a drag.";
    sections.push_back(
        {"Selected Output", {GalleryRow::value("Output", output), GalleryRow::value("Volume", volume)}}
    );
    auto page = listPage(std::move(title), std::move(sections));
    *presenter = page;
    return page;
}

std::vector<GallerySection> textViewSections() {
    auto editor = makeTextViewDemo();
    auto readOnly = std::make_shared<TextView>();
    readOnly->setText("Select a few words to copy them. The text stays the same, even if you press Delete.");
    readOnly->setEditable(false);
    readOnly->setTextColor(Color::secondaryLabel());
    auto journal = std::make_shared<TextView>();
    journal->setFont(Font::systemFont(19, FontWeight::Medium));
    journal->setTintColor(Color::systemPink());
    journal->setText("Córdoba, Argentina 🇦🇷\nBuenos Aires · Montevideo\n東京 · 京都");
    return {
        {"Notes",
         {GalleryRow::sample(editor, 140)},
         "Press Return to add a line. Hold to move the insertion point."},
        {"Read Only", {GalleryRow::sample(readOnly, 95)}},
        {"Font & Tint", {GalleryRow::sample(journal, 110)}},
    };
}

std::vector<GallerySection> searchBarSections() {
    auto plain = std::make_shared<SearchBar>();
    auto tinted = std::make_shared<SearchBar>();
    tinted->setPlaceholder("Look up a contact");
    tinted->setTintColor(Color::systemPink());
    tinted->setText("Martina");
    return {
        {"Search Library",
         {GalleryRow::sample(makeSearchBarDemo(), 282)},
         "Filter as you type. Return finishes the search and the button beside it clears it."},
        {"Default", {GalleryRow::sample(plain)}},
        {"Custom Tint", {GalleryRow::sample(tinted)}},
    };
}
} // namespace

namespace {
std::shared_ptr<ViewController> titled(std::string title, std::shared_ptr<ViewController> page) {
    page->setTitle(std::move(title));
    return page;
}
} // namespace

std::shared_ptr<ViewController> makeGalleryPage(size_t component) {
    std::string title(galleryComponentName(component));
    switch (static_cast<Component>(component)) {
        case Component::TabBar:
            return std::make_shared<ViewPage>(std::move(title), [] { return TabBarDemoScene::create(); });
        case Component::SegmentedControl:
            return listPage(std::move(title), segmentedControlSections());
        case Component::Switch:
            return listPage(std::move(title), switchSections());
        case Component::LiquidLens:
            return listPage(std::move(title), liquidLensSections());
        case Component::ControlAndFlex:
            return std::make_shared<ViewPage>(std::move(title), [] { return ControlAndFlexView::create(); });
        case Component::ImageView:
            return listPage(std::move(title), imageViewSections());
        case Component::View:
            return listPage(std::move(title), viewSections());
        case Component::Button:
            return listPage(std::move(title), buttonSections());
        case Component::Text:
            return listPage(std::move(title), textSections());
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
            return alertPage(std::move(title));
        case Component::Slider:
            return listPage(std::move(title), sliderSections());
        case Component::VisualEffect:
            return std::make_shared<VisualEffectPage>(std::move(title));
        case Component::ProgressView:
            return listPage(std::move(title), progressViewSections());
        case Component::ActivityIndicator:
            return listPage(std::move(title), activityIndicatorSections());
        case Component::Stepper:
            return listPage(std::move(title), stepperSections());
        case Component::PageControl:
            return listPage(std::move(title), pageControlSections());
        case Component::PickerView:
            return std::make_shared<ViewPage>(std::move(title), makePickerViewDemo);
        case Component::Pointer:
            return std::make_shared<PointerPage>(std::move(title));
        case Component::ContextMenu:
            return std::make_shared<ViewPage>(std::move(title), makeContextMenuDemo);
        case Component::RoutePicker:
            return routePickerPage(std::move(title));
        case Component::TextField:
            return listPage(std::move(title), textFieldSections());
        case Component::StackView:
            return listPage(std::move(title), stackViewDemoSections());
        case Component::PageViewController:
            return titled(std::move(title), makePageViewControllerDemo());
        case Component::TabBarController:
            return titled(std::move(title), makeTabBarControllerDemo());
        case Component::RefreshControl:
            return makeRefreshControlDemo(std::move(title));
        case Component::CalendarView:
            return listPage(std::move(title), calendarViewDemoSections());
        case Component::Toolbar:
            return listPage(std::move(title), toolbarDemoSections());
        case Component::DatePicker:
            return listPage(std::move(title), datePickerDemoSections());
        case Component::ContentUnavailable:
            return titled(std::move(title), makeContentUnavailableDemoController());
        case Component::Popover:
            return titled(std::move(title), makePopoverDemoController());
        case Component::TextView:
            return listPage(std::move(title), textViewSections());
        case Component::SearchBar:
            return listPage(std::move(title), searchBarSections());
        case Component::TableView:
            return titled(std::move(title), makeTableViewDemoController());
        case Component::ColorWell:
            return listPage(std::move(title), colorWellDemoSections());
        case Component::Gauge:
            return listPage(std::move(title), gaugeDemoSections());
        case Component::DisclosureGroup:
            return listPage(std::move(title), disclosureGroupDemoSections());
        case Component::ControlGroup:
            return listPage(std::move(title), controlGroupDemoSections());
        case Component::SearchController:
            return titled(std::move(title), makeSearchControllerDemo());
        case Component::GridView:
            return listPage("Grid", gridViewDemoSections());
        case Component::AsyncImageView:
            return listPage("Async Image", asyncImageViewDemoSections());
        case Component::MeshGradientView:
            return listPage("Mesh Gradient", meshGradientViewDemoSections());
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
            return listPage("Shapes & Gradients", shapesDemoSections());
        case Component::SymbolEffects:
            return listPage("Symbol Effects", symbolEffectsDemoSections());
        case Component::ContentTransitions:
            return listPage("Text Transitions", contentTransitionsDemoSections());
        case Component::Animators:
            return listPage("Animators", animatorsDemoSections());
        case Component::Canvas:
            return listPage("Canvas & Timeline", canvasDemoSections());
        case Component::ScrollTransitions:
            return listPage("Scroll Transitions", scrollTransitionsDemoSections());
        case Component::ZoomTransition:
            return titled(std::move(title), makeZoomTransitionDemoController());
        case Component::Zooming:
            return listPage(std::move(title), zoomingDemoSections());
        case Component::Tips:
            return listPage(std::move(title), tipsDemoSections());
        case Component::SplitView:
            return listPage(std::move(title), splitViewDemoSections());
        case Component::MatchedGeometry:
            return listPage(std::move(title), matchedGeometryDemoSections());
        case Component::ListDragAndDrop:
            return titled(std::move(title), makeListDragAndDropDemo());
        case Component::ScrollEdges:
            return titled(std::move(title), makeScrollEdgesDemoController());
        case Component::BackgroundExtension:
            return titled(std::move(title), makeBackgroundExtensionDemoController());
        case Component::Corners:
            return listPage(std::move(title), cornersDemoSections());
        case Component::SplitViewController:
            return titled(std::move(title), makeSplitViewControllerDemo());
        case Component::GlassTransitions:
            return listPage(std::move(title), glassTransitionsDemoSections());
        case Component::TextLoupe:
            return listPage(std::move(title), textLoupeDemoSections());
        case Component::FontPicker:
            return listPage(std::move(title), fontPickerDemoSections());
        case Component::Sheet:
            return titled(std::move(title), makeSheetDemo());
        case Component::TextFormatting:
            return listPage(std::move(title), textFormattingDemoSections());
        case Component::Player:
            return titled(std::move(title), makePlayerDemo());
        case Component::NowPlaying:
            return titled(std::move(title), makeNowPlayingDemo());
        case Component::DeviceCard:
            return listPage(std::move(title), deviceCardDemoSections());
        case Component::Count:
            break;
    }
    return nullptr;
}
