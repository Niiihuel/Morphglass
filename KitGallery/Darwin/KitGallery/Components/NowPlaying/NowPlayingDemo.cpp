//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/NowPlaying/NowPlayingDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/Player/DemoPlayer.h"
#include "KitGallery/Darwin/KitGallery/Components/RoutePicker/RoutePickerDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Wallpaper/GalleryWallpaper.h"
#include "Morphglass/Animation/Animation.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/NowPlayingView/NowPlayingView.h"
#include "Morphglass/Views/SegmentedControl/SegmentedControl.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include "Morphglass/VisualEffects/GlassEffect.h"
#include <array>
#include <cmath>
#include <limits>

using namespace morphglass;

namespace {
struct Track {
    const char *title;
    const char *artist;
    const char *artwork;
    double duration;
};

constexpr std::array songs{
    Track{"Low Tide", "The Harbor Lights", "CoastLight", 201},
    Track{"Everything the Mountain Said Before the Snow", "Alder & Pine", "MountainsLight", 254},
    Track{"Last Bus Home", "Ana Verano", "SunsetLight", 187},
};
constexpr Track podcast{"Episode 12: How Glass Is Made", "Slow Science", "WavesDark", 2843};
constexpr Track radio{"Night Shift", "Radio Austral", "WavesLight", std::numeric_limits<double>::infinity()};

std::shared_ptr<Label> makeLabel(double size, FontWeight weight, std::string text) {
    const auto label = std::make_shared<Label>();
    label->setFont(Font::systemFont(size, weight));
    label->setTextColor(Color::white());
    label->setTextAlignment(TextAlignment::Center);
    label->setText(std::move(text));
    return label;
}

class LockScreen final : public View {
    public:
    void install() {
        setClipsToBounds(true);
        setOverrideUserInterfaceStyle(UserInterfaceStyle::Dark);
        wallpaper_ = std::make_shared<GalleryWallpaperView>(GalleryWallpaper::Mountains);
        artwork_ = std::make_shared<View>();
        date_ = makeLabel(20, FontWeight::Semibold, "Saturday, December 26");
        clock_ = makeLabel(96, FontWeight::Semibold, "9:41");
        line_ = makeLabel(17, FontWeight::Semibold, "9:41   Sat Dec 26");
        line_->setAlpha(0);
        for (const auto &view :
             std::initializer_list<std::shared_ptr<View>>{wallpaper_, artwork_, date_, clock_, line_}) {
            addSubview(view);
        }
        artwork_->setUserInteractionEnabled(true);

        const std::weak_ptr<LockScreen> weak = std::static_pointer_cast<LockScreen>(shared_from_this());
        player_ = NowPlayingView::create();
        player_->setArtworkContainer(artwork_);
        player_->setRoutePicker(makeDemoRoutePicker(routePickerDemoSamples().front(), [](const AudioRoute &) {
        }));
        player_->setArtworkExpansionHandler([weak](bool expanded) {
            if (const auto view = weak.lock()) {
                // The clock and its line are in the same place, one after the other.
                View::animate(0.15, expanded ? 0 : 0.2, {}, [&] {
                    view->date_->setAlpha(expanded ? 0 : 1);
                    view->clock_->setAlpha(expanded ? 0 : 1);
                });
                View::animate(0.15, expanded ? 0.2 : 0, {}, [&] { view->line_->setAlpha(expanded ? 1 : 0); });
            }
        });
        player_->setClearHandler([weak] {
            if (const auto view = weak.lock()) {
                view->media_->pause();
                view->again_->setHidden(false);
                Animation::easeInOut(0.25).perform([&] { view->again_->setAlpha(1); });
            }
        });
        addSubview(player_);

        again_ = std::make_shared<VisualEffectView>(GlassEffect::effectWithStyle(GlassEffectStyle::Clear));
        again_->setContinuousCornerRadius(22);
        again_->setHidden(true);
        again_->setAlpha(0);
        const auto button = std::make_shared<Button>();
        button->setTitle("Play Again", ControlState::Normal);
        button->setTitleColor(Color::white(), ControlState::Normal);
        button->setAction([weak](auto) {
            if (const auto view = weak.lock()) {
                view->again_->setHidden(true);
                view->again_->setAlpha(0);
                view->player_->setHidden(false);
                view->media_->play();
            }
        });
        button->setFrame({0, 0, 130, 44});
        again_->contentView()->addSubview(button);
        addSubview(again_);

        for (size_t index = 0; index < corners_.size(); ++index) {
            const auto effect = GlassEffect::effectWithStyle(GlassEffectStyle::Clear);
            effect->setInteractive(true);
            const auto &corner = corners_[index] = std::make_shared<VisualEffectView>(effect);
            corner->setContinuousCornerRadius(cornerSide / 2);
            const auto symbol = std::make_shared<Button>();
            symbol->setImage(
                Image::systemNamed(
                    index == 0 ? "flashlight.off.fill" : "camera.fill",
                    ImageSymbolConfiguration::withPointSize(22)
                ),
                ControlState::Normal
            );
            symbol->setTintColor(Color::white());
            symbol->setFrame({0, 0, cornerSide, cornerSide});
            corner->contentView()->addSubview(symbol);
            addSubview(corner);
        }
        kinds_ = std::make_shared<SegmentedControl>();
        for (const auto *name : {"Song", "Podcast", "Radio"}) {
            kinds_->insertSegment({name}, kinds_->numberOfSegments());
        }
        kinds_->setSelectedSegmentIndex(0);
        kinds_->setAction([weak](auto) {
            if (const auto view = weak.lock()) {
                view->show(true);
            }
        });
        addSubview(kinds_);
        show(false);
        media_->seek(48);
    }

