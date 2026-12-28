//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/ScrollEdges/ScrollEdgesDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Stage/GalleryStage.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Wallpaper/GalleryWallpaper.h"
#include "Morphglass/Interactions/ScrollEdgeElementContainerInteraction/ScrollEdgeElementContainerInteraction.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include "Morphglass/Views/SegmentedControl/SegmentedControl.h"
#include <algorithm>
#include <array>
#include <vector>

using namespace morphglass;

namespace {
constexpr double margin = 16;
constexpr double gap = 12;
constexpr double textHeight = 96;
constexpr double controlHeight = 44;

class ScrollEdgesPage final : public ViewController {
    protected:
    void viewDidLoad() override {
        ViewController::viewDidLoad();
        const auto self = std::static_pointer_cast<ScrollEdgesPage>(shared_from_this());
        view()->setBackgroundColor(Color::systemBackground());
        scrollView_->setBackgroundColor(Color::systemBackground());
        view()->addSubview(scrollView_);
        for (size_t index = 0; index < 8; ++index) {
            constexpr std::array wallpapers{
                GalleryWallpaper::Mountains,
                GalleryWallpaper::Sunset,
                GalleryWallpaper::Flowers,
                GalleryWallpaper::Sky
            };
            auto picture = std::make_shared<GalleryWallpaperView>(wallpapers.at(index % wallpapers.size()));
            picture->setClipsToBounds(true);
            picture->setCornerConfiguration(CornerConfiguration::corners(22));
            scrollView_->addSubview(picture);
            pictures_.push_back(picture);
            auto text = std::make_shared<Label>();
            text->setText(
                "The words and the pictures fade as they go under what floats over them, so that it can be "
                "read without a bar behind it. Nothing fades when there is nothing left to scroll."
            );
            text->setNumberOfLines(0);
            text->setFont(Font::systemFont(17));
            scrollView_->addSubview(text);
            texts_.push_back(text);
        }
        style_->setSegments({{"Soft"}, {"Hard"}, {"Hidden"}});
        style_->setSelectedSegmentIndex(0);
        style_->addAction(
            [page = std::weak_ptr(self)](const std::shared_ptr<Control> &) {
                if (const auto owner = page.lock()) {
                    owner->choose();
                }
            },
            ControlEvent::ValueChanged
        );
        controls_->addSubview(style_);
        controls_->addInteraction(std::make_shared<ScrollEdgeElementContainerInteraction>(scrollView_));
        view()->addSubview(controls_);
    }

    void viewDidLayoutSubviews() override {
        ViewController::viewDidLayoutSubviews();
        const auto size = view()->bounds().size;
        const auto safe = view()->safeAreaInsets();
        scrollView_->setFrame({0, 0, size.width, size.height});
        const double left = safe.left + margin;
        const double width = std::max(1.0, size.width - left - safe.right - margin);
        const double pictureHeight = std::min(300.0, width * 0.56);
        double y = 0;
        for (size_t index = 0; index < pictures_.size(); ++index) {
            pictures_[index]->setFrame({left, y, width, pictureHeight});
            texts_[index]->setFrame({left, y + pictureHeight + gap, width, textHeight});
            y += pictureHeight + textHeight + 2 * gap;
        }
        const double bottom = std::max(safe.bottom, margin);
        const auto [styleWidth, styleHeight] = galleryControlSize(*style_, {360, controlHeight});
        scrollView_->setContentSize({size.width, y});
        scrollView_->setContentInset({0, 0, bottom - safe.bottom + styleHeight + margin, 0});
        const double controlWidth = std::min(styleWidth, width);
        controls_->setFrame({0, size.height - bottom - styleHeight, size.width, styleHeight});
        style_->setFrame({left + (width - controlWidth) / 2, 0, controlWidth, styleHeight});
    }

    private:
    void choose() {
        const auto index = style_->selectedSegmentIndex().value_or(0);
        for (auto *effect : {&scrollView_->topEdgeEffect(), &scrollView_->bottomEdgeEffect()}) {
            effect->setStyle(index == 1 ? ScrollEdgeEffectStyle::Hard : ScrollEdgeEffectStyle::Soft);
            effect->setHidden(index == 2);
        }
    }

    std::shared_ptr<ScrollView> scrollView_ = std::make_shared<ScrollView>();
    std::vector<std::shared_ptr<View>> pictures_;
    std::vector<std::shared_ptr<Label>> texts_;
    std::shared_ptr<View> controls_ = std::make_shared<View>();
    std::shared_ptr<SegmentedControl> style_ = std::make_shared<SegmentedControl>();
};
} // namespace

std::shared_ptr<ViewController> makeScrollEdgesDemoController() {
    return std::make_shared<ScrollEdgesPage>();
}
