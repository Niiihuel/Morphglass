//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Tests/Support/TestMediaPlayer.h"
#include "Morphglass/Controllers/PlayerViewController/PlayerViewController.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Source/Views/PlayerView/Internal/PlayerControls.h"
#include <algorithm>
#include <functional>
#include <iostream>
#include <limits>
#include <thread>

namespace {
using namespace morphglass;
using namespace morphglass::testing;
using detail::player::SymbolButton;
using detail::player::timeText;

struct Fixture : ComponentScene {
    std::shared_ptr<Media> media = std::make_shared<Media>();
    std::shared_ptr<PlayerView> player;

    explicit Fixture(lightmorph::Size size = {402, 874}, bool desktop = false) : ComponentScene(size) {
        if (desktop) {
            auto traits = scene->traitCollection();
            traits.userInterfaceIdiom = UserInterfaceIdiom::Mac;
            traits.horizontalSizeClass = UserInterfaceSizeClass::Regular;
            scene->setTraitCollection(traits);
        }
        player = PlayerView::create(media);
        root->view()->addSubview(player);
        player->setFrame({0, 324, 402, 226});
        advance();
    }

    std::shared_ptr<SymbolButton> button(std::string_view symbol, std::shared_ptr<View> in = nullptr) const {
        for (const auto &button : all<SymbolButton>(in ? in : player)) {
            if (button->symbol() == symbol) {
                return button;
            }
        }
        return nullptr;
    }

    lightmorph::Rect frame(const std::shared_ptr<View> &view) const {
        const auto start = view->convertPointToView({0, 0}, window).value();
        return {start.x, start.y, view->bounds().size.width, view->bounds().size.height};
    }
};

struct Picture final : lightmorph::ImageSource {
    lightmorph::Size pixelSize() const override {
        return {3840, 2160};
    }