    protected:
    void layoutSubviews() override {
        const auto size = bounds().size;
        const auto safe = safeAreaInsets();
        const double width = std::max(0.0, std::min(size.width - safe.left - safe.right, 402.0) - 28);
        const double middle = safe.left + (size.width - safe.left - safe.right) / 2;
        wallpaper_->setFrame({0, 0, size.width, size.height});
        artwork_->setFrame({0, 0, size.width, size.height});
        date_->setFrame({middle - 180, safe.top + 14, 360, 26});
        clock_->setFrame({middle - 180, safe.top + 32, 360, 116});
        line_->setFrame({middle - 180, safe.top + 14, 360, 22});
        const double cornersY = size.height - std::max(safe.bottom, 20.0) - 22 - cornerSide;
        const double left = middle - width / 2;
        corners_[0]->setFrame({left + 32, cornersY, cornerSide, cornerSide});
        corners_[1]->setFrame({left + width - 32 - cornerSide, cornersY, cornerSide, cornerSide});
        kinds_->setFrame({middle - 93, cornersY + (cornerSide - 32) / 2, 186, 32});
        const double height = player_->sizeThatFits({width, size.height}).height;
        player_->setFrame({left, cornersY - 20 - height, width, height});
        again_->setFrame({middle - 65, cornersY - 20 - 44, 130, 44});
    }

    private:
    static constexpr double cornerSide = 58;

    void show(bool plays) {
        const size_t kind = kinds_->selectedSegmentIndex().value_or(0);
        const auto &track = kind == 0 ? songs.at(song_) : kind == 1 ? podcast : radio;
        const auto bundle = galleryResourceBundle();
        media_ = std::make_shared<DemoPlayer>(track.duration);
        player_->setPlayer(media_);
        player_->setNowPlaying(
            bundle ? Image::named(std::string("Wallpapers/") + track.artwork, *bundle) : nullptr,
            track.title,
            track.artist
        );
        // A station has nothing before nor after it.
        const std::weak_ptr<LockScreen> weak = std::static_pointer_cast<LockScreen>(shared_from_this());
        player_->setTrackHandler(kind != 0 ? std::function<void(bool)>() : [weak](bool next) {
            if (const auto view = weak.lock()) {
                view->song_ = (view->song_ + (next ? 1 : songs.size() - 1)) % songs.size();
                view->show(true);
            }
        });
        player_->setSkipInterval(kind == 1 ? std::optional(15) : std::nullopt);
        player_->setFavorite(false);
        player_->setFavoriteHandler(kind == 0 ? [](bool) {} : std::function<void(bool)>());
        player_->setShowsVolume(kind == 0);
        if (plays) {
            media_->play();
        }
    }

    size_t song_ = 0;
    std::shared_ptr<DemoPlayer> media_;
    std::shared_ptr<GalleryWallpaperView> wallpaper_;
    std::shared_ptr<View> artwork_;
    std::shared_ptr<Label> date_;
    std::shared_ptr<Label> clock_;
    std::shared_ptr<Label> line_;
    std::shared_ptr<NowPlayingView> player_;
    std::shared_ptr<VisualEffectView> again_;
    std::array<std::shared_ptr<VisualEffectView>, 2> corners_;
    std::shared_ptr<SegmentedControl> kinds_;
};
} // namespace

std::shared_ptr<ViewController> makeNowPlayingDemo() {
    const auto view = std::make_shared<LockScreen>();
    view->install();
    auto controller = std::make_shared<ViewController>();
    controller->setView(view);
    return controller;
}
