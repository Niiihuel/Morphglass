//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/TabBarController/TabBarControllerDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Wallpaper/GalleryWallpaper.h"
#include "KitGallery/Darwin/KitGalleryIOS/Gallery/GalleryListPage.h"
#include "UiUi/Controllers/SearchController/SearchController.h"
#include "UiUi/Controllers/TabBarController/TabBarController.h"
#include "UiUi/Views/ImageView/ImageView.h"
#include "UiUi/Views/Label/Label.h"
#include "UiUi/Views/NavigationItem/NavigationItem.h"
#include "UiUi/Views/SearchBar/SearchBar.h"
#include "UiUi/Views/Switch/Switch.h"

using namespace uiui;

namespace {
class WallpaperPage final : public ViewController {
    public:
    explicit WallpaperPage(GalleryWallpaper wallpaper) : wallpaper_(wallpaper) {}

    protected:
    void loadView() override {
        auto view = std::make_shared<GalleryWallpaperView>(wallpaper_);
        view->setContentGravity(ipr::ContentGravity::ResizeAspectFill);
        view->setClipsToBounds(true);
        setView(view);
    }

    private:
    GalleryWallpaper wallpaper_;
};

class NowPlaying final : public View {
    public:
    void create() {
        setUserInteractionEnabled(false);
        cover_ = std::make_shared<GalleryWallpaperView>(GalleryWallpaper::Sunset);
        cover_->setContentGravity(ipr::ContentGravity::ResizeAspectFill);
        cover_->setClipsToBounds(true);
        cover_->layer()->setCornerRadius(7);
        addSubview(cover_);
        title_ = std::make_shared<Label>();
        title_->setText("Sunset");
        title_->setFont(Font::systemFont(15, FontWeight::Medium));
        addSubview(title_);
        play_ = std::make_shared<ImageView>(Image::systemNamed("play.fill"));
        play_->setTintColor(Color::label());
        addSubview(play_);
    }

    protected:
    void layoutSubviews() override {
        const auto size = bounds().size;
        cover_->setFrame({12, (size.height - 30) / 2, 30, 30});
        title_->setFrame({52, 0, std::max(0.0, size.width - 104), size.height});
        play_->setFrame({size.width - 42, (size.height - 22) / 2, 22, 22});
    }

    private:
    std::shared_ptr<GalleryWallpaperView> cover_;
    std::shared_ptr<Label> title_;
    std::shared_ptr<ImageView> play_;
};

class TabsDemo final : public TabBarController {
    public:
    TabsDemo() {
        navigationItem()->setLargeTitleDisplayMode(LargeTitleDisplayMode::Never);
    }

    protected:
    void viewDidLoad() override {
        TabBarController::viewDidLoad();
        const auto wallpaper = [](GalleryWallpaper value) {
            return [value](Tab &) { return std::make_shared<WallpaperPage>(value); };
        };
        const auto weak = std::weak_ptr(std::static_pointer_cast<TabsDemo>(shared_from_this()));
        setTabs(
            {std::make_shared<Tab>(
                 "Home",
                 Image::systemNamed("house.fill"),
                 "home",
                 [weak](Tab &) { return weak.lock()->home(); }
             ),
             std::make_shared<Tab>(
                 "Photos", Image::systemNamed("photo"), "photos", wallpaper(GalleryWallpaper::Coast)
             ),
             std::make_shared<Tab>(
                 "Favorites",
                 Image::systemNamed("star.fill"),
                 "favorites",
                 wallpaper(GalleryWallpaper::Mountains)
             ),
             std::make_shared<SearchTab>([](Tab &) { return search(); })}
        );
        setAccessoryShown(true);
        setTabBarMinimizeBehavior(TabBarMinimizeBehavior::OnScrollDown);
    }

    private:
    void setAccessoryShown(bool shown, bool animated = false) {
        std::shared_ptr<TabAccessory> accessory;
        if (shown) {
            auto playing = std::make_shared<NowPlaying>();
            playing->create();
            accessory = std::make_shared<TabAccessory>(playing);
        }
        setBottomAccessory(accessory, animated);
    }

    std::shared_ptr<ViewController> home() {
        const auto weak = std::weak_ptr(std::static_pointer_cast<TabsDemo>(shared_from_this()));
        const auto toggle = [&](bool on, void (TabsDemo::*change)(bool, bool)) {
            auto control = std::make_shared<Switch>();
            control->setOn(on);
            control->addAction(
                [weak, change](const std::shared_ptr<Control> &sender) {
                    if (const auto self = weak.lock()) {
                        ((*self).*change)(std::static_pointer_cast<Switch>(sender)->isOn(), true);
                    }
                },
                ControlEvent::ValueChanged
            );
            return control;
        };
        std::vector<GallerySection> sections{
            {"Bar",
             {GalleryRow::value("Accessory", toggle(true, &TabsDemo::setAccessoryShown)),
              GalleryRow::value("Minimize on Scroll", toggle(true, &TabsDemo::minimizeBar)),
              GalleryRow::value("Hide Tab Bar", toggle(false, &TabsDemo::hideBar))},
             "Tap Home again after scrolling to return to the top."}
        };
        sections.push_back(songs());
        return std::make_shared<GalleryListPage>("Home", std::move(sections));
    }

    static GallerySection songs() {
        GallerySection songs{"Songs", {}, {}};
        for (int index = 1; index <= 24; ++index) {
            auto label = std::make_shared<Label>();
            label->setText("Song " + std::to_string(index));
            songs.rows.push_back(GalleryRow::sample(label, 24));
        }
        return songs;
    }

    static std::shared_ptr<ViewController> search() {
        auto page = std::make_shared<GalleryListPage>("Search", std::vector{songs()});
        auto search = SearchController::create();
        search->searchBar()->setPlaceholder("Songs and Artists");
        page->navigationItem()->setSearchController(search);
        return page;
    }

    void minimizeBar(bool minimizes, bool) {
        setTabBarMinimizeBehavior(
            minimizes ? TabBarMinimizeBehavior::OnScrollDown : TabBarMinimizeBehavior::Never
        );
    }

    void hideBar(bool hidden, bool animated) {
        setTabBarHidden(hidden, animated);
    }
};
} // namespace

std::shared_ptr<ViewController> makeTabBarControllerDemo() {
    return std::make_shared<TabsDemo>();
}
