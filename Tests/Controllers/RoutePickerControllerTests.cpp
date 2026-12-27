//
//  Created by niihuel on 2026/12/24.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/GestureActions.h"
#include "Tests/Support/TouchInput.h"
#include "Typeset/TextLayout.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Application/WindowScene.h"
#include "Morphglass/Controllers/RoutePickerController/RoutePickerController.h"
#include "Morphglass/Gestures/PanGestureRecognizer/PanGestureRecognizer.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/Slider/Slider.h"
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
using namespace morphglass;

void require(bool condition, const std::string &message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

bool near(double a, double b) {
    return std::abs(a - b) < 1e-6;
}

// A picker of three outputs, the first one selected, presented over a 400 by 800 window: the card's frame
// is {26, 464, 348, 320}, and its rows are 316 points wide from 42 across.
struct Fixture {
    std::shared_ptr<WindowScene> scene = std::make_shared<WindowScene>();
    std::shared_ptr<Window> window = std::make_shared<Window>();
    std::shared_ptr<ViewController> root = std::make_shared<ViewController>();
    std::shared_ptr<RoutePickerController> picker = RoutePickerController::create(
        {{"Phone", nullptr, std::nullopt, 0.25}, {"Earbuds", nullptr, 0.93, 0.5}, {"TV", nullptr}}
    );
    double time = 1;

    Fixture() {
        scene->setBounds({0, 0, 400, 800});
        window->setFrame({0, 0, 400, 800});
        scene->addWindow(window);
        window->setRootViewController(root);
        window->makeKeyAndVisible();
        advance(0.1);
        root->present(picker, true);
    }

    void advance(double duration) {
        for (const double end = time + duration; time < end;) {
            time += 1.0 / 60;
            scene->update(time);
        }
    }

    void send(PointerPhase phase, lightmorph::Point point) {
        PointerEvent sample;
        sample.identifier = 1;
        sample.phase = phase;
        sample.location = point;
        sample.timestamp = time;
        testing::sendTouch(scene, sample);
        advance(0.01);
    }

    // Touches down at `from`, moves by `dx` and `dy` in ten steps, and lifts.
    void drag(lightmorph::Point from, double dx, double dy = 0) {
        send(PointerPhase::Began, from);
        for (int step = 1; (dx != 0 || dy != 0) && step <= 10; ++step) {
            send(PointerPhase::Moved, {from.x + dx * step / 10, from.y + dy * step / 10});
        }
        send(PointerPhase::Ended, {from.x + dx, from.y + dy});
        advance(0.5);
    }

    static double rowY(size_t index) {
        return 464 + 104 + 24 + 56 * static_cast<double>(index);
    }
};

// The card grows from below its bottom edge, passes its size, and settles in its frame; closing keeps it in
// place, and it can open again.
void transitions() {
    Fixture f;
    f.advance(0.1);
    const auto view = f.picker->view();
    require(view->transform().m11 < 0.9, "The card must grow while it opens");
    double largest = 0;
    for (int frame = 0; frame < 40; ++frame) {
        f.advance(1.0 / 60);
        largest = std::max(largest, view->transform().m11);
    }
    require(largest > 1.005 && largest < 1.04, "The card must pass its size slightly");
    require(!f.picker->isTransitioning(), "The card must have opened");
    require(near(view->transform().m11, 1) && view->alpha() == 1, "The open card must rest untransformed");
    const auto size = view->bounds().size;
    require(
        near(view->center().x, 200) && near(view->center().y, 464 + 320 / 2) && near(size.width, 348) &&
            near(size.height, 320),
        "The card must rest at the bottom of the window"
    );

    f.drag({200, 700}, 0);
    require(f.root->presentedViewController() == f.picker, "A tap in the card must not dismiss it");
    f.send(PointerPhase::Began, {200, 200});
    f.send(PointerPhase::Ended, {200, 200});
    f.advance(0.1);
    require(view->transform().m11 > 1 && near(view->transform().m42, 0), "The card must close in place");
    f.advance(0.4);
    require(!f.root->presentedViewController(), "A tap outside the card must dismiss it");
    f.root->present(f.picker, true);
    f.advance(1);
    require(view->alpha() == 1 && near(view->transform().m11, 1), "The card must open again");
}

// A wide window shows the card in its middle, wherever the button is, and it still comes from outside.
void wideWindow() {
    Fixture f;
    f.advance(1);
    f.picker->dismiss(false);
    f.advance(0.1);
    TraitCollection traits;
    traits.horizontalSizeClass = UserInterfaceSizeClass::Regular;
    f.scene->setTraitCollection(traits);
    f.scene->setBounds({0, 0, 1200, 800});
    f.window->setFrame({0, 0, 1200, 800});
    const auto button = std::make_shared<View>();
    button->setFrame({1100, 20, 44, 44});
    f.root->view()->addSubview(button);
    f.picker->setSourceView(button);
    f.root->present(f.picker, true);
    f.advance(0.02);
    const auto view = f.picker->view();
    const auto &transform = view->transform();
    require(
        view->center().y + transform.m42 - transform.m22 * 160 > 700,
        "The card must come from the window's edge"
    );
    f.advance(1);
    require(near(view->center().x, 600) && near(view->center().y, 400), "The card must rest in the middle");
}

void selectionAndVolume() {
    Fixture f;
    f.advance(1);
    std::vector<size_t> selections;
    size_t volumeIndex = 99;
    double volume = -1;
    f.picker->setSelectionHandler([&](size_t index) { selections.push_back(index); });
    f.picker->setVolumeHandler([&](size_t index, double value) {
        volumeIndex = index;
        volume = value;
    });

    f.drag({200, Fixture::rowY(0)}, 0);
    require(selections.empty(), "The selected output must not be chosen again");
    f.drag({200, Fixture::rowY(1)}, 0);
    require(selections == std::vector<size_t>{1}, "A tap must choose the output");
    require(f.picker->selectedIndex() == 1, "The chosen output must be selected");
    require(volume == -1, "A tap must not change the volume");

    // A back swipe or another container's pan, which must leave the volume's drag alone.
    int pans = 0;
    const auto pan = std::make_shared<PanGestureRecognizer>();
    const auto target = testing::addAction(pan, [&](const auto &) { ++pans; });
    f.window->addGestureRecognizer(pan);

    // The first step passes the slop, so nine of the ten move the volume.
    f.drag({150, Fixture::rowY(1)}, 80);
    require(volumeIndex == 1 && near(volume, 0.5 + 72.0 / 316), "The volume must follow the drag");
    require(near(f.picker->routes()[1].volume, volume), "The route must keep its volume");
    require(pans == 0, "Another pan must not take the volume's drag");
    f.drag({150, Fixture::rowY(1)}, 200);
    require(volume == 1, "The volume must stop at its maximum");
    require(selections.size() == 1, "A volume drag must not choose an output");

    f.drag({150, Fixture::rowY(2)}, 80);
    require(volumeIndex == 1, "Only the selected output's volume follows a drag");
    require(pans > 0, "A drag over another output must be free for other pans");
}

// Drags the volume of the selected one of `before` by 72 points after the slop, in ten steps, and gives the
// picker `after` once `step` of them have passed.
struct ChangingDrag {
    Fixture f;
    size_t volumeIndex = 99;
    double volume = -1;

    ChangingDrag(
        std::vector<AudioRoute> before,
        size_t selectedBefore,
        int step,
        std::vector<AudioRoute> after,
        size_t selectedAfter
    ) {
        f.picker->setRoutes(std::move(before), selectedBefore);
        f.advance(1);
        f.picker->setVolumeHandler([this](size_t index, double value) {
            volumeIndex = index;
            volume = value;
        });
        const lightmorph::Point start{150, Fixture::rowY(selectedBefore)};
        f.send(PointerPhase::Began, start);
        for (int moved = 0; moved <= 10; ++moved) {
            if (moved > 0) {
                f.send(PointerPhase::Moved, {start.x + 8 * moved, start.y});
            }
            if (moved == step) {
                f.picker->setRoutes(after, selectedAfter);
                f.advance(0.05);
            }
        }
        f.send(PointerPhase::Ended, {start.x + 80, start.y});
        f.advance(0.5);
    }
};

// The list can change under a finger: the drag goes on while its output is there and selected.
void changingRoutes() {
    const AudioRoute phone{"Phone", nullptr, std::nullopt, 0.25};
    const AudioRoute earbuds{"Earbuds", nullptr, 0.93, 0.5};
    const AudioRoute tv{"TV", nullptr};
    const double interrupted = 0.25 + 32.0 / 316;
    const double complete = 0.25 + 72.0 / 316;

    // An output appears above the dragged one, whose volume in the new list is the one before the drag.
    ChangingDrag moved({phone, earbuds, tv}, 0, 5, {tv, earbuds, phone}, 2);
    require(near(moved.volume, complete), "A new list must not cut the volume's drag");
    require(moved.volumeIndex == 2, "The volume must be reported for the output's new index");
    const auto &routes = moved.f.picker->routes();
    require(near(routes[2].volume, complete), "The dragged output must keep the finger's volume");
    require(routes[0].volume == 0.5 && routes[1].volume == 0.5, "The other outputs must keep their volumes");
    std::vector<size_t> selections;
    moved.f.picker->setSelectionHandler([&](size_t index) { selections.push_back(index); });
    moved.f.drag({200, Fixture::rowY(0)}, 0);
    moved.f.drag({200, Fixture::rowY(2)}, 0);
    require(selections == std::vector<size_t>{0, 2}, "A tap must choose the output at its new index");

    const ChangingDrag pressed({phone, earbuds}, 0, 0, {tv, phone}, 1);
    require(near(pressed.volume, complete), "A list that changes before the drag starts must not stop it");
    const ChangingDrag idle({phone, earbuds}, 0, 5, {phone, earbuds}, 0);
    require(near(idle.volume, complete) && idle.volumeIndex == 0, "The same list must not cut the drag");
    // Eight outputs scroll, and change the card's glass.
    const ChangingDrag scrolling({phone, earbuds}, 0, 5, {phone, tv, tv, tv, tv, tv, tv, tv}, 0);
    require(near(scrolling.volume, complete), "A list that starts to scroll must not cut the drag");
    const ChangingDrag charged({phone, tv}, 0, 5, {{"Phone", nullptr, 0.5, 0.25}, tv}, 0);
    require(near(charged.volume, complete), "A battery that appears must not cut the drag");
    // Of several outputs with one name, the selected one is the dragged one.
    const ChangingDrag twins({tv, {"TV", nullptr, std::nullopt, 0.25}}, 1, 5, {phone, tv, tv}, 2);
    require(near(twins.volume, complete) && twins.volumeIndex == 2, "The selected namesake must go on");

    const ChangingDrag removed({phone, earbuds}, 0, 5, {earbuds, tv}, 0);
    require(near(removed.volume, interrupted), "The drag must end with its output");
    require(removed.f.picker->routes()[0].volume == 0.5, "The drag must not pass to the output in its place");
    const ChangingDrag deselected({phone, earbuds}, 0, 5, {phone, earbuds}, 1);
    require(near(deselected.volume, interrupted), "The drag must end when its output is not selected");
    require(deselected.f.picker->routes()[1].volume == 0.5, "The selected output must keep its volume");
}

// An application that answers each change of the volume with a new list, as from its own model.
void routesFromVolumeHandler() {
    Fixture f;
    f.advance(1);
    double volume = -1;
    f.picker->setVolumeHandler([&](size_t index, double value) {
        volume = value;
        auto routes = f.picker->routes();
        routes[index].batteryLevel = value;
        f.picker->setRoutes(std::move(routes), index);
    });
    f.drag({150, Fixture::rowY(0)}, 80);
    require(near(volume, 0.25 + 72.0 / 316), "A list set by the volume's handler must not cut the drag");
}

// A long list scrolls from the selected output, which keeps its selection and volume.
void scrolling() {
    Fixture f;
    f.picker->setRoutes(std::vector<AudioRoute>(8, {"Speaker", nullptr}), 0);
    f.advance(1);
    std::vector<size_t> selections;
    f.picker->setSelectionHandler([&](size_t index) { selections.push_back(index); });
    f.drag({200, Fixture::rowY(0)}, 0, -300);
    f.advance(2);
    require(selections.empty() && f.picker->routes()[0].volume == 0.5, "A scroll must not change an output");
    // The list rests at its end, where the last output is the lowest one in the card.
    f.drag({200, 464 + 320 - 16 - 24}, 0);
    require(selections == std::vector<size_t>{7}, "The last output must have scrolled into reach");
}

// The first label under `view` that shows `text`.
std::shared_ptr<Label> findLabel(const View &view, const std::string &text) {
    for (const auto &subview : view.subviews()) {
        auto label = std::dynamic_pointer_cast<Label>(subview);
        if (label && label->text() == text) {
            return label;
        }
        if ((label = findLabel(*subview, text))) {
            return label;
        }
    }
    return nullptr;
}

// How many labels show `text` under `view`.
int visibleLabels(const View &view, const std::string &text) {
    int count = 0;
    for (const auto &subview : view.subviews()) {
        if (subview->isHidden()) {
            continue;
        }
        const auto label = std::dynamic_pointer_cast<Label>(subview);
        count += (label && label->text() == text) + visibleLabels(*subview, text);
    }
    return count;
}

// The copy that follows a scrolling title must not show beside one that fits.
void fittingTitle() {
    Fixture f;
    f.picker->setNowPlaying(nullptr, "Solaris", "Artist");
    f.advance(1);
    require(visibleLabels(*f.picker->view(), "Solaris") == 1, "A title that fits must show once");
}

// A title that does not fit rests, scrolls, and rests again once its copy has taken its place.
void scrollingTitle() {
    Fixture f;
    const auto show = [&](const std::string &title) {
        f.picker->setNowPlaying(nullptr, title, "Artist");
        const auto label = findLabel(*f.picker->view(), title);
        require(label != nullptr, "The title must show");
        return label;
    };
    const auto x = [](const Label &label) { return label.center().x - label.bounds().size.width / 2; };
    const auto fitting = show("Song");
    f.advance(5);
    // A title starts after the header's fade.
    require(near(x(*fitting), 4), "A title that fits must stay");
    const std::string longTitle = "A song whose title is far too long for the card's header";
    const auto label = show(longTitle);
    f.advance(2);
    require(visibleLabels(*f.picker->view(), longTitle) == 2, "A long title must show its next copy");
    require(near(x(*label), 4), "A long title must rest first");
    f.advance(2);
    require(x(*label) < -20 && x(*label) > -40, "A long title must scroll");
    // The rest of the turn, whose length is the title's and the gap's, and a second of the next one.
    f.advance((label->bounds().size.width + 40) / 30 - 1 + 1);
    require(near(x(*label), 4), "The title must rest after each turn");
    show("Song");
    f.advance(1);
    require(
        visibleLabels(*f.picker->view(), "Song") == 1, "A title that fits must show once after a long one"
    );
}

void invalidSelection() {
    bool threw = false;
    try {
        RoutePickerController::create({}, 0);
    } catch (const std::invalid_argument &) {
        threw = true;
    }
    require(threw, "A picker without the selected output must be rejected");
}

// On a computer it opens out of its button, and leaves the window alone.
void computer() {
    Fixture f;
    f.advance(1);
    f.picker->dismiss(false);
    f.advance(0.1);
    auto traits = f.scene->traitCollection();
    traits.userInterfaceIdiom = UserInterfaceIdiom::Mac;
    traits.horizontalSizeClass = UserInterfaceSizeClass::Regular;
    f.scene->setTraitCollection(traits);
    f.scene->setBounds({0, 0, 1200, 800});
    f.window->setFrame({0, 0, 1200, 800});
    const auto button = std::make_shared<View>();
    button->setFrame({900, 700, 44, 44});
    f.root->view()->addSubview(button);
    const auto picker = RoutePickerController::create(
        {{"Computer", nullptr, std::nullopt, 0.25}, {"Earbuds", nullptr, 0.93, 0.5}, {"TV", nullptr}}
    );
    picker->setSourceView(button);
    std::vector<size_t> selections;
    size_t volumeIndex = 99;
    double volume = -1;
    picker->setSelectionHandler([&](size_t index) { selections.push_back(index); });
    picker->setVolumeHandler([&](size_t index, double value) {
        volumeIndex = index;
        volume = value;
    });
    f.root->present(picker, true);
    f.advance(1);
    const auto place = [&](const std::shared_ptr<View> &view) {
        const auto origin = view->convertPointToView({0, 0}, f.window).value();
        return lightmorph::Rect{origin.x, origin.y, view->bounds().size.width, view->bounds().size.height};
    };
    const auto panel = place(picker->view());
    require(
        panel.origin.x + 140 > 800 && panel.origin.y > 300 && panel.size.width < 320,
        "It is not beside its button"
    );
    // Found by what they are: the volume, and the outputs.
    std::shared_ptr<Slider> slider;
    std::vector<std::shared_ptr<View>> rows;
    const std::function<void(const std::shared_ptr<View> &)> visit = [&](const auto &view) {
        if (const auto found = std::dynamic_pointer_cast<Slider>(view)) {
            slider = found;
        } else if (std::dynamic_pointer_cast<Control>(view)) {
            rows.push_back(view);
        }
        for (const auto &subview : view->subviews()) {
            visit(subview);
        }
    };
    visit(picker->view());
    require(slider && rows.size() == 3, "It does not have its outputs");
    require(near(slider->value(), 0.25), "The volume is not that of the output in use");
    const auto middle = [&](const std::shared_ptr<View> &view) {
        const auto frame = place(view);
        return lightmorph::Point{
            frame.origin.x + frame.size.width / 2, frame.origin.y + frame.size.height / 2
        };
    };
    f.drag(middle(rows[1]), 0);
    require(selections == std::vector<size_t>{1} && picker->selectedIndex() == 1, "It does not choose");
    require(near(slider->value(), 0.5), "The volume does not go with the output");
    require(f.root->presentedViewController() == picker, "Choosing closes it");
    f.drag(middle(slider), 40);
    require(volumeIndex == 1 && volume > 0.6 && near(picker->routes()[1].volume, volume), "The volume");

    // A list that changes under the finger keeps the volume of the output that stays in use.
    f.send(PointerPhase::Began, middle(slider));
    f.send(PointerPhase::Moved, {middle(slider).x - 20, middle(slider).y});
    f.send(PointerPhase::Moved, {middle(slider).x - 60, middle(slider).y});
    const double dragged = volume;
    picker->setRoutes({{"TV", nullptr}, {"Earbuds", nullptr, 0.9, 0.1}}, 1);
    require(near(picker->routes()[1].volume, dragged), "The new list takes the finger's volume");
    volumeIndex = 99;
    picker->setRoutes({{"TV", nullptr, std::nullopt, 0.3}}, 0);
    f.send(PointerPhase::Moved, {middle(slider).x - 90, middle(slider).y});
    f.send(PointerPhase::Ended, {middle(slider).x - 90, middle(slider).y});
    f.advance(1);
    require(volumeIndex == 99 && near(slider->value(), 0.3), "The drag passes to another output");

    f.send(PointerPhase::Began, {200, 200});
    f.send(PointerPhase::Ended, {200, 200});
    f.advance(1);
    require(!f.root->presentedViewController(), "A press outside does not close it");
}
} // namespace

int main() {
    try {
        transitions();
        wideWindow();
        computer();
        selectionAndVolume();
        changingRoutes();
        routesFromVolumeHandler();
        scrolling();
        fittingTitle();
        if (typeset::TextLayout::isSupported()) {
            scrollingTitle();
        }
        invalidSelection();
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
