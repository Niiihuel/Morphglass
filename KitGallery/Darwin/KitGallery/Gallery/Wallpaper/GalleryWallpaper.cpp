//
//  Created by ktiays on 2026/11/13.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Gallery/Wallpaper/GalleryWallpaper.h"
#include <mutex>

namespace {
constexpr const char *galleryResourcesName = "KitGallery.resources";

struct WallpaperNames {
    std::string_view title;
    std::string_view light;
    std::string_view dark;
    morphglass::Color lightFallback;
    morphglass::Color darkFallback;
};

WallpaperNames namesForWallpaper(GalleryWallpaper wallpaper) {
    switch (wallpaper) {
        case GalleryWallpaper::Waves:
            return {
                "Waves",
                "Wallpapers/WavesLight",
                "Wallpapers/WavesDark",
                morphglass::Color(0.50f, 0.62f, 0.74f, 1.0f),
                morphglass::Color(0.30f, 0.39f, 0.41f, 1.0f),
            };
        case GalleryWallpaper::Coast:
            return {
                "Coast",
                "Wallpapers/CoastLight",
                "Wallpapers/CoastDark",
                morphglass::Color(0.42f, 0.41f, 0.39f, 1.0f),
                morphglass::Color(0.22f, 0.25f, 0.27f, 1.0f),
            };
        case GalleryWallpaper::Sunset:
            return {
                "Sunset",
                "Wallpapers/SunsetLight",
                "Wallpapers/SunsetDark",
                morphglass::Color(0.69f, 0.52f, 0.62f, 1.0f),
                morphglass::Color(0.52f, 0.24f, 0.45f, 1.0f),
            };
        case GalleryWallpaper::Mountains:
            return {
                "Mountains",
                "Wallpapers/MountainsLight",
                "Wallpapers/MountainsDark",
                morphglass::Color(0.43f, 0.37f, 0.42f, 1.0f),
                morphglass::Color(0.22f, 0.10f, 0.15f, 1.0f),
            };
        case GalleryWallpaper::Dunes:
            return {
                "Dunes",
                "Wallpapers/DunesLight",
                "Wallpapers/DunesDark",
                morphglass::Color(0.62f, 0.56f, 0.55f, 1.0f),
                morphglass::Color(0.27f, 0.36f, 0.47f, 1.0f),
            };
        case GalleryWallpaper::Flowers:
            return {
                "Flowers",
                "Wallpapers/FlowersLight",
                "Wallpapers/FlowersDark",
                morphglass::Color(0.55f, 0.45f, 0.42f, 1.0f),
                morphglass::Color(0.13f, 0.10f, 0.02f, 1.0f),
            };
        case GalleryWallpaper::Sea:
            return {
                "Sea",
                "Wallpapers/SeaLight",
                "Wallpapers/SeaDark",
                morphglass::Color(0.38f, 0.62f, 0.60f, 1.0f),
                morphglass::Color(0.20f, 0.36f, 0.38f, 1.0f),
            };
        case GalleryWallpaper::Sky:
            return {
                "Sky",
                "Wallpapers/SkyLight",
                "Wallpapers/SkyDark",
                morphglass::Color(0.32f, 0.34f, 0.40f, 1.0f),
                morphglass::Color(0.15f, 0.15f, 0.18f, 1.0f),
            };
    }
    return namesForWallpaper(GalleryWallpaper::Waves);
}
} // namespace

std::shared_ptr<const morphglass::ResourceBundle> galleryResourceBundle() {
    static std::once_flag once;
    static std::shared_ptr<const morphglass::ResourceBundle> bundle;
    std::call_once(once, [] {
        bundle = morphglass::ResourceBundle::fromResourceNamed(galleryResourcesName);
    });
    return bundle;
}

std::string_view galleryWallpaperTitle(GalleryWallpaper wallpaper) {
    return namesForWallpaper(wallpaper).title;
}

