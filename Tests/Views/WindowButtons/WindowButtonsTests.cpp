//
//  Created by niihuel on 2027/1/1.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Views/Control/Control.h"
#include "Morphglass/Views/WindowButtons/WindowButtons.h"
#include <iostream>

using namespace morphglass;
using namespace morphglass::testing;

int main() {
    try {
        ComponentScene f;
        std::string pressed;
        const auto buttons = WindowButtons::create(
            {.close = [&] { pressed += "close "; }, .minimize = [&] { pressed += "minimize "; }}
        );
        f.root->view()->addSubview(buttons);
        f.advance(0.1);
        using Kind = WindowButtons::Kind;
        for (const auto kind : {Kind::Close, Kind::Minimize, Kind::Zoom}) {
            f.tap(f.centerOf(buttons->button(kind)));
        }
        require(pressed == "close minimize ", "A light does something else: " + pressed);
        const auto isOn = [&](Kind kind) {
            return std::static_pointer_cast<Control>(buttons->button(kind))->isEnabled();
        };
        require(isOn(Kind::Close) && !isOn(Kind::Zoom), "The light that does nothing can be pressed");
        require(
            buttons->button(Kind::Close)->accessibilityLabel() == "Close" &&
                buttons->frame().origin == lightmorph::Point{18, 18},
            "They are not what they were"
        );
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
