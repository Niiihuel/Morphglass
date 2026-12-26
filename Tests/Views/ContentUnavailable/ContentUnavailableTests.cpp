//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Views/ContentUnavailable/ContentUnavailableView.h"
#include <cmath>
#include <iostream>

using namespace morphglass;
using namespace morphglass::testing;

namespace {
std::shared_ptr<ContentUnavailableView> cover(const View &view) {
    for (const auto &child : view.subviews()) {
        if (auto found = std::dynamic_pointer_cast<ContentUnavailableView>(child)) {
            return found;
        }
    }
    return nullptr;
}

void coversTheController() {
    ComponentScene scene;
    int taps = 0;
    auto configuration = ContentUnavailableConfiguration::empty();
    configuration.text = "No Mail";
    configuration.secondaryText = "New messages appear here.";
    configuration.button.configuration.title = "Write One";
    configuration.button.action = [&] { ++taps; };
    scene.root->setContentUnavailableConfiguration(
        std::make_shared<ContentUnavailableConfiguration>(configuration)
    );
    scene.advance();
    const auto view = cover(*scene.root->view());
    require(view != nullptr, "The cover is in the controller's view");
    const auto bounds = scene.root->view()->bounds();
    require(view->bounds().size == bounds.size, "It covers all of it");
    const auto stack = std::dynamic_pointer_cast<StackView>(view->subviews()[0]);
    require(stack->arrangedSubviews().size() == 3, "Two texts and a button");
    require(std::abs(stack->center().x - bounds.size.width / 2) <= 1, "In the middle");
    const auto button = stack->arrangedSubviews()[2];
    scene.tap(scene.centerOf(button));
    scene.advance();
    require(taps == 1, "The button acts");

    scene.root->setContentUnavailableConfiguration(
        std::make_shared<ContentUnavailableConfiguration>(ContentUnavailableConfiguration::loading())
    );
    scene.advance();
    require(cover(*scene.root->view()) == view, "Another configuration keeps the view");
    scene.root->setContentUnavailableConfiguration(nullptr);
    scene.advance();
    require(cover(*scene.root->view()) == nullptr, "None uncovers it");
}

void wrapsLongText() {
    auto configuration = ContentUnavailableConfiguration::search("a rather long query that takes some lines");
    ComponentScene scene;
    auto view = std::make_shared<ContentUnavailableView>(configuration);
    scene.root->view()->addSubview(view);
    view->setFrame({0, 100, 200, 500});
    scene.advance();
    const auto stack = view->subviews()[0];
    require(stack->bounds().size.width <= 168, "It stays inside the margins");
    require(stack->bounds().size.height > 150, "By taking more lines");
}
} // namespace

int main() {
    try {
        coversTheController();
        wrapsLongText();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
