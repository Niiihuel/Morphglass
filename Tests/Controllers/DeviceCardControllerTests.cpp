//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Tests/Support/TestMediaPlayer.h"
#include "Morphglass/Controllers/DeviceCardController/DeviceCardController.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/Label/Label.h"
#include <iostream>

namespace {
using namespace morphglass;
using namespace morphglass::testing;

struct Picture final : View {
    lightmorph::Size size;

    explicit Picture(lightmorph::Size size) : size(size) {}

    lightmorph::Size sizeThatFits(lightmorph::Size) const override {
        return size;
    }
};

struct Fixture : ComponentScene {
    std::shared_ptr<DeviceCardController> card;

    explicit Fixture(DeviceCard content, lightmorph::Size size = {402, 874}) : ComponentScene(size) {
        if (size.width > 700) {
            becomePad();
        }
        card = DeviceCardController::create(std::move(content));
        root->present(card, true);
        advance(1);
    }

    lightmorph::Rect frame(const std::shared_ptr<View> &view) const {
        const auto start = view->convertPointToView({0, 0}, window).value();
        return {start.x, start.y, view->bounds().size.width, view->bounds().size.height};
    }

    std::shared_ptr<Label> label(const std::string &text) const {
        for (const auto &label : all<Label>(card->view())) {
            if (label->text() == text) {
                return label;
            }
        }
        return nullptr;
    }
};

const std::string message =
    "Three lines of small letters that say what connecting it means, long enough to "
    "need all of them in the width that a phone leaves between the margins of a card.";

// Where iOS 27 has them in its card for AirPods, in points.
void connecting() {
    int connected = 0;
    const auto picture = std::make_shared<Picture>(lightmorph::Size{414, 356});
    Fixture f(
        {.name = "AirPods Pro",
         .picture = picture,
         .message = message,
         .actionTitle = "Connect",
         .action = [&] { ++connected; }}
    );
    const auto card = f.frame(f.card->view());
    require(near(card.origin.x, 6) && near(card.size.width, 390), "The card is not as wide");
    require(near(card.origin.y + card.size.height, 868), "It is not at the bottom");
    require(near(card.size.height, 425, 3), "It is not as tall");
    const auto shown = f.frame(picture);
    require(near(shown.size.width, 207, 0.5) && near(shown.size.height, 178), "The picture does not fit");
    require(near(shown.origin.y + 89 - card.origin.y, 181, 3), "The picture is out of its place");
    f.tap(f.centerOf(f.label("Connect")));
    require(connected == 1, "Its button does nothing");

    // The levels take the place of the button, and the picture stays.
    f.card->setCard(
        {.name = "AirPods Pro",
         .picture = picture,
         .parts = {{.name = "Left", .batteryLevel = 0.934}, {.name = "Case", .batteryLevel = 0.5}}}
    );
    f.advance(1.0 / 60);
    require(near(f.frame(f.card->view()).size.height, card.size.height, 4), "The card jumps to its height");
    f.advance(1);
    require(!f.label("Connect") && !f.label(message), "What it no longer has stays");
    require(f.label("93%") && f.label("Case") && picture->alpha() == 1, "It does not tell the levels");
    const auto after = f.frame(f.card->view());
    require(after.size.height < card.size.height - 40, "The card does not shrink");
    require(near(after.origin.y + after.size.height, 868), "It leaves the bottom");
    require(picture->superview() == f.card->view(), "The picture is another one");
    // What came back before it had gone does not go.
    f.card->setCard({.name = "AirPods Pro"});
    f.advance(0.05);
    f.card->setCard({.name = "AirPods Pro", .picture = picture});
    f.advance(1);
    require(
        picture->superview() == f.card->view() && picture->alpha() == 1, "A picture that returned is gone"
    );
}

void parts() {
    const auto buds = std::make_shared<Picture>(lightmorph::Size{300, 200});
    const auto box = std::make_shared<Picture>(lightmorph::Size{0, 0});
    Fixture f(
        {.name = "Earbuds",
         .parts = {
             {.picture = buds, .batteryLevel = 1.7, .isCharging = true}, {.picture = box, .batteryLevel = -1}
         }}
    );
    require(near(f.frame(buds).origin.x + f.frame(buds).size.width / 2, 120), "The first is out of place");
    require(near(f.frame(box).origin.x + f.frame(box).size.width / 2, 282), "The second is out of place");
    require(near(f.frame(buds).size.width, 142), "A picture does not fit");
    require(f.frame(box).size.height > 100, "A view without a size does not fill its place");
    require(f.label("100%") && f.label("0%"), "A level is not between nothing and all");
}

// A phone on its side is not as tall as the card: the picture gives what is missing.
void sideways() {
    const auto picture = std::make_shared<Picture>(lightmorph::Size{414, 356});
    Fixture f(
        {.name = "AirPods Pro",
         .picture = picture,
         .message = message,
         .actionTitle = "Connect",
         .action = [] {}},
        {600, 402}
    );
    const auto card = f.frame(f.card->view());
    require(near(card.origin.y, 6) && near(card.size.height, 390), "The card does not fit the screen");
    const auto shown = f.frame(picture);
    require(shown.size.height > 130 && shown.size.height < 150, "The picture does not give the room");
    const auto button = f.label("Connect");
    require(near(f.centerOf(button).y, card.origin.y + card.size.height - 34 - 25.5, 1), "The button is cut");
    require(
        shown.origin.y + shown.size.height < f.frame(f.label(message)).origin.y, "The text is on the picture"
    );
}

void closing() {
    const DeviceCard content{.name = "Earbuds", .parts = {{.batteryLevel = 0.5}}};
    {
        Fixture f(content);
        const auto card = f.frame(f.card->view());
        const lightmorph::Point hold{201, card.origin.y + 60};
        f.drag(hold, {201, hold.y + 40});
        f.advance(1);
        require(f.root->presentedViewController() == f.card, "A short drag closes it");
        require(near(f.frame(f.card->view()).origin.y, card.origin.y), "It does not go back to its place");
        f.drag(hold, {201, hold.y + 260});
        f.advance(1);
        require(!f.root->presentedViewController(), "A long drag does not close it");
    }
    {
        Fixture f(content);
        f.tap({201, 100});
        f.advance(1);
        require(!f.root->presentedViewController(), "A tap outside does not close it");
        f.root->present(f.card, true);
        f.advance(1);
        const auto card = f.frame(f.card->view());
        f.tap({card.origin.x + card.size.width - 43, card.origin.y + 43});
        f.advance(1);
        require(!f.root->presentedViewController(), "Its button does not close it");
        f.card->view()->setSemanticContentAttribute(SemanticContentAttribute::ForceRightToLeft);
        f.root->present(f.card, true);
        f.advance(1);
        f.tap({card.origin.x + 43, card.origin.y + 43});
        f.advance(1);
        require(!f.root->presentedViewController(), "From right to left its button is not on the other side");
    }
    {
        Fixture f(content, {1000, 700});
        const auto card = f.frame(f.card->view());
        require(
            near(card.size.width, 400) && near(card.origin.x, 300), "It is not in the middle of a tablet"
        );
        require(near(card.origin.y + card.size.height / 2, 350), "It is not halfway");
    }
}

// As the system's own card on iOS 26: from as far below as the screen is high, and back.
void moving() {
    Fixture f({.name = "Earbuds", .parts = {{.batteryLevel = 0.5}}});
    const double place = f.frame(f.card->view()).origin.y;
    const auto moved = [&] { return (f.frame(f.card->view()).origin.y - place) / 874; };
    f.card->dismiss(true);
    f.advance(0.11);
    require(near(moved(), 0.6, 0.12), "It does not leave as the system's");
    f.advance(1);
    f.root->present(f.card, true);
    f.advance(0.11);
    require(near(moved(), 0.4, 0.12), "It does not come as the system's");
    f.advance(0.4);
    require(near(moved(), 0, 0.005), "It comes late");
}
} // namespace

int main() {
    try {
        connecting();
        parts();
        sideways();
        closing();
        moving();
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    std::cout << "DeviceCardController tests passed\n";
    return 0;
}
