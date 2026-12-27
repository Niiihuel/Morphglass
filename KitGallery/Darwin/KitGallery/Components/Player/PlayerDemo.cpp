//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/Player/PlayerDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/RoutePicker/RoutePickerDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Wallpaper/GalleryWallpaper.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/PlayerView/PlayerView.h"
#include "Morphglass/Views/SegmentedControl/SegmentedControl.h"
#include <algorithm>
#include <array>
#include <chrono>

using namespace morphglass;

namespace {
constexpr std::array wallpapers{
    GalleryWallpaper::Coast, GalleryWallpaper::Mountains, GalleryWallpaper::Sunset, GalleryWallpaper::Waves
};
constexpr std::array<const char *, wallpapers.size()> files{
    "CoastLight", "MountainsLight", "SunsetLight", "WavesDark"
};

// An app's own player: anything that has a picture for each time can be one.
class PhotographsPlayer final : public MediaPlayer {
    public:
    PhotographsPlayer() {
        if (const auto bundle = galleryResourceBundle()) {
            for (const auto *file : files) {
                pictures_.push_back(Image::named(std::string("Wallpapers/") + file, *bundle));
            }
        }
    }

    double duration() const override {
        return length * wallpapers.size();
    }

    double currentTime() const override {
        const std::chrono::duration<double> passed = std::chrono::steady_clock::now() - since_;
        return std::min(duration(), time_ + (playing_ ? passed.count() * speed_ : 0));
    }

    void seek(double time) override {
        time_ = std::clamp(time, 0.0, duration());
        since_ = std::chrono::steady_clock::now();
        didChange();
    }

    bool isPlaying() const override {
        return playing_ && currentTime() < duration();
    }

    void play() override {
        hold();
        playing_ = true;
        didChange();
    }

    void pause() override {
        hold();
        playing_ = false;
        didChange();
    }

    double speed() const override {
        return speed_;
    }

    void setSpeed(double speed) override {
        hold();
        speed_ = speed;
        didChange();
    }

    double volume() const override {
        return volume_;
    }

    void setVolume(double volume) override {
        volume_ = volume;
        didChange();
    }

    bool isMuted() const override {
        return muted_;
    }

    void setMuted(bool muted) override {
        muted_ = muted;
        didChange();
    }

    std::shared_ptr<const Image> frame() const override {
        return pictures_.empty() ? nullptr : pictures_[index()];
    }

    std::vector<std::string> subtitles() const override {
        return {"English", "Español"};
    }

    std::optional<size_t> selectedSubtitles() const override {
        return subtitles_;
    }

    void selectSubtitles(std::optional<size_t> index) override {
        subtitles_ = index;
        didChange();
    }

    std::string subtitleText() const override {
        static constexpr std::array<std::array<const char *, wallpapers.size()>, 2> texts{
            {{"The coast", "The mountains", "The sunset", "The waves"},
             {"La costa", "Las montañas", "El atardecer", "Las olas"}}
        };
        return subtitles_ ? texts[*subtitles_][index()] : "";
    }

    private:
    static constexpr double length = 30;

    size_t index() const {
        return std::min(wallpapers.size() - 1, static_cast<size_t>(currentTime() / length));
    }

    // The time goes on from here with what changes.
    void hold() {
        time_ = currentTime();
        since_ = std::chrono::steady_clock::now();
    }

    std::vector<std::shared_ptr<const Image>> pictures_;
    double time_ = 42;
    double speed_ = 1;
    double volume_ = 0.8;
    bool playing_ = false;
    bool muted_ = false;
    std::optional<size_t> subtitles_;
    std::chrono::steady_clock::time_point since_ = std::chrono::steady_clock::now();
};

std::function<std::shared_ptr<MediaPlayer>()> &demoMedia() {
    static std::function<std::shared_ptr<MediaPlayer>()> make;
    return make;
}

class PlayerDemoView final : public View {
    public:
    void install() {
        setBackgroundColor(Color::systemBackground());
        const auto &media = demoMedia();
        player_ = PlayerView::create(media ? media() : std::make_shared<PhotographsPlayer>());
        // The photographs are not as wide as a video. On the whole screen they are seen whole.
        player_->setFillsBounds(!media);
        player_->setRoutePicker(makeDemoRoutePicker(routePickerDemoSamples().front(), [](const AudioRoute &) {
        }));
        const std::weak_ptr<Label> note = note_ = std::make_shared<Label>();
        note_->setTextColor(Color::secondaryLabel());
        note_->setTextAlignment(TextAlignment::Center);
        note_->setFont(Font::systemFont(13));
        player_->setPictureInPictureHandler([note] {
            if (const auto label = note.lock()) {
                label->setText("Picture in Picture belongs to the app or its platform");
            }
        });
        styles_ = std::make_shared<SegmentedControl>();
        for (const auto *name : {"Inline", "Floating", "Minimal"}) {
            styles_->insertSegment({name}, styles_->numberOfSegments());
        }
        styles_->setSelectedSegmentIndex(0);
        const std::weak_ptr<PlayerView> player = player_;
        const std::weak_ptr<SegmentedControl> styles = styles_;
        styles_->setAction([player, styles](auto) {
            static constexpr std::array choices{
                PlayerControlsStyle::Inline, PlayerControlsStyle::Floating, PlayerControlsStyle::Minimal
            };
            const auto view = player.lock();
            const auto control = styles.lock();
            if (view && control && control->selectedSegmentIndex()) {
                view->setControlsStyle(choices.at(*control->selectedSegmentIndex()));
            }
        });
        addSubview(player_);
        addSubview(styles_);
        addSubview(note_);
    }

    protected:
    void layoutSubviews() override {
        const auto size = bounds().size;
        const auto safe = safeAreaInsets();
        const double room = size.height - safe.top - safe.bottom - 100;
        // From one edge to the other of a phone, as a video in an article.
        const double across = size.width - safe.left - safe.right;
        const double width =
            std::max(0.0, std::min({across < 600 ? across : across - 40, 960.0, room * 16 / 9}));
        const double height = width * 9 / 16;
        const double x = safe.left + (across - width) / 2;
        const double y = safe.top + std::max(20.0, (room - height) / 2);
        player_->setFrame({x, y, width, height});
        // The style is the desktop's.
        styles_->setHidden(traitCollection().userInterfaceIdiom != UserInterfaceIdiom::Mac);
        styles_->setFrame({safe.left + (across - 280) / 2, y + height + 20, 280, 32});
        note_->setFrame({safe.left, y + height + 62, across, 20});
    }

    void traitCollectionDidChange(const TraitCollection &previous) override {
        View::traitCollectionDidChange(previous);
        setNeedsLayout();
    }

    private:
    std::shared_ptr<PlayerView> player_;
    std::shared_ptr<SegmentedControl> styles_;
    std::shared_ptr<Label> note_;
};
} // namespace

void setPlayerDemoMedia(std::function<std::shared_ptr<MediaPlayer>()> make) {
    demoMedia() = std::move(make);
}

std::shared_ptr<ViewController> makePlayerDemo() {
    const auto view = std::make_shared<PlayerDemoView>();
    view->install();
    auto controller = std::make_shared<ViewController>();
    controller->setView(view);
    return controller;
}