    bool rasterize(size_t, size_t, lightmorph::Size, std::vector<uint8_t> &) const override {
        return false;
    }
};

void times() {
    require(timeText(43.9, 120) == "0:43", "A short time is wrong");
    require(timeText(60, 600) == "01:00", "The time of a long video has no zero before it");
    require(timeText(540, 600, true) == "\u221209:00", "What is left does not begin with a minus sign");
    require(timeText(3723, 7200) == "1:02:03", "A time with hours is wrong");
    require(timeText(std::numeric_limits<double>::infinity(), 0) == "0:00", "An unknown time is not zero");
}

// Where AVPlayerViewController has them in a page of an iPhone.
void layout() {
    Fixture f;
    const auto play = f.frame(f.button("play.fill")->superview()->superview());
    require(
        near(play.origin.x, 165) && near(play.origin.y, 401) && near(play.size.width, 72),
        "The play button is not in the middle"
    );
    const auto back = f.frame(f.button("gobackward.10"));
    require(
        near(back.origin.x, 77.2, 0.2) && near(back.size.width, 52), "The skip button is out of its place"
    );
    const auto bar = all<Slider>(f.player).at(0);
    const auto timeline = f.frame(bar);
    require(near(timeline.origin.x, 52.3, 1.5), "The timeline does not start beside the time");
    // The time that is left is narrower in the typeface of Windows.
    require(
        near(timeline.origin.x + timeline.size.width, 310.7, 6), "The timeline does not end beside the time"
    );
    require(near(bar->value(), 1.0 / 3), "The timeline is not at the time");
    require(!f.button("airplay.video") && !f.button("pip.enter"), "There are buttons that do nothing");
}

void playing() {
    Fixture f;
    f.tap(f.centerOf(f.button("play.fill")));
    require(f.media->playing && f.button("pause.fill"), "It does not play");
    f.media->time = 60;
    f.advance();
    require(near(all<Slider>(f.player).at(0)->value(), 0.5), "The timeline does not follow it");
    f.tap(f.centerOf(f.button("goforward.10")));
    require(near(f.media->time, 70), "It does not skip");
    f.tap(f.centerOf(f.button("gobackward.10")));
    require(near(f.media->time, 60), "It does not skip back");
    f.advance(2);
    require(f.player->showsControls(), "The controls leave too soon");
    f.advance(2);
    require(!f.player->showsControls(), "The controls stay while it plays");
    // They do not take the touch any more, and it brings them back.
    f.tap(f.player->center());
    require(f.media->playing && f.player->showsControls(), "A tap does not bring the controls");
    f.tap({30, 440});
    require(!f.player->showsControls(), "A tap does not take the controls away");
    f.tap({30, 440});
    f.media->pause();
    f.advance(6);
    require(f.player->showsControls(), "The controls leave while it is paused");
}

void readers() {
    Fixture f;
    auto traits = f.scene->traitCollection();
    traits.accessibilityVoiceOverEnabled = true;
    f.scene->setTraitCollection(traits);
    f.media->playing = true;
    f.advance(5);
    require(f.player->showsControls(), "The controls leave although a screen reader needs them");
}

void scrubbing() {
    Fixture f;
    f.media->play();
    const auto slider = all<Slider>(f.player).at(0);
    const auto bar = f.frame(slider);
    const double y = bar.origin.y + bar.size.height / 2;
    f.send(PointerPhase::Began, {bar.origin.x + bar.size.width / 3, y});
    for (int step = 1; step <= 10; ++step) {
        f.send(PointerPhase::Moved, {bar.origin.x + bar.size.width / 3 + step * 5.0, y});
    }
    const double reached = f.media->time;
    require(reached > 50 && reached < 80, "The time does not follow the finger");
    f.advance(5);
    require(f.player->showsControls(), "The controls leave under the finger");
    f.send(PointerPhase::Ended, {bar.origin.x + bar.size.width / 3 + 50, y});
    f.advance(4);
    require(!f.player->showsControls(), "The controls stay after the finger leaves");
}

void menus() {
    Fixture f;
    require(f.button("gauge.with.needle") != nullptr, "It has no speeds");
    // A file tells its languages once it is open.
    f.media->texts = {"English", "Español"};
    f.media->words = "Hello";
    f.media->setSpeed(1);
    f.advance();
    const auto more = f.button("ellipsis");
    require(more && !f.button("gauge.with.needle"), "Two menus do not share a button in a page");
    require(more->showMenu(), "The menu does not open");
    f.media->play();
    f.advance(5);
    require(f.player->showsControls(), "The controls leave under their menu");
    more->dismissMenu();
    f.advance(5);
    require(!f.player->showsControls(), "The controls stay after their menu");
    // On, off, and the language they are in.
    const auto languages = [&] {
        return std::static_pointer_cast<Menu>(more->menu()->children().at(1))->children();
    };
    const auto choose = [&](const std::shared_ptr<MenuElement> &menu, size_t index) {
        const auto item = std::static_pointer_cast<Menu>(menu)->children().at(index);
        std::static_pointer_cast<Action>(item)->performWithSender(nullptr);
        f.advance();
    };
    require(languages().at(1)->subtitle() == "English", "It does not say the language");
    choose(languages().at(1), 1);
    require(f.media->text == 1 && languages().at(1)->subtitle() == "Español", "It does not change");
    choose(languages().at(0), 1);
    require(!f.media->text, "The subtitles are not turned off");
    choose(languages().at(0), 0);
    require(f.media->text == 1, "They are turned on in another language");
    f.advance();
    const auto labels = all<Label>(f.player);
    require(
        std::ranges::any_of(
            labels, [](const auto &label) { return !label->isHidden() && label->text() == "Hello"; }
        ),
        "The subtitles are not shown"
    );
}

// As AVPlayerViewController: a finger on the time leaves only its bar.
void holding() {
    Fixture f;
    const auto slider = all<Slider>(f.player).at(0);
    const auto button = f.button("play.fill")->superview()->superview();
    const auto bar = slider->superview()->superview();
    const auto start = f.centerOf(slider);
    f.send(PointerPhase::Began, start);
    for (int step = 1; step <= 6; ++step) {
        f.advance();
        f.send(PointerPhase::Moved, {start.x + step * 5, start.y});
    }
    f.advance(0.5);
    require(slider->isTracking(), "The finger does not hold the time");
    require(button->isHidden() && !bar->isHidden(), "There is more than the bar while it is held");
    f.advance(5);
    require(button->isHidden() && f.player->showsControls(), "They come back or leave while it is held");
    f.send(PointerPhase::Ended, {start.x + 30, start.y});
    f.advance(0.5);
    require(!button->isHidden(), "The controls do not come back");
    require(
        f.button("speaker.wave.3.fill")->superview()->superview()->isHidden(), "The volume comes with them"
    );
}

void waiting() {
    Fixture f;
    f.media->waits = true;
    f.media->seek(40);
    f.advance();
    require(all<ActivityIndicatorView>(f.player).empty(), "It turns at once");
    std::this_thread::sleep_for(std::chrono::milliseconds(520));
    f.advance();
    require(all<ActivityIndicatorView>(f.player).size() == 1, "Nothing says that it loads");
    f.media->waits = false;
    f.advance();
    require(all<ActivityIndicatorView>(f.player).empty(), "It turns after it loaded");
}

void ending() {
    Fixture f;
    f.media->play();
    f.advance(5);
    require(!f.player->showsControls(), "The controls stay while it plays");
    // It ends without a word from the player.
    f.media->playing = false;
    f.advance();
    require(f.player->showsControls(), "The controls do not come back at the end");
}

void live() {
    Fixture f;
    f.media->length = std::numeric_limits<double>::infinity();
    f.media->play();
    f.advance();
    const auto labels = all<Label>(f.player);
    require(
        std::ranges::any_of(labels, [](const auto &label) { return label->text() == "LIVE"; }),
        "It is not live"
    );
    require(!all<Slider>(f.player).at(0)->isEnabled(), "What is live has a time to go to");
    f.player->skip(10);
    require(near(f.media->time, 40), "What is live skips");
}

void fullScreen() {
    Fixture f;
    std::vector<bool> changes;
    f.player->setFullScreenHandler([&](bool full) { changes.push_back(full); });
    f.media->play();
    f.tap(f.centerOf(f.button("arrow.up.left.and.arrow.down.right")));
    f.advance(1);
    const auto shown = std::dynamic_pointer_cast<PlayerViewController>(f.root->presentedViewController());
    require(shown && f.player->isFullScreen(), "It does not fill the screen");
    const auto &screen = shown->playerView();
    require(screen->player() == f.media && f.media->playing, "The full screen does not go on with the video");
    screen->setShowsControls(true, false);
    f.advance();
    require(near(f.frame(f.button("pause.fill", screen)).size.width, 92), "Its buttons are not larger");
    // Only the one that is seen takes the pictures.
    const auto shows = [&](const std::shared_ptr<PlayerView> &player) {
        const auto views = all<ImageView>(player);
        return std::ranges::find(views, f.media->picture, &ImageView::image) != views.end();
    };
    f.media->picture = Image::fromSource(std::make_shared<Picture>());
    f.advance();
    require(shows(screen) && !shows(f.player), "The video behind the full screen has the window drawn again");
    // On its side there is room for more.
    require(f.button("speaker.wave.3.fill", screen) != nullptr, "It has no volume");
    f.tap(f.centerOf(f.button("xmark", screen)));
    f.advance(0.1);
    require(shows(f.player), "It goes back to an old picture");
    f.advance(1);
    require(!f.root->presentedViewController() && !f.player->isFullScreen(), "It does not go back");
    require(changes == std::vector<bool>{true, false}, "The app does not hear of the full screen");
    require(f.player->alpha() == 1 && !f.player->isHidden(), "Its place in the page stays empty");
}

void keys() {
    Fixture f;
    f.player->becomeFirstResponder();
    require(f.key(Key::Space) && f.media->playing, "Space does not play it");
    f.key(Key::Right);
    require(near(f.media->time, 50), "The arrow does not skip");
    f.key(Key::Down);
    require(near(f.media->loudness, 0.8 - 1.0 / 16), "The arrow does not change the volume");
    f.key(Key::Unknown, 0, "m");
    require(f.media->muted, "M does not mute it");
    require(!f.key(Key::Escape), "It takes a key that does nothing");
}

void desktop() {
    Fixture f({900, 700}, true);
    f.player->setFrame({100, 100, 640, 360});
    f.player->setControlsStyle(PlayerControlsStyle::Floating);
    f.advance();
    const auto panel = f.button("play.fill")->superview()->superview();
    auto frame = f.frame(panel);
    require(
        near(frame.origin.x, 100 + 91.5) && near(frame.origin.y, 309) && near(frame.size.width, 457),
        "The panel is not where macOS has it"
    );
    // By a part of it without buttons.
    f.drag({200, 350}, {240, 330});
    const auto moved = f.frame(panel);
    require(
        moved.origin.x > frame.origin.x + 20 && moved.origin.y < frame.origin.y - 10,
        "The panel is not dragged"
    );
    f.drag({moved.origin.x + 8, moved.origin.y + 40}, {5, 5});
    frame = f.frame(panel);
    require(near(frame.origin.x, 106) && near(frame.origin.y, 106), "The panel leaves the video");

    f.tap(f.centerOf(f.button("forward.fill")));
    require(f.media->playing && f.media->fast == 2, "It does not go faster");

    f.player->setControlsStyle(PlayerControlsStyle::Inline);
    f.advance();
    const auto bar = f.frame(f.button("pause.fill")->superview()->superview());
    require(
        near(bar.origin.x, 106) && near(bar.size.width, 628) && near(bar.origin.y + bar.size.height, 454),
        "The bar is not where macOS has it"
    );
    f.player->setControlsStyle(PlayerControlsStyle::Minimal);
    f.advance();
    require(all<SymbolButton>(f.player).size() == 1, "The smallest controls are more than a button");
    f.player->setControlsStyle(PlayerControlsStyle::None);
    f.advance();
    require(all<SymbolButton>(f.player).empty(), "It has controls without asking for them");
}

// A picture is the one of the moment the frame is seen at, and not of the moment it is made at.
// On whole points and pixels, for a display to show it by itself, and still as large as it fits.
void picturePlace() {
    Fixture f;
    f.media->picture = Image::fromSource(std::make_shared<Picture>());
    f.media->play();
    for (const double scale : {1.0, 1.25, 1.5, 5.0 / 3, 2.0, 2.625, 3.0}) {
        auto traits = f.scene->traitCollection();
        traits.displayScale = scale;
        f.scene->setTraitCollection(traits);
        for (const lightmorph::Size size :
             {lightmorph::Size{402, 874}, {1280, 800}, {1001, 563}, {1920, 1080}}) {
            f.player->setFrame({0, 0, size.width, size.height});
            f.advance();
            const auto views = all<ImageView>(f.player);
            const auto video = std::ranges::find(views, f.media->picture, &ImageView::image);
            require(video != views.end(), "The player does not show its picture");
            const auto place = f.frame(*video);
            const double fit = std::min(size.width / 3840, size.height / 2160);
            require(
                near(place.size.width, 3840 * fit, 5) && near(place.size.height, 2160 * fit, 5) &&
                    place.origin.x >= 0 && place.origin.y >= 0 &&
                    place.origin.x + place.size.width <= size.width &&
                    place.origin.y + place.size.height <= size.height,
                "The picture does not fit its view"
            );
            for (const auto &[side, end] :
                 {std::pair{place.origin.x, size.width},
                  {place.origin.y, size.height},
                  {place.origin.x + place.size.width, size.width},
                  {place.origin.y + place.size.height, size.height}}) {
                const bool canBeWhole = scale != 2.625;
                require(
                    side == end || (near(side * scale, std::round(side * scale), 1e-6) &&
                                    (!canBeWhole || side == std::round(side))),
                    "A side of the picture is between two pixels"
                );
            }
        }
    }
}

void displayTime() {
    Fixture f;
    f.media->play();
    f.scene->update({f.time + 0.01, f.time + 0.03});
    require(near(f.media->seenAt, f.time + 0.03, 1e-9), "The player does not know when its picture is seen");
}

void observers() {
    const auto media = std::make_shared<Media>();
    const auto owner = std::make_shared<int>();
    const auto other = std::make_shared<int>();
    int first = 0;
    int calls = 0;
    media->addObserver(owner, [&] { ++first; });
    media->addObserver(other, [&] { ++calls; });
    media->addObserver(owner, [&] { ++calls; });
    media->play();
    require(first == 0 && calls == 2, "Who observes a player again does it once");
}

void lifetime() {
    std::weak_ptr<PlayerView> view;
    const auto media = std::make_shared<Media>();
    {
        ComponentScene scene;
        const auto player = PlayerView::create(media);
        player->setFrame({0, 0, 400, 226});
        scene.root->view()->addSubview(player);
        media->play();
        scene.advance(0.5);
        view = player;
    }
    require(view.expired(), "The view is never freed");
    media->pause();
}
} // namespace

int main() {
    try {
        times();
        layout();
        playing();
        readers();
        scrubbing();
        menus();
        holding();
        waiting();
        ending();
        live();
        fullScreen();
        keys();
        desktop();
        picturePlace();
        displayTime();
        observers();
        lifetime();
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    std::cout << "PlayerView tests passed\n";
    return 0;
}
