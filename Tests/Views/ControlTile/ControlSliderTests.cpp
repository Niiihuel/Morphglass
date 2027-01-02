//
//  ControlSliderTests.cpp
//
//  Created by niihuel on 2027/1/1.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Morphglass/Views/ControlTile/ControlSlider.h"
#include "Tests/Support/ComponentScene.h"
#include <cmath>
#include <iostream>

using namespace morphglass;
using namespace morphglass::testing;

int main() {
    try {
        ComponentScene f;
        const auto slider = ControlSlider::create("speaker.fill", "Volume");
        int changes = 0;
        slider->addAction([&](const auto &) { ++changes; }, ControlEvent::ValueChanged);
        slider->setFrame({40, 40, 64, 200});
        f.root->view()->addSubview(slider);
        slider->setValue(0.5);
        f.advance(0.1);
        const auto isAt = [&](double value) { return std::abs(slider->value() - value) < 0.03; };
        require(changes == 0, "It tells of what the app sets");

        // From wherever it is held, and no further than its ends.
        const auto place = [&](double y) {
            return slider->superview()->convertPointToView({72, 40 + y}, f.window).value();
        };
        f.drag(place(180), place(130));
        require(isAt(0.75 - 5.0 / 200) && changes > 0, "A drag jumps to the finger, or does not move it");
        f.drag(place(20), place(-300));
        f.advance(1);
        require(isAt(1), "It goes beyond its end");
        require(
            std::abs(slider->frame().size.height - 200) < 0.5 && std::abs(slider->frame().origin.y - 40) < 0.5,
            "It stays stretched"
        );
        f.tap(place(150));
        require(isAt(0.25), "A press does not go to its place");

        // What comes from elsewhere does not take it from the finger.
        f.send(PointerPhase::Began, place(100));
        slider->setValue(1);
        require(isAt(0.25), "It leaves the finger");
        f.send(PointerPhase::Cancelled, place(100));
        slider->setValue(2);
        require(isAt(1), "It takes what it cannot have");

        slider->adjustAccessibilityValue(0.4);
        require(
            isAt(0.4) && slider->accessibilityLabel() == "Volume" && slider->accessibilityValue() == "40%",
            "Assistive technologies do not know of it: " + slider->accessibilityValue()
        );
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
