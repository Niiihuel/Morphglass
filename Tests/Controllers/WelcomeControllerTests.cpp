//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Tests/Support/TestMediaPlayer.h"
#include "Morphglass/Controllers/WelcomeController/WelcomeController.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/Label/Label.h"
#include <iostream>

namespace {
using namespace morphglass;
using namespace morphglass::testing;

struct Fixture : ComponentScene {
    std::shared_ptr<WelcomeController> welcome;
    std::shared_ptr<View> background = std::make_shared<View>();
    int finished = 0;

    explicit Fixture(UserInterfaceIdiom idiom, std::vector<WelcomeGreeting> greetings)
        : ComponentScene(
              idiom == UserInterfaceIdiom::Mac ? lightmorph::Size{1200, 700} : lightmorph::Size{393, 852}
          ) {
        auto traits = scene->traitCollection();
        traits.userInterfaceIdiom = idiom;
        scene->setTraitCollection(traits);
        advance();
        welcome = WelcomeController::create(std::move(greetings), [this] { ++finished; });
        welcome->setBackgroundView(background);
        root->present(welcome, false);
        advance();
    }

    std::shared_ptr<Button> button() const {
        return all<Button>(welcome->view()).front();
    }

    std::shared_ptr<Label> hint() const {
        for (const auto &label : all<Label>(welcome->view())) {
            if (label->superview() == welcome->view()) {
                return label;
            }
        }
        return nullptr;
    }

