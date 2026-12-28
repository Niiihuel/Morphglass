//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/ActivityIndicatorView/ActivityIndicatorView.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/PlayerView/PlayerView.h"
#include "Morphglass/Views/Slider/Slider.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include <chrono>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

namespace morphglass::detail::player {
// 0:43, 01:00 of ten minutes or more, 1:02:03. What is left of it begins with a minus sign.
std::string timeText(double seconds, double duration, bool remaining = false);

// The width for any time as long as this one, so that nothing moves while it plays.
double widestTime(const Label &label, const std::string &text);

// A symbol in a button that can turn into another one, or turn around.
class SymbolButton final : public Button {
    public:
    static std::shared_ptr<SymbolButton>
    create(std::string_view symbol, double pointSize, ImageSymbolWeight weight = ImageSymbolWeight::Medium);

    void setSymbol(std::string_view symbol);

    // The symbol's while it is pressed, in place of the button's tint.
    void setPressedColor(std::optional<Color> color) {
        pressedColor_ = std::move(color);
    }

    const std::string &symbol() const {
        return symbol_;
    }

    const std::shared_ptr<ImageView> &symbolView() const {
        return image_;
    }

    protected:
    std::string defaultAccessibilityLabel() const override;

    void layoutSubviews() override;

    void stateDidChange() override;

    private:
    std::shared_ptr<const Image> image() const;

    std::string symbol_;
    std::optional<Color> pressedColor_;
    double pointSize_ = 0;
    ImageSymbolWeight weight_ = ImageSymbolWeight::Medium;
    std::shared_ptr<ImageView> image_;
};

// What the controls of a phone and those of a desktop share: the buttons and what they do.
class PlayerControls : public View {
    public:
    explicit PlayerControls(const std::shared_ptr<PlayerView> &owner) : owner_(owner) {}

    // Makes the buttons that the player and its view have something for.
    virtual void install() = 0;

    // Follows the player.
    virtual void update();

    // A menu is open or a slider is held.
    virtual bool isBusy() const;

    // Whether the video is darker under them.
    virtual bool dims() const {
        return true;
    }

    // Nothing of the video in between takes the touches.
    std::shared_ptr<View> hitTest(lightmorph::Point point) override;

    protected:
    std::shared_ptr<PlayerView> owner() const {
        return owner_.lock();
    }

    std::shared_ptr<MediaPlayer> player() const;

    bool fillsScreen() const;

    // Counts the time until they leave again.
    void stay();

    // After `dims` changed.
    void updateDimming();

    bool isLive() const;

    // Glass whose content is buttons.
    std::shared_ptr<VisualEffectView> makeGlass(bool interactive = true);

    std::shared_ptr<SymbolButton> makeButton(
        std::string_view symbol,
        double pointSize,
        std::function<void(PlayerView &)> action = {},
        ImageSymbolWeight weight = ImageSymbolWeight::Medium
    );

    // The menu is made again when something else is chosen, here or in another view of the player.
    std::shared_ptr<SymbolButton>
    makeMenuButton(std::string_view symbol, double pointSize, std::function<std::shared_ptr<Menu>()> menu);

    // Skips, and turns its arrow around once.
    std::shared_ptr<SymbolButton>
    makeSkipButton(bool forward, int seconds, double pointSize, ImageSymbolWeight weight);

    std::shared_ptr<SymbolButton> makeFullScreenButton(double pointSize);

    std::shared_ptr<SymbolButton> makeRouteButton(double pointSize);

    std::shared_ptr<Label> makeTimeLabel(double fontSize);

    double widthOfTime(const Label &label, const std::string &text);

    // Of the time. The player follows it while it is held.
    std::shared_ptr<Slider> makeTimeline(SliderStyle style);

    std::shared_ptr<Slider> makeVolumeSlider(SliderStyle style);

    // The play button turns while the player loads, if it takes a while.
    void updateWaiting(const MediaPlayer &media);

    // Fastest first. Nested it is an item of another one.
    std::shared_ptr<Menu> speedMenu(bool nested, std::string title = {});

    // The subtitles and the languages; null if there are none. A phone turns the subtitles on and off, and
    // has their languages in a menu of their own.
    std::shared_ptr<Menu> languageMenu(bool nested, bool turnsOn);

    std::string volumeSymbol() const;

    std::shared_ptr<SymbolButton> playButton_;
    std::shared_ptr<SymbolButton> muteButton_;
    std::shared_ptr<Label> elapsed_;
    std::shared_ptr<Label> remaining_;
    std::shared_ptr<Slider> timeline_;
    std::shared_ptr<Slider> volume_;
    // The desktop's label says how long it is until it is clicked.
    bool showsRemaining_ = true;

    private:
    std::weak_ptr<PlayerView> owner_;
    std::shared_ptr<ActivityIndicatorView> spinner_;
    std::optional<std::chrono::steady_clock::time_point> waitsSince_;
    // The language they are turned on in.
    size_t lastSubtitles_ = 0;
    std::map<std::string, double> widths_;

    struct MenuButton {
        std::weak_ptr<SymbolButton> button;
        std::function<std::shared_ptr<Menu>()> menu;
    };

    bool hasOpenMenu() const;

    std::vector<MenuButton> menuButtons_;
    // What the menus say is chosen: the speed, the subtitles and the sound.
    std::tuple<double, std::optional<size_t>, std::optional<size_t>> choice_{1, std::nullopt, std::nullopt};
};

std::shared_ptr<PlayerControls> makeTouchControls(const std::shared_ptr<PlayerView> &owner);

std::shared_ptr<PlayerControls>
makeDesktopControls(const std::shared_ptr<PlayerView> &owner, PlayerControlsStyle style);
} // namespace morphglass::detail::player
