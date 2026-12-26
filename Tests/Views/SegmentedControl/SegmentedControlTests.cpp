//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Scene/BackdropLayer.h"
#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Views/LiquidLens/LiquidLensView.h"
#include "Morphglass/Views/SegmentedControl/SegmentedControl.h"
#include <iostream>

namespace {
using namespace morphglass;
using namespace morphglass::testing;

const lightmorph::Layer *layerNamed(const lightmorph::Layer &layer, std::string_view name) {
    if (layer.name() == name) {
        return &layer;
    }
    for (const auto &sublayer : layer.sublayers()) {
        if (const auto *found = layerNamed(*sublayer, name)) {
            return found;
        }
    }
    return nullptr;
}

// The middle of a layer of a control without transforms.
double middleOf(const lightmorph::Layer *layer, const lightmorph::Layer *control) {
    double x = layer->position().x;
    for (layer = layer->superlayer(); layer != control; layer = layer->superlayer()) {
        x += layer->position().x - layer->bounds().size.width / 2 - layer->bounds().origin.x;
    }
    return x;
}

// A lens held still comes to rest instead of trembling on what it refracts, and its rim shows what lies
// outside it.
void restsWhileHeld() {
    ComponentScene f;
    const auto control = std::make_shared<SegmentedControl>();
    control->setSegments({{.title = "One"}, {.title = "Two"}, {.title = "Three"}});
    control->setSelectedSegmentIndex(1);
    control->setFrame({0, 0, 300, 32});
    f.root->view()->addSubview(control);
    f.advance(0.1);
    f.send(PointerPhase::Began, {150, 16});
    f.advance(0.3);
    for (int step = 1; step <= 20; ++step) {
        f.send(PointerPhase::Moved, {150.0 - 3 * step, 16});
        f.advance(1.0 / 60);
    }
    const auto lens = control->liquidLensView();
    const auto rests = [&] {
        const auto flex = lens->flexOutput();
        return flex.scale == lightmorph::Point{1, 1} && flex.translation == lightmorph::Point{};
    };
    require(!rests(), "A dragged lens flexes");
    const auto *warp = dynamic_cast<const lightmorph::BackdropLayer *>(
        layerNamed(*control->outermostLayer(), "LiquidLensBackgroundWarp")
    );
    require(warp && warp->marginWidth() > 8, "The rim reaches what is beside the lens");
    int frames = 0;
    while (!rests() && frames < 600) {
        f.advance(1.0 / 60);
        ++frames;
    }
    require(frames < 100, "A held lens comes to rest");
}

// The selected segment keeps its part of the control while an animation changes the control's width.
void followsItsWidth() {
    for (const size_t selected : {0u, 2u}) {
        ComponentScene f;
        const auto control = std::make_shared<SegmentedControl>();
        control->setSegments({{.title = "One"}, {.title = "Two"}, {.title = "Three"}});
        control->setSelectedSegmentIndex(selected);
        control->setFrame({0, 0, 300, 32});
        f.root->view()->addSubview(control);
        f.advance(0.1);
        const auto check = [&](const char *when) {
            const double width = control->bounds().size.width;
            const auto &layer = *control->outermostLayer();
            const auto *drawn = layerNamed(layer, "LiquidLensMaterialView");
            require(drawn, "The lens is drawn");
            require(near(middleOf(drawn, &layer), width * (2 * selected + 1) / 6, 1.5), when);
            require(near(drawn->bounds().size.width, width / 3 - 4, 1.5), when);
        };
        check("At rest");
        for (const double width : {600.0, 240.0}) {
            View::animate(0.25, 0, {}, [&] {
                control->setFrame({0, 0, width, 32});
                control->layoutIfNeeded();
            });
            for (int frame = 0; frame < 4; ++frame) {
                f.advance(0.04);
                check("On the way");
            }
            f.advance(1);
            check("At the end");
        }
    }
}
} // namespace

int main() {
    try {
        restsWhileHeld();
        followsItsWidth();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
