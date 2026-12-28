//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/BackgroundExtension/BackgroundExtensionDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Stage/GalleryStage.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Wallpaper/GalleryWallpaper.h"
#include "Morphglass/Views/BackgroundExtensionView/BackgroundExtensionView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include "Morphglass/Views/SegmentedControl/SegmentedControl.h"
#include <algorithm>
#include <array>

using namespace morphglass;

namespace {
constexpr double margin = 20;
constexpr std::array wallpapers{
    GalleryWallpaper::Sea, GalleryWallpaper::Mountains, GalleryWallpaper::Sunset, GalleryWallpaper::Sky
};

class BackgroundExtensionPage final : public ViewController {
    protected:
    void viewDidLoad() override {
        ViewController::viewDidLoad();
        const auto self = std::static_pointer_cast<BackgroundExtensionPage>(shared_from_this());
        view()->setBackgroundColor(Color::systemBackground());
        // The picture begins at the top of the window, under the bar.
        scrollView_->setContentInsetAdjustmentBehavior(ScrollViewContentInsetAdjustmentBehavior::Never);
        view()->addSubview(scrollView_);
        picture_->setClipsToBounds(true);
        scrollView_->addSubview(extension_);
        title_->setFont(Font::systemFont(28, FontWeight::Bold));
        scrollView_->addSubview(title_);
        text_->setNumberOfLines(0);
        text_->setText(
            "The picture ends where the sidebar begins, so nothing of it is covered. What is seen under the "
            "glass is its own edge, mirrored and blurred."
        );
        text_->setFont(Font::systemFont(17));
        text_->setTextColor(Color::secondaryLabel());
        scrollView_->addSubview(text_);
        std::vector<Segment> segments;
        for (const auto wallpaper : wallpapers) {
            segments.push_back({std::string(galleryWallpaperTitle(wallpaper))});
        }
        choice_->setSegments(std::move(segments));
        choice_->setSelectedSegmentIndex(0);
        choice_->addAction(
            [page = std::weak_ptr(self)](const std::shared_ptr<Control> &) {
                if (const auto owner = page.lock()) {
                    owner->choose();
                }
            },
            ControlEvent::ValueChanged
        );
        scrollView_->addSubview(choice_);
        choose();
    }

    void viewDidLayoutSubviews() override {
        ViewController::viewDidLayoutSubviews();
        const auto size = view()->bounds().size;
        const auto safe = view()->safeAreaInsets();
        scrollView_->setFrame({0, 0, size.width, size.height});
        const double height = std::max(280.0, size.height * 0.6);
        extension_->setFrame({0, 0, size.width, height});
        const double left = safe.left + margin;
        const double width = std::max(1.0, size.width - left - safe.right - margin);
        title_->setFrame({left, height + 20, width, 34});
        text_->setFrame({left, height + 60, width, 68});
        const auto choice = galleryControlSize(*choice_, {420, 36});
        choice_->setFrame({left, height + 144, std::min(choice.width, width), choice.height});
        scrollView_->setContentSize({size.width, height + 164 + choice.height + safe.bottom});
    }

    private:
    void choose() {
        const auto wallpaper = wallpapers.at(choice_->selectedSegmentIndex().value_or(0));
        picture_->setWallpaper(wallpaper);
        title_->setText(std::string(galleryWallpaperTitle(wallpaper)));
    }

    std::shared_ptr<ScrollView> scrollView_ = std::make_shared<ScrollView>();
    std::shared_ptr<GalleryWallpaperView> picture_ =
        std::make_shared<GalleryWallpaperView>(GalleryWallpaper::Sea);
    std::shared_ptr<BackgroundExtensionView> extension_ = BackgroundExtensionView::create(picture_);
    std::shared_ptr<Label> title_ = std::make_shared<Label>();
    std::shared_ptr<Label> text_ = std::make_shared<Label>();
    std::shared_ptr<SegmentedControl> choice_ = std::make_shared<SegmentedControl>();
};
} // namespace

std::shared_ptr<ViewController> makeBackgroundExtensionDemoController() {
    return std::make_shared<BackgroundExtensionPage>();
}
