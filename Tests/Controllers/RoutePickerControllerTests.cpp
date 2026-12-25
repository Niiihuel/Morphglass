//
//  Created by niihuel on 2026/12/24.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Tests/Support/GestureActions.h"
#include "Tests/Support/TouchInput.h"
#include "Typeset/TextLayout.h"
#include "UiUi/Application/Window.h"
#include "UiUi/Application/WindowScene.h"
#include "UiUi/Controllers/RoutePickerController/RoutePickerController.h"
#include "UiUi/Gestures/PanGestureRecognizer/PanGestureRecognizer.h"
#include "UiUi/Views/Label/Label.h"
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
using namespace uiui;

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

    void send(PointerPhase phase, ipr::Point point) {
        PointerEvent sample;
        sample.identifier = 1;
        sample.phase = phase;
        sample.location = point;
        sample.timestamp = time;
        testing::sendTouch(scene, sample);
        advance(0.01);
    }

    // Touches down at `from`, moves by `dx` and `dy` in ten steps, and lifts.
    void drag(ipr::Point from, double dx, double dy = 0) {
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
} // namespace

int main() {
    try {
        transitions();
        selectionAndVolume();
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