// The wallpaper fills its bounds unless a client asks otherwise: the defaults are set here, before a client's
// setters (the Image View page's samples set their own gravity and background), not when the view is first
// laid out.
GalleryWallpaperView::GalleryWallpaperView(GalleryWallpaper wallpaper) : wallpaper_(wallpaper) {
    // The layer's gravity directly: the view has no image to update yet.
    layer()->setContentGravity(lightmorph::ContentGravity::ResizeAspectFill);
    setClipsToBounds(true);
}

std::shared_ptr<GalleryWallpaperView> makeGalleryPhotograph(size_t index, double cornerRadius) {
    auto view = std::make_shared<GalleryWallpaperView>(galleryWallpapers[index % galleryWallpapers.size()]);
    view->layer()->setCornerRadius(cornerRadius);
    view->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
    return view;
}

void GalleryWallpaperView::setWallpaper(GalleryWallpaper wallpaper) {
    if (wallpaper_ == wallpaper) {
        ensureConfigured();
        return;
    }
    wallpaper_ = wallpaper;
    loadedDark_.reset();
    if (!configured_) {
        ensureConfigured();
        return;
    }
    configureFallbackBackground();
    updateAppearanceImage();
}

void GalleryWallpaperView::layoutSubviews() {
    ensureConfigured();
    // The renderer keeps the images of a frame together in one texture, where few of the large ones fit.
    constexpr double largestForSmall = 900;
    const auto size = bounds().size;
    if (!large_ &&
        std::max(size.width, size.height * 1.5) * traitCollection().displayScale > largestForSmall) {
        large_ = true;
        loadedDark_.reset();
        updateAppearanceImage();
    }
    ImageView::layoutSubviews();
}

void GalleryWallpaperView::didMoveToWindow() {
    ImageView::didMoveToWindow();
    ensureConfigured();
    updateAppearanceImage();
}

void GalleryWallpaperView::traitCollectionDidChange(const morphglass::TraitCollection &previous) {
    ImageView::traitCollectionDidChange(previous);
    ensureConfigured();
    if (previous.userInterfaceStyle != traitCollection().userInterfaceStyle) {
        updateAppearanceImage();
    }
}

void GalleryWallpaperView::ensureConfigured() {
    if (configured_ || weak_from_this().expired()) {
        return;
    }
    configured_ = true;
    configureFallbackBackground();
    updateAppearanceImage();
}

void GalleryWallpaperView::configureFallbackBackground() {
    const auto names = namesForWallpaper(wallpaper_);
    // A background the client set is kept; otherwise the fallback shows while the image is missing.
    const auto &current = backgroundColor();
    if (showsFallbackBackground_ || (!current.isDynamic() && current.components().alpha == 0)) {
        showsFallbackBackground_ = true;
        setBackgroundColor(morphglass::Color::dynamic([names](const morphglass::TraitCollection &traits) {
            return traits.userInterfaceStyle == morphglass::UserInterfaceStyle::Dark ? names.darkFallback
                                                                                     : names.lightFallback;
        }));
    }
}

void GalleryWallpaperView::updateAppearanceImage() {
    const bool dark = traitCollection().userInterfaceStyle == morphglass::UserInterfaceStyle::Dark;
    if (loadedDark_ == dark) {
        return;
    }
    loadedDark_ = dark;
    std::shared_ptr<const morphglass::Image> selected;
    if (const auto bundle = galleryResourceBundle()) {
        const auto names = namesForWallpaper(wallpaper_);
        morphglass::ImageSymbolConfiguration version;
        version.displayScale = large_ ? 2 : 0.75;
        selected = morphglass::Image::named(dark ? names.dark : names.light, *bundle, version);
        if (!selected) {
            selected = morphglass::Image::named(dark ? names.light : names.dark, *bundle, version);
        }
    }
    if (image() != selected) {
        setImage(std::move(selected));
    }
}