    bool isGone() const {
        return !root->presentedViewController();
    }
};

const std::vector<WelcomeGreeting> one{{"welcome", "Get Started"}};
const std::vector<WelcomeGreeting> two{{"hello", "Swipe up to open"}, {"hola", "Desliza para abrir"}};

void onAMac() {
    Fixture f(UserInterfaceIdiom::Mac, one);
    require(!f.background->layer()->filters().empty(), "The background is in focus from the start");
    require(f.welcome->handwritingView()->text().empty(), "The word is there before the pen");
    f.advance(0.6);
    require(f.background->layer()->filters().empty(), "The background does not come into focus");
    f.advance(0.6);
    require(f.welcome->handwritingView()->isWriting(), "It does not write");
    require(f.button()->alpha() == 0, "The button is there before the word");
    f.advance(3.8);
    require(f.button()->alpha() == 1 && !f.button()->isHidden(), "There is no button");
    require(f.hint()->isHidden(), "A Mac is not swiped");
    require(near(f.centerOf(f.button()).y, 700 * 0.89, 1), "The button is out of its place");
    f.tap(f.centerOf(f.button()));
    f.advance(0.1);
    require(f.finished == 0, "It does not fade");
    f.advance(0.5);
    require(f.finished == 1 && f.isGone(), "The button does not go on");
}

void withTheKeyboard() {
    Fixture f(UserInterfaceIdiom::Mac, one);
    f.advance(1);
    require(f.key(Key::Return), "Return does nothing");
    f.key(Key::Return);
    f.advance(4);
    require(f.finished == 1 && f.isGone(), "Return does not go on, once");
}

void onAPhone() {
    Fixture f(UserInterfaceIdiom::Phone, two);
    f.advance(5.2);
    require(f.button()->isHidden() && f.hint()->alpha() == 1, "A phone has no button");
    require(f.hint()->text() == "Swipe up to open", "It does not say how to go on");
    // The greetings take turns.
    f.advance(3);
    require(f.welcome->handwritingView()->text() == "hola", "The next greeting does not come");
    require(f.hint()->text() == "Desliza para abrir", "What goes on is in another language");
    f.advance(3.7);
    require(f.welcome->handwritingView()->text() == "hello", "The first one does not come again");
    // Almost.
    f.send(PointerPhase::Began, {200, 700});
    for (int step = 1; step <= 10; ++step) {
        f.send(PointerPhase::Moved, {200, 700.0 - 10 * step});
        f.advance(0.05);
    }
    require(f.hint()->alpha() < 0.9, "It does not follow the finger");
    f.send(PointerPhase::Ended, {200, 600});
    f.advance(1);
    require(f.finished == 0 && f.hint()->alpha() == 1, "It does not come back");
    f.drag({200, 780}, {200, 300});
    f.advance(1);
    require(f.finished == 1 && f.isGone(), "The swipe does not go on");
}

// A narrow window of a computer is as a phone, but there is a mouse.
void underAPointer() {
    Fixture f(
        UserInterfaceIdiom::Phone, {{.text = "hi", .actionTitle = "Get Started", .swipeTitle = "Swipe"}}
    );
    f.advance(5.2);
    require(f.button()->isHidden() && f.hint()->text() == "Swipe", "A finger does not swipe it");
    f.scene->dispatchHover({{200, 300}});
    f.advance(0.1);
    require(!f.button()->isHidden() && f.hint()->isHidden(), "A pointer has no button to press");
    require(f.button()->configuration()->title == "Get Started", "The button tells to swipe");
    f.tap(f.centerOf(f.button()));
    f.advance(1);
    require(f.finished == 1 && f.isGone(), "The button does not go on");
}

void changesUnderAFinger() {
    Fixture f(UserInterfaceIdiom::Phone, two);
    f.advance(5.2);
    f.send(PointerPhase::Began, {200, 700});
    for (int step = 1; step <= 10; ++step) {
        f.send(PointerPhase::Moved, {200, 700.0 - 10 * step});
        f.advance(0.05);
    }
    const double lifted = f.centerOf(f.hint()).y;
    // It lays itself out with the next greeting, which it could not while it was lifted.
    f.advance(3);
    require(f.hint()->text() == "Desliza para abrir", "The next greeting waits for the finger");
    require(near(f.centerOf(f.hint()).y, lifted, 1), "It falls from the finger");
    f.send(PointerPhase::Moved, {200, 300});
    f.advance(0.05);
    f.send(PointerPhase::Ended, {200, 300});
    f.advance(1);
    require(f.finished == 1 && f.isGone(), "The swipe does not go on after it");
}

// The clock and the battery are over what covers the screen, which may be darker than the system.
void overTheStatusBar() {
    Fixture f(UserInterfaceIdiom::Phone, one);
    auto traits = f.scene->traitCollection();
    traits.userInterfaceStyle = UserInterfaceStyle::Light;
    f.scene->setTraitCollection(traits);
    int updates = 0;
    f.scene->setStatusBarAppearanceHandler([&] { ++updates; });
    require(f.scene->preferredStatusBarStyle() == StatusBarStyle::Default, "It is not the system's");
    f.welcome->setOverrideUserInterfaceStyle(UserInterfaceStyle::Dark);
    require(f.scene->preferredStatusBarStyle() == StatusBarStyle::LightContent, "It is dark on a dark page");
    f.root->dismiss(false);
    f.advance();
    require(updates > 0, "Nobody is told when the page leaves");
    require(f.scene->preferredStatusBarStyle() == StatusBarStyle::Default, "It stays light without the page");
    const auto sheet = std::make_shared<ViewController>();
    sheet->setModalPresentationStyle(PresentationStyle::FormSheet);
    sheet->setOverrideUserInterfaceStyle(UserInterfaceStyle::Dark);
    updates = 0;
    f.root->present(sheet, false);
    f.advance();
    require(updates > 0, "Nobody is told when a page comes");
    require(
        f.scene->preferredStatusBarStyle() == StatusBarStyle::Default,
        "A sheet changes what it does not cover"
    );
}
} // namespace

int main() {
    try {
        onAMac();
        withTheKeyboard();
        onAPhone();
        underAPointer();
        changesUnderAFinger();
        overTheStatusBar();
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    std::cout << "WelcomeController tests passed\n";
}
