//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Tests/Support/ScrollInput.h"
#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include "Morphglass/Views/NavigationBar/NavigationBar.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include "Morphglass/Views/Switch/Switch.h"
#include "Morphglass/Views/TextField/TextField.h"
#include <cmath>
#include <iostream>

namespace {
using namespace morphglass;
using namespace morphglass::testing;

void setDisplayScale(ComponentScene &scene, double scale) {
    auto traits = scene.scene->traitCollection();
    traits.displayScale = scale;
    scene.scene->setTraitCollection(traits);
}

// The end of the content rarely falls on a pixel, and the offset always does.
void answersATouchAtItsEnd(double scale, double height, double content, double inset = 0) {
    ComponentScene scene;
    setDisplayScale(scene, scale);
    const auto scrollView = std::make_shared<ScrollView>();
    scrollView->setFrame({0, 0, 400, height});
    scrollView->setContentSize({400, content});
    scrollView->setContentInset({0, 0, inset, 0});
    const auto control = std::make_shared<Switch>();
    control->setFrame({40, 900, 63, 28});
    scrollView->addSubview(control);
    scene.root->view()->addSubview(scrollView);
    scene.advance();
    const std::string at = " at " + std::to_string(scale) + ", " + std::to_string(height) + ", " +
                           std::to_string(content) + ", " + std::to_string(inset);

    // Past the end, from where it comes back on its own.
    for (int drag = 0; drag < 3; ++drag) {
        scene.drag({200, 250}, {200, 20});
        scene.advance(0.2);
    }
    scene.advance(3);
    require(
        near(scrollView->contentOffset().y, content + inset - height, 1 / scale),
        "It does not rest at its end" + at
    );
    require(!scrollView->isDecelerating(), "It still moves" + at);
    scene.tap(scene.centerOf(control));
    scene.advance(0.5);
    require(control->isOn(), "A touch at the end does nothing" + at);
}

// A page with less content than room comes back under its large title, whose height is seldom in whole
// pixels.
void restsUnderALargeTitle(double scale, double top) {
    ComponentScene scene({411.43, 914.29});
    auto traits = scene.scene->traitCollection();
    traits.displayScale = scale;
    traits.userInterfaceIdiom = UserInterfaceIdiom::Phone;
    scene.scene->setTraitCollection(traits);
    scene.scene->setSafeAreaInsets({top, 0, 15.24, 0});
    const auto scrollView = std::make_shared<ScrollView>();
    scrollView->setContentSize({411.43, 300});
    scrollView->setAlwaysBounceVertical(true);
    const auto control = std::make_shared<Switch>();
    control->setFrame({40, 240, 63, 28});
    scrollView->addSubview(control);
    const auto page = std::make_shared<ViewController>();
    page->setTitle("Title");
    page->setView(scrollView);
    const auto navigation = std::make_shared<NavigationController>();
    navigation->navigationBar()->setPrefersLargeTitles(true);
    navigation->setViewControllers({page}, false);
    scene.window->setRootViewController(navigation);
    scene.advance(0.5);
    for (int drag = 0; drag < 3; ++drag) {
        scene.drag({200, 600}, {200, 200});
        scene.advance(0.6);
    }
    scene.advance(2);
    const std::string at = " at " + std::to_string(scale) + ", " + std::to_string(top);
    const double pixels = scrollView->contentOffset().y * scale;
    require(near(pixels, std::round(pixels), 1e-6), "It rests between two pixels" + at);
    require(!scrollView->isDecelerating(), "It never comes to rest" + at);
    scene.tap(scene.centerOf(control));
    scene.advance(0.5);
    require(control->isOn(), "A touch does nothing" + at);
}

void closesTheKeyboard() {
    ComponentScene scene;
    const auto scrollView = std::make_shared<ScrollView>();
    scrollView->setFrame({0, 100, 400, 500});
    scrollView->setContentSize({400, 2000});
    const auto field = std::make_shared<TextField>();
    field->setFrame({20, 20, 300, 40});
    scene.root->view()->addSubview(scrollView);
    scene.root->view()->addSubview(field);
    scene.advance();
    field->becomeFirstResponder();
    scene.drag({200, 500}, {200, 300});
    scene.advance(1);
    require(field->isFirstResponder(), "A list closes the keyboard without being asked to");
    scrollView->setKeyboardDismissMode(ScrollViewKeyboardDismissMode::OnDrag);
    for (const auto phase : {InputPhase::Began, InputPhase::Changed, InputPhase::Ended}) {
        scene.scene->dispatchScroll(trackpadScroll({200, 400}, {0, 20}, scene.time, phase));
        scene.advance();
    }
    scene.advance(1);
    require(field->isFirstResponder(), "A trackpad takes the focus from the text");
    scene.drag({200, 500}, {200, 300});
    require(!field->isFirstResponder(), "A drag leaves the keyboard open");
}

// A page that scrolls sideways leaves the swipe that goes back to the navigation while it is at its start.
void goesBackFromItsStart() {
    ComponentScene scene;
    setDisplayScale(scene, 2);
    const auto scrollView = std::make_shared<ScrollView>();
    scrollView->setContentSize({1200, 600});
    scrollView->setContentInset({0, 0.4, 0, 0});
    const auto page = std::make_shared<ViewController>();
    page->setView(scrollView);
    const auto first = std::make_shared<ViewController>();
    const auto navigation = std::make_shared<NavigationController>();
    navigation->setViewControllers({first, page}, false);
    navigation->setModalPresentationStyle(PresentationStyle::FullScreen);
    scene.root->present(navigation, false);
    scene.advance(1);
    const auto swipe = [&](double distance, InputPhase phase) {
        scene.scene->dispatchScroll(trackpadScroll({200, 400}, {distance, 0}, scene.time, phase));
        scene.advance();
    };
    swipe(0, InputPhase::Began);
    for (int step = 0; step < 12; ++step) {
        swipe(25, InputPhase::Changed);
    }
    swipe(0, InputPhase::Ended);
    scene.advance(2);
    require(navigation->topViewController() == first, "A swipe at the start of a page does not go back");
}
} // namespace

int main() {
    try {
        goesBackFromItsStart();
        closesTheKeyboard();
        for (const double scale : {1.0, 1.25, 1.5, 1.75, 2.0, 2.625, 2.75, 3.0, 3.5}) {
            for (const double top : {24.38, 38.1, 59.0}) {
                restsUnderALargeTitle(scale, top);
            }
        }
        for (const double scale : {1.0, 1.5, 2.0, 2.625, 3.0}) {
            for (const double height : {300.0, 300.1, 300.25, 300.4, 301.0, 300.0 + 1.0 / 3}) {
                for (const double content : {1000.0, 1000.2, 1000.5, 1000.9}) {
                    answersATouchAtItsEnd(scale, height, content);
                    answersATouchAtItsEnd(scale, height, content, 83.0 + 1.0 / 7);
                }
            }
        }
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
