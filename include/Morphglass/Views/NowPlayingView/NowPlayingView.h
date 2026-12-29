//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Colors/Color.h"
#include "Morphglass/Images/Image.h"
#include "Morphglass/Media/MediaPlayer/MediaPlayer.h"
#include "Morphglass/Views/View/View.h"
#include "Morphglass/Views/WaveformView/WaveformView.h"
#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <string>

namespace morphglass {
class BackgroundExtensionView;
class Button;
class ImageView;
class Label;
class PanGestureRecognizer;
class RoutePickerController;
class Slider;
class TapGestureRecognizer;
class VisualEffectView;

namespace detail::nowPlaying {
class MarqueeLabel;
} // namespace detail::nowPlaying

namespace detail::player {
class SymbolButton;
} // namespace detail::player

enum class NowPlayingStyle : uint8_t {
    LockScreen,
    // Open in the island: closer together, and without glass of its own, since the island is what it is made
    // of.
    Island,
    // In a tile of a control center, whose glass is not its own either: the picture, the texts and the
    // buttons of the song.
    Tile
};

// The song that plays, as a phone shows it while it is locked: a card of clear glass with its picture, the
// time and the buttons. It is as tall as `sizeThatFits` says, over anything.
class NowPlayingView final : public View {
    public:
    static std::shared_ptr<NowPlayingView> create(
        std::shared_ptr<MediaPlayer> player = nullptr, NowPlayingStyle style = NowPlayingStyle::LockScreen
    );

    ~NowPlayingView() override;

    const std::shared_ptr<MediaPlayer> &player() const {
        return player_;
    }

    void setPlayer(std::shared_ptr<MediaPlayer> player);

    void setNowPlaying(std::shared_ptr<const Image> artwork, std::string title, std::string artist);

    // How strong the artist is beside the title: each style has its own, and what is behind may need another.
    void setArtistOpacity(float opacity);

    // A color of the picture, as the island has it. Without one it is as the glass has it.
    void setWaveformColor(std::optional<Color> color);

    // What is heard, for its waveform. Without one it moves on its own.
    void setWaveformLevelSource(std::function<WaveformView::Levels()> source);

    // Called by the double arrows, which are dim without it.
    void setTrackHandler(std::function<void(bool next)> handler);

    // For what is spoken: buttons that skip 10 or 15 seconds, instead of the double arrows.
    std::optional<int> skipInterval() const {
        return skipInterval_;
    }

    void setSkipInterval(std::optional<int> seconds);

    // Whether the star is full. There is a star only with a handler, which is told what it turns into.
    bool isFavorite() const {
        return favorite_;
    }

    void setFavorite(bool favorite);

    void setFavoriteHandler(std::function<void(bool favorite)> handler);

    // What the last button presents. There is no button without it.
    void setRoutePicker(std::shared_ptr<RoutePickerController> picker);

    bool showsVolume() const {
        return showsVolume_;
    }

    void setShowsVolume(bool shows, bool animated = true);

    // The view behind this one that the picture fills when it is touched, in the middle of what this one
    // leaves above it, with its edges going on around it. Without it the picture does nothing.
    void setArtworkContainer(const std::shared_ptr<View> &container);

    bool isArtworkExpanded() const {
        return expanded_;
    }

    void setArtworkExpanded(bool expanded, bool animated = true);

    // Called within the animation, for what else has to make room.
    void setArtworkExpansionHandler(std::function<void(bool expanded)> handler);

    // With it, the card slides to the left and uncovers a button that takes it away. Called when it is gone.
    void setClearHandler(std::function<void()> handler);

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override;

    std::shared_ptr<View> hitTest(lightmorph::Point point) override;

    protected:
    void layoutSubviews() override;

    void didMoveToWindow() override;

    bool advanceAnimations(double timestamp) override;

    private:
    void install();

    void update();

    void updateButtons();

    void presentRoutes();

    void placeArtwork(bool expanded);

    void toggleArtwork();

    void panned(PanGestureRecognizer &recognizer);

    void slide(double offset);

    void close();

    void clear();

    NowPlayingStyle style_ = NowPlayingStyle::LockScreen;
    std::shared_ptr<MediaPlayer> player_;
    std::optional<int> skipInterval_;
    bool favorite_ = false;
    bool showsVolume_ = false;
    bool expanded_ = false;
    // How far the card is to the left, and was when the finger began.
    double offset_ = 0;
    double panStart_ = 0;
    double elapsedWidth_ = 0;
    double timeWidth_ = 0;
    std::string longestTime_;

    std::function<void(bool)> trackHandler_;
    std::function<void(bool)> favoriteHandler_;
    std::function<void(bool)> expansionHandler_;
    std::function<void()> clearHandler_;
    std::shared_ptr<RoutePickerController> routePicker_;
    std::weak_ptr<View> container_;
    std::shared_ptr<BackgroundExtensionView> backdrop_;
    std::array<std::shared_ptr<View>, 4> softEdges_;

    std::shared_ptr<VisualEffectView> card_;
    std::shared_ptr<VisualEffectView> clearGlass_;
    std::shared_ptr<Button> clearButton_;
    std::shared_ptr<ImageView> artwork_;
    std::shared_ptr<detail::nowPlaying::MarqueeLabel> title_;
    std::shared_ptr<detail::nowPlaying::MarqueeLabel> artist_;
    std::shared_ptr<WaveformView> waveform_;
    std::shared_ptr<Label> elapsed_;
    std::shared_ptr<Label> remaining_;
    std::shared_ptr<Slider> timeline_;
    std::shared_ptr<detail::player::SymbolButton> favoriteButton_;
    std::shared_ptr<detail::player::SymbolButton> backward_;
    std::shared_ptr<detail::player::SymbolButton> playButton_;
    std::shared_ptr<detail::player::SymbolButton> forward_;
    std::shared_ptr<detail::player::SymbolButton> routeButton_;
    std::shared_ptr<ImageView> quiet_;
    std::shared_ptr<ImageView> loud_;
    std::shared_ptr<Slider> volume_;
    std::shared_ptr<PanGestureRecognizer> pan_;
    std::shared_ptr<TapGestureRecognizer> closeTap_;
};
} // namespace morphglass
