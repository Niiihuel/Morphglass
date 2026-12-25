//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

// What a lifted lens does to the content it passes over.

#include "UiUi/Application/Window.h"
#include "UiUi/Application/WindowScene.h"
#include "UiUi/Controllers/ViewController.h"
#include "UiUi/Views/LiquidLens/LiquidLensView.h"
#include "UiUi/Views/SegmentedControl/SegmentedControl.h"
#include "Scene/BackdropLayer.h"
#include "Scene/DisplacementMapFilter.h"
#include "Scene/GlassForegroundFilter.h"
#include <cmath>
#include <iostream>
#include <string>

using namespace uiui;

namespace {
int failures = 0;

void expect(bool value, const std::string &message) {
    if (!value) {
        std::cerr << "FAILED: " << message << '\n';
        ++failures;
    }
}

std::shared_ptr<ipr::Layer> find(const std::shared_ptr<ipr::Layer> &layer, const std::string &name) {
    if (layer->name() == name) {
        return layer;
    }
    for (const auto &sublayer : layer->sublayers()) {
        if (const auto found = find(sublayer, name)) {
            return found;
        }
    }
    return nullptr;
}

template <typename Filter>
std::shared_ptr<Filter> filterOf(const std::shared_ptr<View> &view, const std::string &name) {
    const auto layer = find(view->outermostLayer(), name);
    return layer && !layer->filters().empty() ? std::dynamic_pointer_cast<Filter>(layer->filters().front())
                                              : nullptr;
}

std::optional<std::string> groupOf(const std::shared_ptr<View> &view, const std::string &name) {
    const auto layer = std::dynamic_pointer_cast<ipr::BackdropLayer>(find(view->outermostLayer(), name));
    return layer ? layer->groupName() : std::nullopt;
}

std::shared_ptr<LiquidLensView> makeLens(const std::shared_ptr<View> &parent, double height) {
    const auto lens = std::make_shared<LiquidLensView>(LiquidLensStyle::Large);
    parent->addSubview(lens);
    lens->setFrame({0, 0, 300, 100});
    lens->setLensGeometry({150, 50}, {100, height}, {100, height});
    lens->setLifted(true, false);
    return lens;
}

// The rim that bends the content is as thick for the lens's height in a short lens as in a tall one, so that
// it stays off a symbol in the middle.
void contentWarpFollowsTheHeight(const std::shared_ptr<View> &parent) {
    for (const double height : {28.0, 44.0, 70.0}) {
        const auto warp =
            filterOf<ipr::DisplacementMapFilter>(makeLens(parent, height), "LiquidLensContentWarp");
        expect(warp && std::abs(warp->amount() + height / 4) < 1e-9, "The warp does not follow the height");
    }
}

// Both replays of a lifting lens draw at once. Backdrops of their own would show the fill twice.
void replaysShareTheirBackdrop(const std::shared_ptr<View> &parent) {
    const auto first = groupOf(makeLens(parent, 44), "LiquidLensGlass");
    const auto second = groupOf(makeLens(parent, 44), "LiquidLensGlass");
    expect(first && second, "The lens's glass takes a backdrop for each replay");
    expect(first != second, "Two lenses share a backdrop");
}

void segmentsKeepTheirColors(const std::shared_ptr<View> &parent) {
    const auto dispersion = [](const std::shared_ptr<LiquidLensView> &lens) {
        const auto glass = filterOf<ipr::GlassForegroundFilter>(lens, "LiquidLensForeground");
        return glass ? glass->inputs().aberrationAmount : -1;
    };
    expect(dispersion(makeLens(parent, 44)) > 0, "A lens does not disperse by default");
    const auto control = std::make_shared<SegmentedControl>();
    control->setSegments({{"One"}, {"Two"}});
    parent->addSubview(control);
    control->setFrame({0, 0, 300, 32});
    control->setSelectedSegmentIndex(0, false);
    control->layoutIfNeeded();
    control->liquidLensView()->setLifted(true, false);
    expect(dispersion(control->liquidLensView()) == 0, "A segmented control's lens disperses its content");
}
} // namespace

int main() {
    const auto scene = std::make_shared<WindowScene>();
    const auto window = std::make_shared<Window>();
    const auto controller = std::make_shared<ViewController>();
    scene->setBounds({0, 0, 400, 300});
    scene->addWindow(window);
    window->setFrame({0, 0, 400, 300});
    window->setRootViewController(controller);
    contentWarpFollowsTheHeight(controller->view());
    replaysShareTheirBackdrop(controller->view());
    segmentsKeepTheirColors(controller->view());
    if (failures == 0) {
        std::cout << "Liquid lens tests passed\n";
    }
    return failures == 0 ? 0 : 1;
}
