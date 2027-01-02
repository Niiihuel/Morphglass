//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Tests/Support/ScrollInput.h"
#include "Morphglass/Gestures/PanGestureRecognizer/PanGestureRecognizer.h"
#include "Morphglass/Controllers/TableViewController/TableViewController.h"
#include "Morphglass/Views/LiquidLens/LiquidLensView.h"
#include "Morphglass/Views/Slider/Slider.h"
#include <iostream>

namespace {
using namespace morphglass;
using namespace morphglass::testing;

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

    lightmorph::Point thumb() const {
        const auto rect = slider->thumbRectForBounds(
            slider->bounds(), slider->trackRectForBounds(slider->bounds()), slider->value()
        );
        return {50 + rect.origin.x + rect.size.width / 2, 100 + rect.origin.y + rect.size.height / 2};
    }

    void move(lightmorph::Point point, PointerKind kind, PointerPhase phase) {
        PointerEvent event;
        event.phase = phase;
        event.identifier = 1;
        event.kind = kind;
        event.buttons = kind == PointerKind::Mouse ? 1 : 0;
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

// The thumb stays at its value while an animation changes the width of the list it is in, and after it.
void resized() {
    struct Cell final : TableViewCell {
        std::shared_ptr<Slider> slider = std::make_shared<Slider>();

        void layoutSubviews() override {
            TableViewCell::layoutSubviews();
            if (!slider->superview()) {
                contentView()->addSubview(slider);
                slider->setValue(0.5f);
            }
            slider->setFrame({20, 5, contentView()->bounds().size.width - 40, 34});
        }
    };

    struct List final : TableViewController {
        List() : TableViewController(TableViewStyle::InsetGrouped) {}

        void viewDidLoad() override {
            TableViewController::viewDidLoad();
            tableView()->registerCell("slider", [] { return std::make_shared<Cell>(); });
            tableView()->setRowHeight(44);
        }

        size_t numberOfSections(TableView &) override {
            return 1;
        }

        size_t numberOfRowsInSection(TableView &, size_t) override {
            return 1;
        }

        std::shared_ptr<TableViewCell>
        cellForRowAtIndexPath(TableView &table, const IndexPath &path) override {
            return table.dequeueReusableCell("slider", path);
        }
    };

    ComponentScene f({500, 200});
    const auto list = std::make_shared<List>();
    f.root->addChild(list);
    f.root->view()->addSubview(list->view());
    list->view()->setFrame({200, 0, 300, 200});
    f.advance(0.5);
    const auto cell = std::static_pointer_cast<Cell>(list->tableView()->cellForRowAtIndexPath({0, 0}));
    const auto slider = cell->slider;
    const auto knob = slider->liquidLensView()->allSubviews().front();
    const auto isInTheMiddle = [&] {
        const auto center = knob->superview()->convertPointToView(knob->center(), slider);
        return center && near(center->x, slider->bounds().size.width / 2, 1);
    };
    require(isInTheMiddle(), "The thumb does not begin in the middle");
    for (const double left : {0.0, 160.0, 40.0}) {
        const double before = slider->bounds().size.width;
        View::animateSpring(0.35, 0, 0, 0, {}, [&] {
            list->view()->setFrame({left, 0, 500 - left, 200});
            list->view()->layoutIfNeeded();
        });
        for (int frame = 0; frame < 12; ++frame) {
            f.advance();
            require(isInTheMiddle(), "The thumb leaves its value while the slider changes size");
        }
        f.advance(2);
        require(
            !near(slider->bounds().size.width, before, 10) && isInTheMiddle(),
            "The thumb stays where the slider's old size had it"
        );
    }
}

void mouse() {
    Screen s;
    const auto from = s.thumb();
    require(s.f.scene->prefersPointerAt(from), "The mouse is a finger over a slider");
    s.move(from, PointerKind::Mouse, PointerPhase::Began);
    s.move({from.x + 3, from.y}, PointerKind::Mouse, PointerPhase::Moved);
    require(near(s.slider->value(), 0.5 + 3.0 / 263), "A mouse must move the thumb at once");
    s.move({from.x + 3, from.y}, PointerKind::Mouse, PointerPhase::Cancelled);

    // Without a thumb it goes to where it is pressed, and on from there.
    Screen bare;
    bare.slider->setSliderStyle(SliderStyle::Thumbless);
    bare.f.advance();
    bare.move({275, 117}, PointerKind::Mouse, PointerPhase::Began);
    require(near(bare.slider->value(), 0.75), "It does not go to where a mouse presses");
    bare.move({290, 117}, PointerKind::Mouse, PointerPhase::Moved);
    require(near(bare.slider->value(), 0.8), "It is dragged from where it was before");
    bare.move({290, 117}, PointerKind::Mouse, PointerPhase::Ended);
    bare.f.advance(1);
    require(near(bare.slider->value(), 0.8), "A mouse throws it");
    bare.slider->setThumblessTrack(12, 1.5);
    const auto bar = bare.slider->trackRectForBounds(bare.slider->bounds());
    require(bar.size.height == 12 && near(bar.origin.y, 11), "The bar is not as thick as it is told to be");
}

// A mouse takes the thumb from anywhere on the track, and the thumb is then under it.
void track() {
    Screen s;
    s.move({263, 117}, PointerKind::Mouse, PointerPhase::Began);
    s.f.advance(1);
    require(near(s.thumb().x, 263, 1), "The thumb does not go to where a mouse presses");
    s.move({289, 117}, PointerKind::Mouse, PointerPhase::Moved);
    require(near(s.thumb().x, 289, 1), "The thumb is not under the mouse that drags it");
    s.move({289, 117}, PointerKind::Mouse, PointerPhase::Ended);
    s.f.advance(1);
    const float before = s.slider->value();
    s.move({s.thumb().x + 12, 117}, PointerKind::Mouse, PointerPhase::Began);
    s.move({s.thumb().x + 12, 117}, PointerKind::Mouse, PointerPhase::Ended);
    require(s.slider->value() == before, "It moves when its thumb is pressed");

    Screen finger;
    finger.move({320, 117}, PointerKind::Touch, PointerPhase::Began);
    finger.move({320, 117}, PointerKind::Touch, PointerPhase::Ended);
    require(finger.slider->value() == 0.5f, "A finger that misses the thumb moves it");
}

// It stops only at its marks, also with the arrows.
void ticks() {
    Screen s;
    s.slider->setTicks({1, 0, 0.25f, 0.5f}, true);
    require(s.slider->ticks() == std::vector<float>{0, 0.25f, 0.5f, 1}, "The marks are not in order");
    const auto from = s.thumb();
    s.move(from, PointerKind::Mouse, PointerPhase::Began);
    s.move({from.x - 20, from.y}, PointerKind::Mouse, PointerPhase::Moved);
    require(s.slider->value() == 0.5f && s.changes == 0, "It stops between two marks");
    s.move({from.x - 50, from.y}, PointerKind::Mouse, PointerPhase::Moved);
    require(s.slider->value() == 0.25f && s.changes == 1, "It does not go to the nearest mark");
    s.move({from.x - 50, from.y}, PointerKind::Mouse, PointerPhase::Ended);
    s.f.advance(1);
    s.slider->adjustAccessibilityValue(0.3);
    require(s.slider->value() == 0.5f, "A short step stays at the same mark");
    s.slider->adjustAccessibilityValue(0.45);
    require(s.slider->value() == 0.25f, "A short step back stays at the same mark");
    s.slider->adjustAccessibilityValue(0.9);
    require(s.slider->value() == 1, "It does not go to the mark that it is told");
    s.slider->setTicks({0, 1});
    s.slider->setValue(0.5f);
    s.slider->adjustAccessibilityValue(0.55);
    require(near(s.slider->value(), 0.55), "It stops at marks that are only to be seen");
}

// The wheel along it moves it, and the wheel across it moves what is behind.
void wheel() {
    struct Counter {
        int scrolled = 0;

        void scroll() {
            ++scrolled;
        }
    };

    Screen s;
    s.slider->setSliderStyle(SliderStyle::Thumbless);
    const auto counter = std::make_shared<Counter>();
    const auto behind = std::make_shared<PanGestureRecognizer>();
    behind->setAllowedScrollTypesMask(ScrollTypeMask::All);
    behind->addTarget(counter, &Counter::scroll);
    s.f.root->view()->addGestureRecognizer(behind);
    s.f.advance();
    const auto scroll = [&](lightmorph::Point distance) {
        s.f.scene->dispatchScroll(wheelScroll({200, 117}, distance, s.f.time, InputPhase::Began));
        s.f.advance();
        s.f.scene->dispatchScroll(wheelScroll({200, 117}, {}, s.f.time, InputPhase::Ended));
        s.f.advance(0.5);
    };
    scroll({0, -30});
    require(counter->scrolled > 0 && near(s.slider->value(), 0.5), "It keeps a wheel that does not move it");
    counter->scrolled = 0;
    scroll({30, 0});
    require(counter->scrolled == 0 && s.slider->value() > 0.55, "The wheel does not move it");
}

// It says when it is held and when it is let go, once and after its last value.
void letGo() {
    for (const auto kind : {PointerKind::Touch, PointerKind::Mouse}) {
        for (const bool moves : {false, true}) {
            Screen s;
            std::string events;
            float last = 0;
            const auto note = [&](ControlEvent event, char name) {
                s.slider->addAction([&events, name](const auto &) { events += name; }, event);
            };
            note(ControlEvent::TouchDown, 'd');
            note(ControlEvent::TouchUpInside, 'i');
            note(ControlEvent::TouchUpOutside, 'o');
            note(ControlEvent::TouchCancel, 'c');
            s.slider->addAction([&](const auto &) { last = s.slider->value(); }, ControlEvent::ValueChanged);
            s.slider->addAction(
                [&](const auto &) {
                    require(!moves || last == s.slider->value(), "Its last value was not told");
                    require(!s.slider->isTracking(), "It is still held");
                },
                ControlEvent::TouchUpInside
            );
            const auto from = s.thumb();
            const auto hold = [&](double x, double y, PointerPhase phase) { s.move({x, y}, kind, phase); };
            hold(from.x, from.y, PointerPhase::Began);
            s.f.advance(0.3);
            require(events == "d", "Nobody was told that it is held");
            for (int step = 1; moves && step <= 6; ++step) {
                hold(from.x + 10 * step, from.y, PointerPhase::Moved);
            }
            require(events == "d", "It was let go while it moved");
            hold(from.x + (moves ? 60 : 0), from.y, PointerPhase::Ended);
            s.f.advance(1);
            require(events == "di", "Letting it go was told as " + events);
            const auto now = s.thumb();
            hold(now.x, now.y, PointerPhase::Began);
            s.f.advance(0.3);
            hold(now.x, now.y + 300, PointerPhase::Moved);
            hold(now.x, now.y + 300, PointerPhase::Ended);
            require(events == "dido", "Far from it was told as " + events);
            hold(now.x, now.y, PointerPhase::Began);
            s.f.advance(0.3);
            hold(now.x, now.y, PointerPhase::Cancelled);
            require(events == "didodc", "Taking it away was told as " + events);
        }
    }
}
} // namespace

int main() {
    try {
        letGo();
        finger();
        thrown();
        mouse();
        track();
        ticks();
        wheel();
        resized();
        std::cout << "Slider tests passed\n";
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
