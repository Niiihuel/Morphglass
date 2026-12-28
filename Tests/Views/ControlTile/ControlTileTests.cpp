//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Views/ControlTile/ControlTile.h"
#include "Scene/GradientLayer.h"
#include <iostream>

namespace {
using namespace morphglass;
using namespace morphglass::testing;

struct Fixture : ComponentScene {
    std::shared_ptr<ControlTile> tile = ControlTile::create("wifi", "Wi-Fi");
    int changes = 0;
    int presses = 0;
    int details = 0;

    Fixture() {
        tile->addAction([this](const auto &) { ++changes; }, ControlEvent::ValueChanged);
        tile->addAction([this](const auto &) { ++presses; }, ControlEvent::TouchUpInside);
        root->view()->addSubview(tile);
        resize(ControlTileSize::Small);
    }

    void resize(ControlTileSize size) {
        tile->setTileSize(size);
        const auto fitting = tile->sizeThatFits({});
        tile->setFrame({20, 100, fitting.width, fitting.height});
        advance();
    }

    // In the tile.
    void press(double x, double y) {
        tap({20 + x, 100 + y});
        advance(0.4);
    }

    std::shared_ptr<View> disc() const {
        return named(tile, "ControlTileDisc");
    }

    static std::shared_ptr<View> named(const std::shared_ptr<View> &view, std::string_view name) {
        if (view->layer()->name() == name) {
            return view;
        }
        for (const auto &child : view->subviews()) {
            if (const auto found = named(child, name)) {
                return found;
            }
        }
        return nullptr;
    }
};

void turnsOnAndOff() {
    Fixture f;
    const auto small = f.tile->sizeThatFits({});
    require(small.width == small.height, "A small one is not round");
    require(f.disc()->bounds().size == small, "What is filled is not all of a small one");
    f.press(10, small.height / 2);
    require(f.tile->isOn() && f.changes == 1 && f.presses == 1, "A press does not turn it on");
    f.tile->performPress();
    require(!f.tile->isOn() && f.changes == 2, "The keyboard does not turn it off");
    f.tile->setOn(true, true);
    require(f.changes == 2, "Setting it tells");
    f.tile->setEnabled(false);
    f.press(10, 10);
    require(f.tile->isOn() && f.changes == 2, "A disabled one changes");

    f.tile->setEnabled(true);
    f.tile->setToggle(false);
    const int before = f.presses;
    f.press(20, 20);
    require(f.tile->isOn() && f.changes == 2 && f.presses == before + 1, "A button turns on or off");
}

void opensItsDetails() {
    Fixture f;
    f.tile->setSubtitle("Home");
    f.tile->setDetailHandler([&] { ++f.details; });
    f.press(10, 10);
    require(f.changes == 1 && f.details == 0, "A small one has details");
    require(!f.disc()->canBecomeFocused(), "The keyboard finds a disc that does nothing");

    f.resize(ControlTileSize::Medium);
    const auto size = f.tile->bounds().size;
    const auto disc = f.disc()->frame();
    require(disc.size.width < size.height && disc.size.width == disc.size.height, "The symbol has no disc");
    f.press(size.width - 12, size.height / 2);
    require(f.details == 1 && f.changes == 1 && f.presses == 1, "A press beside the disc is the control's");
    f.press(disc.origin.x + disc.size.width / 2, size.height / 2);
    require(f.details == 1 && f.changes == 2 && !f.tile->isOn(), "One on the disc opens the details");
    f.tile->performPress();
    require(f.details == 2 && f.disc()->canBecomeFocused(), "The keyboard does not get to both");

    f.tile->setEnabled(false);
    f.press(size.width - 12, size.height / 2);
    f.press(disc.origin.x + disc.size.width / 2, size.height / 2);
    require(f.details == 2 && f.changes == 2, "A disabled one does something");
}

void saysWhatItIs() {
    Fixture f;
    f.tile->setSubtitle("Home");
    f.tile->setOn(true);
    const auto is = [](const View &view, AccessibilityTraits trait) {
        return (static_cast<uint64_t>(view.accessibilityTraits()) & static_cast<uint64_t>(trait)) != 0;
    };
    require(f.tile->accessibilityLabel() == "Wi-Fi, Home", "Its texts are not its name");
    require(
        f.tile->accessibilityValue() == "1" && is(*f.tile, AccessibilityTraits::ToggleButton), "It is on"
    );
    require(!f.disc()->isAccessibilityElement(), "Its disc is another control");
    f.resize(ControlTileSize::Medium);
    f.tile->setDetailHandler([] {});
    require(
        f.tile->accessibilityLabel() == "Wi-Fi" && f.tile->accessibilityValue() == "Home" &&
            !is(*f.tile, AccessibilityTraits::ToggleButton),
        "With details it is a button"
    );
    require(
        f.disc()->isAccessibilityElement() && f.disc()->accessibilityLabel() == "Wi-Fi" &&
            f.disc()->accessibilityValue() == "1" && is(*f.disc(), AccessibilityTraits::ToggleButton),
        "And its disc turns it on"
    );
}

// On a Mac.
void answersThePointer() {
    Fixture f;
    auto traits = f.window->traitCollection();
    traits.userInterfaceIdiom = UserInterfaceIdiom::Mac;
    f.scene->setTraitCollection(traits);
    f.resize(ControlTileSize::Medium);
    f.tile->setShowsGlass(false);
    f.tile->setDetailHandler([] {});
    f.advance();
    // Both of its fills are the app's to choose.
    const auto surface = [&] { return Fixture::named(f.tile, "ControlTileSurface")->backgroundColor(); };
    const auto rest = surface();
    f.tile->setFillColor(Color::systemRed(), Color::systemGreen());
    require(surface() == Color::systemRed() && rest != surface(), "It keeps its shade");
    f.tile->setShowsGlass(true);
    require(surface() == Color::systemRed(), "There is no veil over its glass");
    f.tile->setShowsGlass(false);
    const auto arrow = Fixture::named(f.tile, "ControlTileArrow");
    require(arrow->alpha() == 0 && arrow->bounds().size.width > 0, "The arrow is always there, or never");
    // The words take all of the tile, and only fade beside the arrow.
    const auto texts = Fixture::named(f.tile, "ControlTileText");
    require(
        near(texts->bounds().size.width, f.tile->bounds().size.width - 14 - 36 - 6 - 14), "The title is cut"
    );
    require(!texts->mask(), "The words are faded without the arrow");
    f.scene->dispatchHover({{60, 130}});
    f.advance(0.3);
    require(surface() == Color::systemGreen(), "Its fill does not follow the pointer");
    require(arrow->alpha() == 1, "Nothing says that it opens");
    const auto fade = texts->mask() ? std::dynamic_pointer_cast<lightmorph::GradientLayer>(
                                          texts->mask()->layer()->sublayers().front()
                                      )
                                    : nullptr;
    require(fade && fade->colors().front().alpha == 1, "All the words are faded");
    require(fade->colors().back().alpha == 0, "The arrow is over the words");
    f.scene->dispatchHover({{300, 400}});
    f.advance(0.3);
    require(arrow->alpha() == 0, "The arrow stays");
    require(!texts->mask(), "The fade stays");
}

void mirrors() {
    Fixture f;
    f.resize(ControlTileSize::Medium);
    const auto before = f.disc()->frame();
    f.tile->setSemanticContentAttribute(SemanticContentAttribute::ForceRightToLeft);
    f.advance();
    const auto after = f.disc()->frame();
    require(
        near(after.origin.x + after.size.width, f.tile->bounds().size.width - before.origin.x),
        "The disc is not at the other end"
    );
}
} // namespace

int main() {
    try {
        turnsOnAndOff();
        opensItsDetails();
        saysWhatItIs();
        answersThePointer();
        mirrors();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
