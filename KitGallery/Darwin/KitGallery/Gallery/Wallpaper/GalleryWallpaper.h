//
//  Created by ktiays on 2026/11/13.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once
#include "Morphglass/Resources/ResourceBundle.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include <array>
#include <memory>
#include <optional>
#include <string_view>

enum class GalleryWallpaper {
    Waves,
    Coast,
    Sunset,
    Mountains,
    Dunes,
    Flowers,
    Sea,
    Sky,
};

// All of them, in an order that sets apart those that look alike.
constexpr std::array galleryWallpapers{
    GalleryWallpaper::Sea,
    GalleryWallpaper::Dunes,
    GalleryWallpaper::Sky,
    GalleryWallpaper::Flowers,
    GalleryWallpaper::Coast,
    GalleryWallpaper::Sunset,
    GalleryWallpaper::Waves,
    GalleryWallpaper::Mountains
};

// KitGallery.resources, shipped alongside the gallery application.
std::shared_ptr<const morphglass::ResourceBundle> galleryResourceBundle();

std::string_view galleryWallpaperTitle(GalleryWallpaper wallpaper);

// Displays one of the bundled Light/Dark wallpaper pairs, switching images automatically
// when the view's userInterfaceStyle trait changes.
class GalleryWallpaperView : public morphglass::ImageView {
    public:
    explicit GalleryWallpaperView(GalleryWallpaper wallpaper = GalleryWallpaper::Waves);

    GalleryWallpaper wallpaper() const {
        return wallpaper_;
    }

    void setWallpaper(GalleryWallpaper wallpaper);

    protected:
    void layoutSubviews() override;

    void didMoveToWindow() override;

    void traitCollectionDidChange(const morphglass::TraitCollection &previous) override;

    private:
    void ensureConfigured();

    void configureFallbackBackground();

    void updateAppearanceImage();

    bool configured_ = false;
    // Whether the background is the wallpaper's fallback color, which a client's own background replaces.
    bool showsFallbackBackground_ = false;
    GalleryWallpaper wallpaper_ = GalleryWallpaper::Waves;
    std::optional<bool> loadedDark_;
    // Whether the image is the large one, which a view that has needed it keeps.
    bool large_ = false;
};

// One of galleryWallpapers, whose number may go on after the last one, with round corners.
std::shared_ptr<GalleryWallpaperView> makeGalleryPhotograph(size_t index, double cornerRadius);
