//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Tests/Support/TestMediaPlayer.h"
#include "Morphglass/Controllers/RoutePickerController/RoutePickerController.h"
#include "Morphglass/Views/BackgroundExtensionView/BackgroundExtensionView.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/NowPlayingView/NowPlayingView.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include "Morphglass/Views/WaveformView/WaveformView.h"
#include "Source/Views/PlayerView/Internal/PlayerControls.h"
#include <algorithm>
#include <iostream>
#include <limits>

namespace {
using namespace morphglass;
using namespace morphglass::testing;
using detail::player::SymbolButton;

struct Fixture : ComponentScene {
    std::shared_ptr<Media> media = std::make_shared<Media>();
    std::shared_ptr<View> behind = std::make_shared<View>();
    std::shared_ptr<NowPlayingView> card;
    double width;

    explicit Fixture(NowPlayingStyle style = NowPlayingStyle::LockScreen, double width = 374)
        : ComponentScene({402, 874}), width(width) {
        card = NowPlayingView::create(media, style);
        card->setNowPlaying(nullptr, "Title", "Artist");
        root->view()->addSubview(behind);
        root->view()->addSubview(card);
        behind->setFrame({0, 0, 402, 874});
        place();
        advance();
    }

    void place() {
        const double height = card->sizeThatFits({width, 874}).height;
        card->setFrame({14, 780 - height, width, height});
    }

    std::shared_ptr<SymbolButton> button(std::string_view symbol) const {
        for (const auto &button : all<SymbolButton>(card)) {
            if (button->symbol() == symbol) {
                return button;
            }
        }
        return nullptr;
    }

    // In the card.
    lightmorph::Rect frame(const std::shared_ptr<View> &view) const {
        const auto start = view->convertPointToView({0, 0}, card).value();
        return {start.x, start.y, view->bounds().size.width, view->bounds().size.height};
    }

