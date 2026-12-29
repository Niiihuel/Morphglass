//
//  Created by ktiays on 2026/9/20.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/TabBar/TabBarDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Drawing/GalleryCanvas.h"
#include "Scene/ImageContent.h"
#include "Morphglass/Images/Image.h"
#include "Morphglass/Text/StringLayout/StringLayout.h"
#include <algorithm>
#include <cmath>
#include <string>
#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif

namespace {
// The symbol above the title; the title alone, centered, without system resources. A bar that is magnified
// asks for more detail.
std::shared_ptr<lightmorph::LayerContent>
tabContent(const char *title, const char *symbolName, double detail, bool selected = false) {
    const auto symbol = morphglass::Image::systemNamed(
        symbolName,
        morphglass::ImageSymbolConfiguration::withPointSize(
            18 * detail, morphglass::ImageSymbolWeight::Medium, morphglass::ImageSymbolScale::Large
        )
    );
    const auto icon = symbol ? symbol->withTintColor({1, 1, 1, 1}) : nullptr;
    const std::string text = title;
    const lightmorph::Size cell{94 * detail, 54 * detail};
    const auto content = makeGalleryImageContent(cell, [&](GalleryCanvas &canvas) {
        if (icon) {
            const auto drawn = icon->size();
            canvas.drawImage(
                icon,
                {std::round((cell.width - drawn.width) * 1.5) / 3,
                 std::round((20 * detail - drawn.height / 2) * 3) / 3,
                 drawn.width,
                 drawn.height}
            );
        }
        morphglass::ParagraphStyle paragraph;
        paragraph.alignment = morphglass::TextAlignment::Center;
        morphglass::TextAttributes style;
        style.font = morphglass::Font::systemFont(
            10 * detail, selected ? morphglass::FontWeight::Semibold : morphglass::FontWeight::Medium
        );
        style.foregroundColor = morphglass::Color::white();
        style.paragraphStyle = paragraph;
        const morphglass::AttributedString attributed(text, style);
        const auto measured = morphglass::StringLayout::create(attributed, {});
        const double width = measured ? std::ceil(measured->size().width * 3) / 3 : cell.width;
        const lightmorph::Size line{width, 12 * detail};
        const auto layout = morphglass::StringLayout::create(attributed, {}, {{line.width, line.height}});
        if (const auto image = layout ? layout->image(line, 3) : nullptr) {
            canvas.drawImage(
                image,
                {std::round((cell.width - width) * 1.5) / 3,
                 (icon ? 35 : 18) * detail,
                 line.width,
                 line.height}
            );
        }
    });
    content->setScale(content->scale() * detail);
    return content;
}

GalleryWallpaper wallpaperForTab(size_t index) {
    switch (index) {
        case 0:
            return GalleryWallpaper::Waves;
        case 1:
            return GalleryWallpaper::Coast;
        default:
            return GalleryWallpaper::Sunset;
    }
}
} // namespace

std::shared_ptr<TabBarDemoScene> TabBarDemoScene::create() {
    auto result = std::make_shared<TabBarDemoScene>();
    result->configure();
    return result;
}

std::vector<morphglass::TabBarItem> makeDemoTabItems(double detail) {
    const auto item = [&](const char *identifier, const char *title, const char *symbol) {
        return morphglass::TabBarItem{
            identifier,
            title,
            tabContent(title, symbol, detail),
            true,
            tabContent(title, symbol, detail, true)
        };
    };
    std::vector items{
        item("home", "Home", "house.fill"),
        item("search", "Search", "magnifyingglass"),
        item("profile", "Profile", "person.crop.circle")
    };
    items.back().badgeValue = "3";
    return items;
}

void TabBarDemoScene::configure() {
    setBackgroundColor(morphglass::Color::systemBackground());
    wallpaper_ = std::make_shared<GalleryWallpaperView>(GalleryWallpaper::Waves);
    wallpaper_->setUserInteractionEnabled(false);
    addSubview(wallpaper_);
    tabBar_ = std::make_shared<morphglass::TabBar>();
    tabBar_->setItems(makeDemoTabItems());
    addSubview(tabBar_);
    std::weak_ptr<TabBarDemoScene> weak = std::static_pointer_cast<TabBarDemoScene>(shared_from_this());
    tabBar_->setSelectionChanged([weak](auto, size_t) {
        if (auto scene = weak.lock()) {
            scene->updateSelection();
        }
    });
    updateSelection();
}

void TabBarDemoScene::updateSelection() {
    wallpaper_->setWallpaper(wallpaperForTab(tabBar_->selectedIndex().value_or(0)));
}

void TabBarDemoScene::layoutSubviews() {
    const auto size = bounds().size;
    wallpaper_->setFrame(bounds());
    // Below a navigation bar when the scene fills a page, and beside a split view's sidebar.
    const auto safe = safeAreaInsets();
    const double safeWidth = std::max(0.0, size.width - safe.left - safe.right);
#if !defined(__APPLE__) || TARGET_OS_IPHONE
    // In the compact layout, the bar spans the bottom edge, its height including
    // the bottom safe area, which has room for its platter's end or is made to; elsewhere its platter is
    // centered in the safe area, above its bottom.
    const auto fitted = tabBar_->sizeThatFits(size);
    const bool phone = traitCollection().userInterfaceIdiom == morphglass::UserInterfaceIdiom::Phone;
    tabBar_->setFrame(
        {phone ? 0 : safe.left + (safeWidth - fitted.width) / 2,
         size.height - fitted.height - (phone ? std::max(0.0, 21 - safe.bottom) : safe.bottom),
         fitted.width,
         fitted.height}
    );
#else
    const double width = std::min(274.0, std::max(24.0, size.width - 40));
    tabBar_->setFrame({(size.width - width) / 2, size.height - 125, width, 62});
#endif
}
