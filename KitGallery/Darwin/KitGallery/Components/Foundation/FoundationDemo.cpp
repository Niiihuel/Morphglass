//
//  Created by ktiays on 2026/9/22.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/Foundation/FoundationDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Wallpaper/GalleryWallpaper.h"
#include "Morphglass/Colors/Color.h"

std::shared_ptr<morphglass::View> makeFoundationScene(bool images) {
    auto root = std::make_shared<morphglass::View>();
    root->setBackgroundColor(morphglass::Color::secondarySystemBackground());
    for (int index = 0; index < 3; ++index) {
        std::shared_ptr<morphglass::View> view;
        if (images) {
            auto imageView = std::make_shared<GalleryWallpaperView>(GalleryWallpaper::Mountains);
            imageView->setBackgroundColor(morphglass::Color::tertiarySystemFill());
            imageView->layer()->setCornerRadius(12);
            imageView->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
            imageView->setContentGravity(
                index == 0   ? lightmorph::ContentGravity::Resize
                : index == 1 ? lightmorph::ContentGravity::ResizeAspect
                             : lightmorph::ContentGravity::ResizeAspectFill
            );
            view = imageView;
        } else {
            view = std::make_shared<morphglass::View>();
            view->setBackgroundColor({0.25f + index * .15f, .4f, .7f, 1});
            view->layer()->setCornerRadius(index * 18);
            auto child = std::make_shared<morphglass::View>();
            child->setFrame({80, 60, 80, 80});
            child->setBackgroundColor({1, .7f, .3f, .8f});
            view->addSubview(child);
        }
        view->setFrame({40.0 + index * 195, 100, 160, 120});
        view->setClipsToBounds(images || index != 0);
        root->addSubview(view);
    }
    return root;
}
