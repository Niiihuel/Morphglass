//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/TabBarController/TabBarControllerDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Wallpaper/GalleryWallpaper.h"
#include "KitGallery/Darwin/KitGalleryIOS/Gallery/GalleryListPage.h"
#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include "Morphglass/Controllers/SearchController/SearchController.h"
#include "Morphglass/Controllers/TabBarController/TabBarController.h"
#include "Morphglass/Views/BarButtonItem/BarButtonItem.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/NavigationItem/NavigationItem.h"
#include "Morphglass/Views/SearchBar/SearchBar.h"
#include "Morphglass/Views/Switch/Switch.h"

using namespace morphglass;

namespace {
class WallpaperPage final : public ViewController {
    public:
    explicit WallpaperPage(GalleryWallpaper wallpaper) : wallpaper_(wallpaper) {}

    protected:
    void loadView() override {
        auto view = std::make_shared<GalleryWallpaperView>(wallpaper_);
        view->setContentGravity(lightmorph::ContentGravity::ResizeAspectFill);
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
        cover_->setContentGravity(lightmorph::ContentGravity::ResizeAspectFill);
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

std::shared_ptr<Tab> page(const std::string &name, const std::string &symbol, GalleryWallpaper wallpaper) {
    return std::make_shared<Tab>(name, Image::systemNamed(symbol), name, [name, wallpaper](Tab &tab) {
        const auto content = std::make_shared<WallpaperPage>(wallpaper);
        content->setTitle(name);
        const auto done =
            std::make_shared<BarButtonItem>("Done", [weak = std::weak_ptr(tab.tabBarController())] {
                if (const auto controller = weak.lock()) {
                    controller->dismiss(true);
                }
            });
        done->setProminent(true);
        content->navigationItem()->setRightBarButtonItems({done});
        const auto navigation = std::make_shared<NavigationController>();
        navigation->pushViewController(content, false);
        return navigation;
    });
}

// More tabs than there is room for on a phone, whose bar this one has anywhere.
std::shared_ptr<ViewController> crowdedApp() {
    const auto controller = std::make_shared<TabBarController>(std::vector<std::shared_ptr<Tab>>{
        page("Home", "house.fill", GalleryWallpaper::Coast),
        page("Photos", "photo", GalleryWallpaper::Mountains),
        page("Favorites", "star.fill", GalleryWallpaper::Sunset),
        page("Documents", "doc", GalleryWallpaper::Dunes),
        page("Shared", "globe", GalleryWallpaper::Flowers),
        page("People", "person.2", GalleryWallpaper::Sunset),
        page("Settings", "gear", GalleryWallpaper::Coast),
    });
    TraitCollection traits;
    traits.horizontalSizeClass = UserInterfaceSizeClass::Compact;
    controller->setTraitOverrides(traits);
    controller->setModalPresentationStyle(PresentationStyle::FullScreen);
    return controller;
}

// An app of its own, as wide as the window, for the sidebar.
std::shared_ptr<ViewController> sidebarApp() {
    const auto controller = std::make_shared<TabBarController>(std::vector<std::shared_ptr<Tab>>{
        page("Home", "house.fill", GalleryWallpaper::Coast),
        page("Photos", "photo", GalleryWallpaper::Mountains),
        std::make_shared<TabGroup>(
            "Library",
            Image::systemNamed("folder"),
            "Library",
            std::vector<std::shared_ptr<Tab>>{
                page("Favorites", "star.fill", GalleryWallpaper::Sunset),
                page("Shared", "globe", GalleryWallpaper::Flowers),
                page("Documents", "doc", GalleryWallpaper::Dunes),
            }
        ),
    });
    controller->setMode(TabBarControllerMode::TabSidebar);
    controller->setModalPresentationStyle(PresentationStyle::FullScreen);
    return controller;
}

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
        // Its search is in the bar: the page has no navigation bar of its own for it.
        const auto searchTab = std::make_shared<SearchTab>([](Tab &) { return search(); });
        searchTab->setAutomaticallyActivatesSearch(true);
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
             searchTab}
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
              GalleryRow::value("Hide Tab Bar", toggle(false, &TabsDemo::hideBar)),
              GalleryRow::action(
                  "Show a Sidebar",
                  [weak] {
                      if (const auto self = weak.lock()) {
                          self->present(sidebarApp(), true);
                      }
                  }
              ),
              GalleryRow::action(
                  "Show Seven Tabs",
                  [weak] {
                      if (const auto self = weak.lock()) {
                          self->present(crowdedApp(), true);
                      }
                  }
              )},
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
