//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "KitGallery/Darwin/KitGallery/Gallery/Wallpaper/GalleryWallpaper.h"
#include "Morphglass/Controllers/ViewController.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/Label/Label.h"
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

// One of the faces of a component's page: the component in the middle, and nothing around it.
struct GalleryStagePane {
    std::string title;
    std::shared_ptr<morphglass::View> content;
    // What the content takes, or less on a narrower stage. Without one it fills the stage.
    std::optional<lightmorph::Size> size;
    std::optional<GalleryWallpaper> photograph;
    // From makeStageCaption, so that the content can say in it what happened.
    std::shared_ptr<morphglass::Label> caption;

    // Items of the same size in rows of `columns`.
    static GalleryStagePane grid(
        std::string title,
        std::vector<std::shared_ptr<morphglass::View>> items,
        size_t columns,
        lightmorph::Size item
    );

    struct Item {
        std::shared_ptr<morphglass::View> view;
        lightmorph::Size size;
    };

    // Items one below the other, each of its size, or less on a narrower stage.
    static GalleryStagePane column(std::string title, std::vector<Item> items);
};

// What a control of a page takes: `size`, or what its text needs on a television.
lightmorph::Size galleryControlSize(const morphglass::View &control, lightmorph::Size size);

std::shared_ptr<morphglass::Label> makeStageCaption(std::string text);

// A button beside the component, for what a pane can do. The action has the button.
constexpr lightmorph::Size galleryStageButtonSize{150, 36};
std::shared_ptr<morphglass::Button>
makeStageButton(std::string title, std::function<void(const std::shared_ptr<morphglass::View> &)> action);

// A page that shows one of its panes at a time, with a segmented control to choose it when there are more.
std::shared_ptr<morphglass::ViewController> makeGalleryStage(std::vector<GalleryStagePane> panes);

// What a page of makeGalleryStage shows first.
const GalleryStagePane &firstStagePane(const std::shared_ptr<morphglass::ViewController> &page);