    lightmorph::Point middle(const std::shared_ptr<View> &view) const {
        const auto place = frame(view);
        return {place.origin.x + place.size.width / 2, place.origin.y + place.size.height / 2};
    }
};

// The bars are as tall as what is heard, and dots without a sound or while nothing plays.
void waveformLevels() {
    ComponentScene scene({100, 100});
    const auto view = WaveformView::create();
    scene.root->view()->addSubview(view);
    view->setFrame({0, 0, 20, 20});
    WaveformView::Levels heard{0, 0.25, 0.5, 1, 7, -1};
    view->setLevelSource([&] { return heard; });
    const auto requireHeights = [&](std::array<double, WaveformView::barCount> heights) {
        scene.advance(0.1);
        for (size_t index = 0; index < heights.size(); ++index) {
            require(
                near(view->subviews().at(index)->bounds().size.height, heights[index]),
                "A bar is not as tall as what is heard"
            );
        }
    };
    requireHeights({2, 2, 2, 2, 2, 2});
    view->setPlaying(true);
    requireHeights({2, 5, 10, 20, 20, 2});
    heard = {};
    requireHeights({2, 2, 2, 2, 2, 2});
}

// Where the lock screen of iOS 27 has them, in points.
void layout() {
    Fixture f;
    f.card->setShowsVolume(true, false);
    f.place();
    f.advance();
    require(near(f.card->bounds().size.height, 197.2), "The card has another height");
    const auto play = f.middle(f.button("play.fill"));
    require(near(play.x, 187) && near(play.y, 130.7), "The play button is not in the middle");
    require(near(f.middle(f.button("forward.fill")).x - play.x, 76.4), "The arrows are out of place");
    const auto sliders = all<Slider>(f.card);
    require(near(f.middle(sliders.at(0)).y, 89.7), "The timeline is out of place");
    require(near(f.middle(sliders.at(0)).x, 187), "The timeline is not in the middle");
    require(near(f.frame(sliders.at(1)).origin.x, 38.4), "The volume is out of place");
    require(near(f.middle(sliders.at(1)).y, 171.7), "The volume is out of its row");
    f.card->setShowsVolume(false);
    f.advance(1);
    require(near(f.card->sizeThatFits({374, 0}).height, 165), "It keeps the row of the volume");
}

void playing() {
    Fixture f;
    f.tap(f.centerOf(f.button("play.fill")));
    require(f.media->playing && f.button("pause.fill"), "It does not play");
    const auto timeline = all<Slider>(f.card).at(0);
    f.media->time = 60;
    f.advance();
    require(near(timeline->value(), 0.5), "The timeline does not follow it");
    require(!f.button("forward.fill")->isEnabled(), "The arrows do nothing and do not say it");
    int track = 0;
    f.card->setTrackHandler([&](bool next) { track += next ? 1 : -1; });
    f.tap(f.centerOf(f.button("forward.fill")));
    require(track == 1, "It does not go to the next one");
    f.card->setSkipInterval(15);
    f.tap(f.centerOf(f.button("gobackward.15")));
    require(near(f.media->time, 45) && track == 1, "It does not skip back");
    f.card->setPlayer(nullptr);
    require(f.button("play.fill") && !f.button("play.fill")->isEnabled(), "It plays nothing");
}

void live() {
    Fixture f;
    f.media->length = std::numeric_limits<double>::infinity();
    f.media->play();
    f.advance();
    require(!all<Slider>(f.card).at(0)->isEnabled(), "What is live can be moved");
    bool says = false;
    for (const auto &label : all<Label>(f.card)) {
        says = says || label->text() == "LIVE";
    }
    require(says, "It does not say that it is live");
}

void favorite() {
    Fixture f;
    require(f.button("star")->isHidden() && f.button("airplay.audio")->isHidden(), "Buttons do nothing");
    std::optional<bool> told;
    f.card->setFavoriteHandler([&](bool favorite) { told = favorite; });
    f.tap(f.centerOf(f.button("star")));
    require(told == true && f.card->isFavorite() && f.button("star.fill"), "The star is not full");
    f.card->setRoutePicker(RoutePickerController::create({{"Speaker", nullptr}}));
    f.tap(f.centerOf(f.button("airplay.audio")));
    const auto picker = f.root->presentedViewController();
    require(picker != nullptr, "The outputs do not open");
    bool names = false;
    for (const auto &label : all<Label>(picker->view())) {
        names = names || label->text() == "Title";
    }
    require(names, "The outputs do not name the song");
}

void artwork() {
    Fixture f;
    f.card->setArtworkExpanded(true);
    require(!f.card->isArtworkExpanded(), "It grows into nothing");
    f.card->setArtworkContainer(f.behind);
    std::optional<bool> told;
    f.card->setArtworkExpansionHandler([&](bool expanded) { told = expanded; });
    const auto corner = f.card->convertPointToView({40, 40}, f.window).value();
    f.tap(corner);
    require(f.card->isArtworkExpanded() && told == true, "The picture does not grow");
    f.place();
    f.advance(1);
    const auto pictures = all<BackgroundExtensionView>(f.behind);
    require(pictures.size() == 1, "There is no large picture");
    require(near(pictures[0]->bounds().size.height, 874), "It does not fill what is behind");
    require(near(pictures[0]->contentView()->bounds().size.width, 402), "The picture is not as wide");
    require(near(f.card->sizeThatFits({374, 0}).height, 139), "The card keeps the small picture's room");
    f.tap({201, 300});
    require(!f.card->isArtworkExpanded() && told == false, "The picture does not go back");
    f.advance(1);
    require(all<BackgroundExtensionView>(f.behind).empty(), "The large picture stays");
    f.card->setArtworkExpanded(true);
    f.advance(1);
    f.card.reset();
    f.root->view()->subviews().back()->removeFromSuperview();
    f.advance(1);
    require(all<BackgroundExtensionView>(f.behind).empty(), "The large picture outlives the card");
}

void clearing() {
    Fixture f;
    const auto start = f.card->convertPointToView({250, 45}, f.window).value();
    const auto slide = [&](double distance) { f.drag(start, {start.x + distance, start.y}); };
    slide(-120);
    f.advance(1);
    const auto card = f.card->subviews().back();
    require(near(f.frame(card).origin.x, 0), "It slides with nothing behind");
    bool cleared = false;
    f.card->setClearHandler([&] { cleared = true; });
    slide(60);
    f.advance(1);
    // A finger that has moved as much as a pan needs to begin, and no more.
    f.send(PointerPhase::Began, start);
    for (int step = 1; step <= 6; ++step) {
        f.advance();
        f.send(PointerPhase::Moved, {start.x - step * 5, start.y});
    }
    f.advance();
    require(f.frame(card).origin.x < -10, "It does not follow a finger that begins slowly");
    f.send(PointerPhase::Moved, {start.x, start.y});
    f.send(PointerPhase::Ended, {start.x, start.y});
    f.advance(1);
    require(near(f.frame(card).origin.x, 0), "It slides to the other side");
    slide(-120);
    f.advance(1);
    require(near(f.frame(card).origin.x, -98), "It does not stay open");
    // Open, a touch only closes it.
    f.tap(f.centerOf(f.button("play.fill")));
    f.advance(1);
    require(!f.media->playing && near(f.frame(card).origin.x, 0), "A touch does not close it");
    slide(-120);
    f.advance(1);
    f.tap(f.card->convertPointToView({330, 80}, f.window).value());
    require(!cleared, "It is gone before it leaves");
    f.advance(1);
    require(cleared && f.card->isHidden(), "It does not leave");
    f.card->setHidden(false);
    f.advance();
    require(near(f.frame(card).origin.x, 0) && near(f.card->alpha(), 1), "It does not come back as it was");
}

// Where a video of iOS 27 has them, over the material of the island and with the color of the picture.
void island() {
    require(
        all<VisualEffectView>(Fixture().card).back()->effect() != nullptr, "A locked phone's has no glass"
    );
    Fixture f(NowPlayingStyle::Island, 326);
    require(all<VisualEffectView>(f.card).back()->effect() == nullptr, "It has glass of its own");
    require(near(f.card->bounds().size.height, 183), "The card has another height");
    const auto play = f.middle(f.button("play.fill"));
    require(near(play.x, 163) && near(play.y, 142), "The play button is not in the middle");
    require(near(f.middle(f.button("forward.fill")).x - play.x, 61.6), "The arrows are out of place");
    const auto isPicture = [&](const auto &view) {
        return f.frame(view) == lightmorph::Rect{20, 20, 60, 60};
    };
    require(std::ranges::any_of(all<ImageView>(f.card), isPicture), "The picture is out of place");
    const auto timeline = f.frame(all<Slider>(f.card).at(0));
    require(near(f.middle(all<Slider>(f.card).at(0)).y, 103), "The timeline is out of place");
    // The time that is left has a sign, and takes more room.
    require(
        timeline.origin.x + 3 < 326 - timeline.origin.x - timeline.size.width,
        "The timeline is far from the time"
    );

    const auto waveform = all<WaveformView>(f.card).at(0);
    f.card->setWaveformColor(Color::red());
    f.advance();
    const auto bar = waveform->subviews().at(3);
    require(
        bar->backgroundColor() == Color::red() && waveform->contentEffects().empty(),
        "The waveform has another color"
    );
    require(near(bar->bounds().size.height, 2) && !waveform->isPlaying(), "It moves and nothing plays");
    f.media->play();
    double highest = 0;
    for (int step = 0; step < 60; ++step) {
        f.advance();
        highest = std::max(highest, bar->bounds().size.height);
    }
    require(waveform->isPlaying() && highest > 10 && highest <= 20, "It does not move with the song");
    f.card->setWaveformColor(std::nullopt);
    require(bar->backgroundColor() == Color::white(), "It keeps the color");
}

// In a tile there is only room for the song and its buttons.
void fitsInATile() {
    Fixture f(NowPlayingStyle::Tile, 140);
    require(near(f.card->sizeThatFits({140, 874}).height, 140), "The tile is not square");
    f.card->setFavoriteHandler([](bool) {});
    f.advance();
    for (const auto &slider : all<Slider>(f.card)) {
        require(slider->isHidden(), "It has a slider");
    }
    require(f.button("star")->isHidden(), "It has more buttons");
    const auto back = f.middle(f.button("backward.fill"));
    const auto play = f.middle(f.button("play.fill"));
    const auto next = f.middle(f.button("forward.fill"));
    require(near(play.x, 70) && near(play.x - back.x, next.x - play.x), "The buttons are not in the middle");
    // The song that comes next sets its own handler while the last one's runs.
    int moved = 0;
    f.card->setTrackHandler([&](bool) {
        f.card->setTrackHandler([&](bool) { moved += 10; });
        ++moved;
    });
    f.button("forward.fill")->performPress();
    f.button("forward.fill")->performPress();
    require(moved == 11, "The handler cannot be changed from itself");
}
} // namespace

int main() {
    try {
        waveformLevels();
        fitsInATile();
        layout();
        playing();
        live();
        favorite();
        artwork();
        clearing();
        island();
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    std::cout << "NowPlayingView tests passed\n";
    return 0;
}
