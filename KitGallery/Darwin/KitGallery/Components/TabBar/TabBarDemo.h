//
//  Created by ktiays on 2026/9/20.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once
#include "KitGallery/Darwin/KitGallery/Gallery/Wallpaper/GalleryWallpaper.h"
#include "Morphglass/Views/TabBar/TabBar.h"

std::vector<morphglass::TabBarItem> makeDemoTabItems(double detail = 1);

class TabBarDemoScene : public morphglass::View {
    public:
    static std::shared_ptr<TabBarDemoScene> create();

    std::shared_ptr<morphglass::TabBar> tabBar() const {
        return tabBar_;
    }

    protected:
    void layoutSubviews() override;

    private:
    void configure();

    void updateSelection();

    std::shared_ptr<morphglass::TabBar> tabBar_;
    std::shared_ptr<GalleryWallpaperView> wallpaper_;
};
