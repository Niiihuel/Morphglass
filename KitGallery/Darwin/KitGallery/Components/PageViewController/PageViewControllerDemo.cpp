//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/PageViewController/PageViewControllerDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Wallpaper/GalleryWallpaper.h"
#include "Morphglass/Controllers/PageViewController/PageViewController.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/NavigationItem/NavigationItem.h"
#include <algorithm>
#include <cmath>

using namespace morphglass;

namespace {
constexpr int pageCount = 4;

class WallpaperPage final : public ViewController {
    public:
    explicit WallpaperPage(int index) : index(index) {}

    const int index;

    protected:
    void loadView() override {
        auto view = std::make_shared<View>();
        view->setClipsToBounds(true);
        wallpaper_ = std::make_shared<GalleryWallpaperView>(static_cast<GalleryWallpaper>(index));
        wallpaper_->setContentGravity(lightmorph::ContentGravity::ResizeAspectFill);
        view->addSubview(wallpaper_);
        title_ = std::make_shared<Label>();
        title_->setText(std::string(galleryWallpaperTitle(wallpaper_->wallpaper())));
        title_->setFont(Font::systemFont(34, FontWeight::Bold));
        title_->setTextColor(Color::white());
        title_->setTextAlignment(TextAlignment::Center);
        view->addSubview(title_);
        setView(view);
    }

    void viewWillLayoutSubviews() override {
        ViewController::viewWillLayoutSubviews();
        const auto size = view()->bounds().size;
        wallpaper_->setFrame({0, 0, size.width, size.height});
        // The page before it may reach under a sidebar.
        const auto safe =
            view()->superview() ? parentViewController()->view()->safeAreaInsets() : EdgeInsets{};
        title_->setFrame(
            {safe.left, std::round(size.height / 2) - 22, size.width - safe.left - safe.right, 44}
        );
    }

    private:
    std::shared_ptr<GalleryWallpaperView> wallpaper_;
    std::shared_ptr<Label> title_;
};

class WallpaperPages final : public PageViewController, public PageViewControllerDataSource {
    public:
    WallpaperPages() : PageViewController(Axis::Horizontal, 20) {
        navigationItem()->setLargeTitleDisplayMode(LargeTitleDisplayMode::Never);
    }

    std::shared_ptr<ViewController>
    viewControllerBefore(PageViewController &, const std::shared_ptr<ViewController> &page) override {
        return make(indexOf(page) - 1);
    }

    std::shared_ptr<ViewController>
    viewControllerAfter(PageViewController &, const std::shared_ptr<ViewController> &page) override {
        return make(indexOf(page) + 1);
    }

    size_t presentationCount(PageViewController &) override {
        return pageCount;
    }

    size_t presentationIndex(PageViewController &) override {
        return static_cast<size_t>(indexOf(visibleViewController()));
    }

    protected:
    void viewDidLoad() override {
        PageViewController::viewDidLoad();
        // The dots are white.
        view()->setBackgroundColor(Color::black());
        setViewController(make(0));
        setDataSource(std::shared_ptr<PageViewControllerDataSource>(shared_from_this(), this));
    }

    private:
    static int indexOf(const std::shared_ptr<ViewController> &page) {
        return std::static_pointer_cast<WallpaperPage>(page)->index;
    }

    static std::shared_ptr<ViewController> make(int index) {
        return index >= 0 && index < pageCount ? std::make_shared<WallpaperPage>(index) : nullptr;
    }
};
} // namespace

std::shared_ptr<ViewController> makePageViewControllerDemo() {
    return std::make_shared<WallpaperPages>();
}
