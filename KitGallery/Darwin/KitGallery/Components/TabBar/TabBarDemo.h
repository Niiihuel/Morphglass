//
//  Created by ktiays on 2026/9/20.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once
#include "KitGallery/Darwin/KitGallery/Gallery/Wallpaper/GalleryWallpaper.h"
#include "Morphglass/Views/TabBar/TabBar.h"
#include <array>

namespace lightmorph {
class ImageContent;
}

std::vector<morphglass::TabBarItem> makeDemoTabItems(double detail = 1);

class TabBarDemoScene : public morphglass::View {
    public:
    static std::shared_ptr<TabBarDemoScene> create();

    std::shared_ptr<morphglass::TabBar> tabBar() const {
        return tabBar_;
    }

    protected:
    void layoutSubviews() override;

    void traitCollectionDidChange(const morphglass::TraitCollection &previous) override;

    private:
    void configure();

    void updateSelection();
    void updateCaption();
    std::shared_ptr<lightmorph::ImageContent> captionContent(size_t index, double width);

    std::shared_ptr<morphglass::TabBar> tabBar_;
    std::shared_ptr<morphglass::View> captionCard_;
    std::shared_ptr<morphglass::View> caption_;
    std::shared_ptr<GalleryWallpaperView> wallpaper_;
    // One content object per caption: the renderer keys its rasterizer and atlas membership by
    // content identity, so a caption is laid out and rasterized once per width/style and reused.
    std::array<std::shared_ptr<lightmorph::ImageContent>, 3> captionContents_;
    double captionWidth_ = 0;
};
