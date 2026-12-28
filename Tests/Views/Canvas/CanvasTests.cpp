//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Scene/ShapeLayer.h"
#include "Tests/Support/ComponentScene.h"
#include "Typeset/TextLayout.h"
#include "Morphglass/Views/Canvas/Canvas.h"
#include <iostream>
#include <numbers>

namespace {
using namespace morphglass;
using namespace morphglass::testing;

struct Fixture : ComponentScene {
    std::function<void(GraphicsContext &, lightmorph::Size)> renderer;
    int renderings = 0;
    std::shared_ptr<Canvas> canvas;

    Fixture() {
        canvas = Canvas::create([this](GraphicsContext &context, lightmorph::Size size) {
            ++renderings;
            if (renderer) {
                renderer(context, size);
            }
        });
        canvas->setFrame({0, 0, 200, 100});
        root->view()->addSubview(canvas);
        advance();
    }

    const std::vector<std::shared_ptr<lightmorph::Layer>> &
    draw(std::function<void(GraphicsContext &, lightmorph::Size)> next) {
        renderer = std::move(next);
        canvas->setNeedsDisplay();
        advance();
        return canvas->layer()->sublayers();
    }
};

const auto square = lightmorph::Path::rectangle({0, 0, 10, 10});

void drawing() {
    Fixture f;
    require(f.renderings == 1, "It does not draw once");
    f.advance(0.5);
    require(f.renderings == 1, "It draws without a change");
    const auto &layers = f.draw([](GraphicsContext &context, lightmorph::Size size) {
        require(size.width == 200 && size.height == 100, "The size is another");
        context.fill(square, Color::red());
        auto moved = context;
        moved.translateBy(50, 20);
        moved.scaleBy(2, 2);
        moved.rotateBy(std::numbers::pi / 2);
        moved.setOpacity(0.5);
        moved.fill(square, Color::green());
        context.stroke(square, Color::blue(), {.lineWidth = 3});
        context.stroke(square, Color::blue(), {.lineWidth = 0});
        context.fill(lightmorph::Path(), Color::red());
    });
    require(layers.size() == 3, "There is not a layer for each drawing");
    require(
        layers[0]->opacity() == 1 && layers[2]->opacity() == 1, "The state of a copy reaches the original"
    );
    require(layers[1]->opacity() == 0.5, "The opacity is lost");
    // The middle of the square, turned about the corner, twice as large and moved.
    const auto position = layers[1]->position();
    require(near(position.x, 40) && near(position.y, 30), "The transforms are in another order");

    // The same drawings keep their layers.
    const auto first = layers[0];
    f.draw([](GraphicsContext &context, lightmorph::Size) { context.fill(square, Color::black()); });
    require(layers.size() == 1 && layers[0] == first, "The layers are not used again");
    f.draw([](GraphicsContext &context, lightmorph::Size) {
        context.draw(AttributedString("Text"), {100, 50});
        context.fill(square, Gradient::linear(Gradient::evenly({Color::red(), Color::blue()})));
    });
    require(layers.size() == 2 && layers[0] != first, "Another kind of drawing keeps the layer");
    f.canvas->setFrame({0, 0, 100, 100});
    f.renderer = nullptr;
    f.advance();
    require(f.canvas->layer()->sublayers().empty(), "What is not drawn again stays");
}

void boxes() {
    Fixture f;
    const auto &layers = f.draw([](GraphicsContext &context, lightmorph::Size) {
        context.translateBy(5, 5);
        context.fill({10, 20, 30, 40}, {4, 0, 0, 4}, Color::red());
        context.fill({10, 20, 0, 40}, {}, Color::red());
        context.fill(square, Color::red());
    });
    require(layers.size() == 2, "An empty box has a layer");
    require(
        layers[0]->bounds().size == lightmorph::Size{30, 40} && near(layers[0]->position().x, 30) &&
            near(layers[0]->position().y, 45),
        "The box is in another place"
    );
    require(
        layers[0]->cornerRadii() == lightmorph::CornerRadii{4, 0, 0, 4} &&
            layers[0]->allowsEdgeAntialiasing(),
        "Its corners or its edges are others"
    );
    const auto first = layers[0];
    f.draw([](GraphicsContext &context, lightmorph::Size) { context.fill({0, 0, 5, 5}, {}, Color::blue()); });
    require(layers.size() == 1 && layers[0] == first, "Its layer is not used again");
}

void clips() {
    Fixture f;
    const auto &layers = f.draw([](GraphicsContext &context, lightmorph::Size) {
        auto clipped = context;
        clipped.clip(lightmorph::Path::ellipse({0, 0, 50, 50}));
        clipped.fill(square, Color::red());
        clipped.fill(square, Color::green());
        context.fill(square, Color::blue());
        clipped.fill(square, Color::black());
        auto twice = clipped;
        twice.clip(square);
        twice.fill(square, Color::white());
    });
    // Two in the clip, one out of it, and two more in the clip, the last in one of its own.
    require(layers.size() == 3, "The clips do not keep the order");
    require(layers[0]->mask() && layers[0]->sublayers().size() == 2, "The clip does not go on");
    require(!layers[1]->mask() && layers[2]->mask(), "The clip reaches the original");
    require(layers[2]->sublayers().size() == 2 && layers[2]->sublayers()[1]->mask(), "Clips do not add up");
    f.draw([](GraphicsContext &context, lightmorph::Size) {
        context.setOpacity(0.5);
        context.setBlur(4);
        context.translateBy(10, 0);
        context.drawLayer([](GraphicsContext &inner) {
            require(inner.opacity() == 1 && inner.transform().m41 == 10, "The inner state is another");
            inner.fill(square, Color::red());
        });
    });
    require(layers.size() == 1 && !layers[0]->mask(), "A layer keeps the clip it had");
    require(layers[0]->opacity() == 0.5 && layers[0]->filters().size() == 1, "The state is not of the whole");
    require(near(layers[0]->sublayers()[0]->position().x, 15), "The transform is lost inside");
}

void text() {
    Fixture f;
    lightmorph::Size measured;
    TextAttributes attributes;
    attributes.font = Font::systemFont(20);
    const AttributedString string("Canvas text", attributes);
    const auto write = [&](GraphicsContext &context, lightmorph::Size) {
        measured = context.measure(string);
        context.draw(string, {100, 50}, {0, 1});
        context.draw(string, lightmorph::Rect{0, 0, 60, 100});
    };
    const auto &layers = f.draw(write);
    if (!typeset::TextLayout::isSupported()) {
        return;
    }
    require(measured.width > 80 && layers.size() == 2, "The text is not drawn");
    const auto size = layers[0]->bounds().size;
    require(
        near(layers[0]->position().x, 100 + size.width / 2) &&
            near(layers[0]->position().y, 50 - size.height / 2),
        "The text does not hold on to its anchor"
    );
    require(layers[1]->bounds().size.height > size.height * 1.5, "The text does not wrap");
    const auto content = layers[0]->content();
    f.draw(write);
    require(layers[0]->content() == content, "The same text is drawn again");
}
} // namespace

int main() {
    try {
        drawing();
        boxes();
        clips();
        text();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
