//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

// What a lifted lens does to the content it passes over.

#include "Morphglass/Application/Window.h"
#include "Morphglass/Application/WindowScene.h"
#include "Morphglass/Controllers/ViewController.h"
#include "Morphglass/Views/LiquidLens/LiquidLensView.h"
#include "Scene/BackdropLayer.h"
#include "Scene/DisplacementMapFilter.h"
#include "Scene/GlassForegroundFilter.h"
#include <cmath>
#include <iostream>
#include <string>
#include <vector>

using namespace morphglass;

namespace {
int failures = 0;

void expect(bool value, const std::string &message) {
    if (!value) {
        std::cerr << "FAILED: " << message << '\n';
        ++failures;
    }
}

std::shared_ptr<lightmorph::Layer>
find(const std::shared_ptr<lightmorph::Layer> &layer, const std::string &name) {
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
    const auto layer =
        std::dynamic_pointer_cast<lightmorph::BackdropLayer>(find(view->outermostLayer(), name));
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

// The rim that bends and colors the content is as thick for the lens's height in a short lens as in a tall
// one, so that it stays off a symbol in the middle.
void rimFollowsTheHeight(const std::shared_ptr<View> &parent) {
    for (const double height : {28.0, 44.0, 70.0}) {
        const auto lens = makeLens(parent, height);
        const auto warp = filterOf<lightmorph::DisplacementMapFilter>(lens, "LiquidLensContentWarp");
        const auto glass = filterOf<lightmorph::GlassForegroundFilter>(lens, "LiquidLensForeground");
        expect(warp && std::abs(warp->amount() + height / 4) < 1e-9, "The warp does not follow the height");
        expect(
            glass && std::abs(glass->inputs().edgeStart + height / 5) < 1e-9,
            "The dispersion's band does not follow the height"
        );
        expect(glass && glass->inputs().aberrationAmount > 0, "A lifted lens does not disperse at its rim");
    }
}

// Both replays of a lifting lens draw at once. Backdrops of their own would show the fill twice.
void replaysShareTheirBackdrop(const std::shared_ptr<View> &parent) {
    const auto first = groupOf(makeLens(parent, 44), "LiquidLensGlass");
    const auto second = groupOf(makeLens(parent, 44), "LiquidLensGlass");
    expect(first && second, "The lens's glass takes a backdrop for each replay");
    expect(first != second, "Two lenses share a backdrop");
}

// At rest only what shows is in the tree, and lifting puts every stage back where it was.
void restsWithTheStagesThatShow(const std::shared_ptr<View> &parent) {
    const std::vector<std::string> all{
        "LiquidLensContour",
        "LiquidLensWarpMap",
        "LiquidLensBackgroundWarp",
        "LiquidLensRestingShadow",
        "LiquidLensGlass",
        "LiquidLensMaterialMap",
        "",
        "LiquidLensForeground",
        "LiquidLensHighlight"
    };
    const std::vector<std::string> resting{"LiquidLensRestingShadow"};
    const std::vector<std::string> showing{"LiquidLensRestingShadow", ""};
    const auto lens = makeLens(parent, 44);
    const auto stages = [&] {
        std::vector<std::string> names;
        for (const auto &layer : find(lens->outermostLayer(), "LiquidLensMaterial")->sublayers()) {
            names.push_back(layer->name().value_or(""));
        }
        return names;
    };
    lens->setRestingBackgroundColor(Color{1, 1, 1, 1});
    const auto content = std::make_shared<lightmorph::Layer>();
    for (const auto &selected : {std::shared_ptr<lightmorph::Layer>(), content}) {
        lens->setLiftedContent(selected);
        lens->setLifted(true, false);
        lens->layoutIfNeeded();
        expect(stages() == all, "A lifted lens has every stage in its order");
        lens->setLifted(false, false);
        lens->layoutIfNeeded();
        expect(stages() == (selected ? showing : resting), "A resting lens keeps stages that do not show");
    }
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
    rimFollowsTheHeight(controller->view());
    replaysShareTheirBackdrop(controller->view());
    restsWithTheStagesThatShow(controller->view());
    if (failures == 0) {
        std::cout << "Liquid lens tests passed\n";
    }
    return failures == 0 ? 0 : 1;
}
