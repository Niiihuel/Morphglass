//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Tests/Support/TouchInput.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Controllers/ViewController.h"
#include <cmath>
#include <stdexcept>
#include <string>

namespace morphglass::testing {
inline void require(bool condition, const std::string &message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

[[nodiscard]] inline bool near(double a, double b, double tolerance = 0.001) {
    return std::abs(a - b) <= tolerance;
}

// Exercise the same responder, gesture and animation paths as a platform host.
struct ComponentScene {
    std::shared_ptr<WindowScene> scene = std::make_shared<WindowScene>();
    std::shared_ptr<Window> window = std::make_shared<Window>();
    std::shared_ptr<ViewController> root = std::make_shared<ViewController>();
    double time = 1;

    explicit ComponentScene(lightmorph::Size size = {400, 800}) {
        scene->setBounds({0, 0, size.width, size.height});
        scene->addWindow(window);
        window->setFrame({0, 0, size.width, size.height});
        window->setRootViewController(root);
        window->makeKeyAndVisible();
        advance();
    }

    // The traits and the safe area of an upright tablet.
    void becomePad() {
        auto traits = scene->traitCollection();
        traits.userInterfaceIdiom = UserInterfaceIdiom::Pad;
        traits.horizontalSizeClass = UserInterfaceSizeClass::Regular;
        scene->setTraitCollection(traits);
        scene->setSafeAreaInsets({32, 0, 20, 0});
        advance();
    }

    void advance(double duration = 1.0 / 60) {
        for (const double end = time + duration; time < end;) {
            time = std::min(end, time + 1.0 / 60);
            scene->update(time);
        }
        window->layoutIfNeeded();
    }

    void send(PointerPhase phase, lightmorph::Point point) {
        PointerEvent event;
        event.phase = phase;
        event.identifier = 1;
        event.timestamp = time;
        event.location = point;
        sendTouch(scene, event);
        advance();
    }

    void tap(lightmorph::Point point) {
        send(PointerPhase::Began, point);
        send(PointerPhase::Ended, point);
    }

    void drag(lightmorph::Point from, lightmorph::Point to) {
        send(PointerPhase::Began, from);
        for (int step = 1; step <= 10; ++step) {
            send(
                PointerPhase::Moved,
                {from.x + (to.x - from.x) * step / 10, from.y + (to.y - from.y) * step / 10}
            );
        }
        send(PointerPhase::Ended, to);
    }

    lightmorph::Point centerOf(const std::shared_ptr<View> &view) const {
        return view->superview()->convertPointToView(view->center(), window).value();
    }

    bool key(Key key, uint32_t modifiers = 0, std::string characters = {}) {
        const bool handled = scene->dispatchKey({key, true, false, modifiers, characters});
        scene->dispatchKey({key, false, false, modifiers, std::move(characters)});
        advance();
        return handled;
    }
};
} // namespace morphglass::testing
