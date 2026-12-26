//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Scene/BackdropLayer.h"
#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Interactions/ColorSampler/ColorSampler.h"
#include <iostream>

namespace {
using namespace morphglass;
using namespace morphglass::testing;

struct Stage : ComponentScene {
    int calls = 0;
    std::optional<Color> chosen;

    Stage() : ComponentScene({400, 600}) {
        ColorSampler::show(window, [this](std::optional<Color> color) {
            ++calls;
            chosen = std::move(color);
        });
        advance(0.5);
    }

    std::shared_ptr<View> sampler() const {
        for (const auto &view : window->subviews()) {
            if (view->layer()->name() == "ColorSampler") {
                return view;
            }
        }
        return nullptr;
    }

    std::shared_ptr<View> loupe() const {
        return sampler()->subviews().front();
    }

    std::shared_ptr<lightmorph::BackdropLayer> pixels() const {
        return std::dynamic_pointer_cast<lightmorph::BackdropLayer>(loupe()->layer()->sublayers().front());
    }

    void hover(lightmorph::Point point) {
        HoverFrame frame;
        frame.location = point;
        frame.timestamp = time;
        scene->dispatchHover(frame);
        advance();
    }
};

void takesThePixelUnderThePointer() {
    Stage stage;
    require(stage.sampler() && stage.loupe()->center() == lightmorph::Point{200, 300}, "It is in the middle");
    require(stage.scene->prefersDrawnPointer(), "In the pointer's place");
    stage.hover({120, 80});
    require(stage.loupe()->center() == lightmorph::Point{120, 80}, "It follows the pointer");
    const auto pixels = stage.pixels();
    // Whose pixel is the one below and to the right of its point.
    require(
        near(pixels->position().x - pixels->bounds().size.width / 2 + pixels->lumaSubrect().origin.x, 60),
        "The pixel under it is in the middle"
    );
    require(
        pixels->zoom() == 11 && pixels->lumaSubrect().size == lightmorph::Size{1, 1}, "A pixel is a cell"
    );
    pixels->notifyColorMeasured({0.2f, 0.4f, 0.6f, 1});
    stage.tap({120, 80});
    require(stage.calls == 0, "It waits for the color of the last place");
    pixels->notifyColorMeasured({0.8f, 0.4f, 0.6f, 1});
    stage.advance(0.15);
    require(stage.calls == 1 && stage.chosen, "A press chooses");
    require(stage.chosen->components({}).red == 0.8f, "The last color");
    stage.advance(0.5);
    require(!stage.sampler() && !stage.scene->prefersDrawnPointer(), "Nothing of it stays");
}

void movesWithAFinger() {
    Stage stage;
    stage.pixels()->notifyColorMeasured({0, 0, 1, 1});
    stage.drag({300, 500}, {250, 400});
    require(stage.loupe()->center() == lightmorph::Point{150, 200}, "It moves as much as the finger");
    stage.advance(1);
    require(stage.calls == 1 && stage.chosen->components({}).blue == 1, "Lifting it chooses");
}

void leavesWithoutAColor() {
    Stage stage;
    stage.pixels()->notifyColorMeasured({0, 0, 1, 1});
    stage.key(Key::Escape);
    stage.advance(1);
    require(stage.calls == 1 && !stage.chosen && !stage.sampler(), "Escape chooses none");
    Stage removed;
    removed.sampler()->removeFromSuperview();
    require(removed.calls == 1 && !removed.chosen, "It says so when it is taken away");
}
} // namespace

int main() {
    try {
        takesThePixelUnderThePointer();
        movesWithAFinger();
        leavesWithoutAColor();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
