//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/SplitView/SplitViewDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Stage/GalleryStage.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Wallpaper/GalleryWallpaper.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/SplitView/SplitView.h"

using namespace morphglass;

namespace {
// A tint, or a photograph, with its name in the middle.
class Pane final : public View {
    public:
    static std::shared_ptr<Pane> create(std::string name, bool photograph = false) {
        auto pane = std::make_shared<Pane>();
        pane->setBackgroundColor(Color::secondarySystemGroupedBackground());
        pane->setClipsToBounds(true);
        if (photograph) {
            pane->photograph_ = std::make_shared<GalleryWallpaperView>(GalleryWallpaper::Mountains);
            pane->addSubview(pane->photograph_);
        }
        pane->label_ = std::make_shared<Label>();
        pane->label_->setText(std::move(name));
        pane->label_->setFont(Font::systemFont(15, FontWeight::Medium));
        pane->label_->setTextColor(photograph ? Color::white() : Color::secondaryLabel());
        pane->addSubview(pane->label_);
        return pane;
    }

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        const auto size = bounds().size;
        if (photograph_) {
            photograph_->setFrame(bounds());
        }
        const auto label = label_->sizeThatFits({});
        label_->setBounds({0, 0, label.width, label.height});
        label_->setCenter({size.width / 2, size.height / 2});
    }

    private:
    std::shared_ptr<GalleryWallpaperView> photograph_;
    std::shared_ptr<Label> label_;
};
} // namespace

std::shared_ptr<ViewController> makeSplitViewDemo() {
    const auto editor = SplitView::create(
        Axis::Vertical,
        {{.view = Pane::create("Photo", true), .minimumLength = 80},
         {.view = Pane::create("Timeline"), .length = 90}}
    );
    const auto window = SplitView::create(
        Axis::Horizontal,
        {{.view = Pane::create("Albums"), .minimumLength = 80, .length = 140},
         {.view = editor, .minimumLength = 120},
         {.view = Pane::create("Details"), .maximumLength = 240, .length = 130}}
    );
    window->setClipsToBounds(true);
    window->setCornerConfiguration(CornerConfiguration::corners(24));
    return makeGalleryStage({{.content = window, .size = lightmorph::Size{640, 380}}});
}
