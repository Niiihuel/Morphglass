//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Views/Switch/Switch.h"
#include <iostream>

namespace {
using namespace morphglass;
using namespace morphglass::testing;

void checkbox() {
    ComponentScene f;
    auto box = std::make_shared<Switch>();
    int changes = 0;
    int presses = 0;
    box->addAction([&](const std::shared_ptr<Control> &) { ++changes; }, ControlEvent::ValueChanged);
    box->addAction([&](const std::shared_ptr<Control> &) { ++presses; }, ControlEvent::TouchUpInside);
    const auto sliding = box->sizeThatFits({});
    box->setPreferredStyle(SwitchStyle::Checkbox);
    const auto bare = box->sizeThatFits({});
    require(bare.width == bare.height && bare.width < sliding.width, "The box is not a box");
    box->setTitle("Show hidden files");
    const auto size = box->sizeThatFits({});
    require(size.width > 100, "There is no room for the title");
    const auto narrow = box->sizeThatFits({90, 0});
    require(narrow.width <= 90 && narrow.height > size.height, "The title does not go on in another line");
    require(!box->liquidLensView(), "A box has a knob");

    box->setFrame({20, 100, size.width, size.height});
    f.root->view()->addSubview(box);
    f.advance();
    // The title takes the press too.
    f.tap({20 + size.width - 10, 100 + size.height / 2});
    f.advance(0.4);
    require(box->isOn() && changes == 1 && presses == 1, "A press does not turn it on");

    // Mixed goes on, whatever it was.
    box->setMixed(true);
    f.tap({30, 100 + size.height / 2});
    require(box->isOn() && !box->isMixed() && changes == 2, "A press of a mixed box does not turn it on");
    box->performPress();
    require(!box->isOn() && changes == 3, "The keyboard does not turn it off");
    box->setOn(true);
    require(changes == 3, "Setting it tells");

    box->setEnabled(false);
    f.tap({30, 100 + size.height / 2});
    require(box->isOn() && changes == 3, "A disabled box changes");

    // It becomes a switch again, as it was.
    box->setEnabled(true);
    box->setPreferredStyle(SwitchStyle::Automatic);
    f.advance();
    require(
        box->isOn() && box->liquidLensView() && box->sizeThatFits({}) == sliding, "It is no switch again"
    );
}
} // namespace

int main() {
    try {
        checkbox();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
