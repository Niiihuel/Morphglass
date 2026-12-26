//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "UiUi/Views/SegmentedControl/SegmentedControl.h"
#include <iostream>

namespace {
using namespace uiui;
using namespace uiui::testing;

const ipr::Layer *layerNamed(const ipr::Layer &layer, std::string_view name) {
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
double middleOf(const ipr::Layer *layer, const ipr::Layer *control) {
    double x = layer->position().x;
    for (layer = layer->superlayer(); layer != control; layer = layer->superlayer()) {
        x += layer->position().x - layer->bounds().size.width / 2 - layer->bounds().origin.x;
    }
    return x;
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
        followsItsWidth();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
