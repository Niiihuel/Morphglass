//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "UiUi/Views/Slider/Slider.h"
#include <iostream>

namespace {
using namespace uiui;
using namespace uiui::testing;

// The thumb is 37 points wide, so its middle goes over 263 of these 300 points.
struct Screen {
    ComponentScene f;
    std::shared_ptr<Slider> slider = std::make_shared<Slider>();
    int changes = 0;

    Screen() {
        slider->setFrame({50, 100, 300, 34});
        slider->setValue(0.5f);
        slider->addAction([this](const auto &) { ++changes; }, ControlEvent::ValueChanged);
        f.root->view()->addSubview(slider);
        f.advance();
    }

    ipr::Point thumb() const {
        const auto rect = slider->thumbRectForBounds(
            slider->bounds(), slider->trackRectForBounds(slider->bounds()), slider->value()
        );
        return {50 + rect.origin.x + rect.size.width / 2, 100 + rect.origin.y + rect.size.height / 2};
    }

    void move(ipr::Point point, PointerKind kind, PointerPhase phase) {
        PointerEvent event;
        event.phase = phase;
        event.identifier = 1;
        event.kind = kind;
        event.timestamp = f.time;
        event.location = point;
        sendTouch(f.scene, event);
        f.advance();
    }
};

// A finger moves ten points before the thumb does, and then the thumb goes with it.
void finger() {
    Screen s;
    const auto from = s.thumb();
    s.move(from, PointerKind::Touch, PointerPhase::Began);
    s.f.advance(0.5);
    s.move({from.x + 6, from.y}, PointerKind::Touch, PointerPhase::Moved);
    require(s.slider->value() == 0.5f && s.changes == 0, "A trembling finger must not move the thumb");
    for (int step = 1; step <= 6; ++step) {
        s.move({from.x + 10 * step, from.y}, PointerKind::Touch, PointerPhase::Moved);
    }
    require(near(s.slider->value(), 0.5 + 50 / 300.0), "The thumb does not go with the finger");
    require(s.changes > 0, "Nobody was told");
    // Let go once it is slow, it stays: nothing is left to catch up with.
    for (const double tremble : {0.01, -0.01, 0.0}) {
        s.move({from.x + 60 + tremble, from.y}, PointerKind::Touch, PointerPhase::Moved);
    }
    s.move({from.x + 60, from.y}, PointerKind::Touch, PointerPhase::Ended);
    s.f.advance(1);
    require(near(s.slider->value(), 0.5 + 50 / 300.0), "It moved after it was let go");
}

// A finger that goes on moving throws it, never past the end.
void thrown() {
    Screen s;
    const auto from = s.thumb();
    s.move(from, PointerKind::Touch, PointerPhase::Began);
    for (int step = 1; step <= 6; ++step) {
        s.move({from.x + 10 * step, from.y}, PointerKind::Touch, PointerPhase::Moved);
    }
    s.move({from.x + 60, from.y}, PointerKind::Touch, PointerPhase::Ended);
    require(s.slider->value() > 0.5 + 60 / 300.0 && s.slider->value() <= 1, "It was not thrown");
}

void mouse() {
    Screen s;
    const auto from = s.thumb();
    s.move(from, PointerKind::Mouse, PointerPhase::Began);
    s.move({from.x + 3, from.y}, PointerKind::Mouse, PointerPhase::Moved);
    require(near(s.slider->value(), 0.51), "A mouse must move the thumb at once");
    s.move({from.x + 3, from.y}, PointerKind::Mouse, PointerPhase::Cancelled);
}
} // namespace

int main() {
    try {
        finger();
        thrown();
        mouse();
        std::cout << "Slider tests passed\n";
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
