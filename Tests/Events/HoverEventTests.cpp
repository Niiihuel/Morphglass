//
//  Created by ktiays on 2026/11/14.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Morphglass/Application/Window.h"
#include "Morphglass/Application/WindowScene.h"
#include "Morphglass/Controllers/ViewController.h"
#include "Morphglass/Events/EventDispatcher.h"
#include "Morphglass/Events/Internal/HoverEvent/HoverEvent.h"
#include "Morphglass/Gestures/HoverGestureRecognizer/HoverGestureRecognizer.h"
#include "Morphglass/Gestures/TapGestureRecognizer/TapGestureRecognizer.h"
#include "Morphglass/Interactions/PointerInteraction/PointerInteraction.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
#include "Tests/Support/GestureActions.h"
#include "Tests/Support/TouchInput.h"

using namespace morphglass;

namespace {
void require(bool value, const std::string &message) {
    if (!value) {
        throw std::runtime_error(message);
    }
}

bool recognizingState(GestureState state) {
    return state == GestureState::Began || state == GestureState::Changed;
}

// A view tree: root (400 × 400) holding outer (0, 0, 200, 200), which holds inner at (50, 50, 100, 100) of
// outer, and a sibling at (250, 250, 100, 100) of root.
struct Fixture {
    std::shared_ptr<View> root = std::make_shared<View>();
    std::shared_ptr<View> outer = std::make_shared<View>();
    std::shared_ptr<View> inner = std::make_shared<View>();
    std::shared_ptr<View> sibling = std::make_shared<View>();
    std::shared_ptr<EventDispatcher> dispatcher;
    double time = 1;

    Fixture() {
        root->setFrame({0, 0, 400, 400});
        outer->setFrame({0, 0, 200, 200});
        inner->setFrame({50, 50, 100, 100});
        sibling->setFrame({250, 250, 100, 100});
        root->addSubview(outer);
        outer->addSubview(inner);
        root->addSubview(sibling);
        dispatcher = EventDispatcher::create(root);
    }

    void hover(lightmorph::Point point, KeyModifierFlags modifiers = KeyModifierFlags::None) {
        time += 0.01;
        HoverFrame frame;
        frame.location = point;
        frame.modifiers = static_cast<uint32_t>(modifiers);
        frame.timestamp = time;
        dispatcher->dispatchHover(frame);
    }

    void exit(lightmorph::Point point) {
        time += 0.01;
        HoverFrame frame;
        frame.location = point;
        frame.exited = true;
        frame.timestamp = time;
        dispatcher->dispatchHover(frame);
    }

    void press(PointerPhase phase, lightmorph::Point point) {
        time += 0.01;
        PointerEvent sample;
        sample.identifier = 7;
        sample.phase = phase;
        sample.location = point;
        sample.timestamp = time;
        sample.kind = PointerKind::IndirectPointer;
        sample.buttons = phase == PointerPhase::Ended ? 0 : static_cast<uint32_t>(EventButtonMask::Primary);
        morphglass::testing::sendTouch(dispatcher, sample);
    }
};

struct Recorder {
    std::vector<GestureState> states;
    std::shared_ptr<testing::ActionTarget> target;

    explicit Recorder(const std::shared_ptr<GestureRecognizer> &recognizer) {
        target = testing::addAction(recognizer, [this](auto sender) { states.push_back(sender->state()); });
    }
};

// A recognizer that receives hover events and, unlike HoverGestureRecognizer, can be prevented.
class PreventableHover final : public GestureRecognizer {
    public:
    bool wantsLocked = false;

    bool conformsToHoverEventRespondable() const override {
        return true;
    }

    bool wantsHoverEventsWhilePointerIsLocked() const override {
        return wantsLocked;
    }

    protected:
    void hoverEntered(const Touches &, const Event &) override {
        setState(GestureState::Began);
    }

    void hoverMoved(const Touches &, const Event &) override {
        setState(GestureState::Changed);
    }

    void hoverExited(const Touches &, const Event &) override {
        setState(GestureState::Ended);
    }

    void hoverCancelled(const Touches &, const Event &) override {
        setState(GestureState::Cancelled);
    }
};

// The pointer entering a view begins its recognizers, moving updates those still under it, and leaving
// them, or leaving the window, ends them.
void deliveryAcrossNestedViews() {
    Fixture f;
    auto outerHover = std::make_shared<HoverGestureRecognizer>();
    auto innerHover = std::make_shared<HoverGestureRecognizer>();
    f.outer->addGestureRecognizer(outerHover);
    f.inner->addGestureRecognizer(innerHover);
    Recorder outerLog(outerHover);
    Recorder innerLog(innerHover);

    f.hover({10, 10});
    require(outerHover->state() == GestureState::Began, "Entering the outer view did not begin its hover");
    require(innerHover->state() == GestureState::Possible, "The inner hover began outside its view");
    const auto touch = f.dispatcher->hoverEvent()->hoverTouch();
    require(
        touch && touch->phase() == TouchPhase::RegionEntered && touch->isPointerTouch() &&
            touch->type() == TouchType::IndirectPointer,
        "The hover touch did not enter as a pointer touch"
    );
    f.hover({20, 10});
    require(
        outerHover->state() == GestureState::Changed, "Moving over the outer view did not change its hover"
    );
    require(touch->phase() == TouchPhase::RegionMoved, "The hover touch did not move");
    auto location = outerHover->locationInView(f.outer);
    require(location && location->x == 20 && location->y == 10, "The hover location is not the pointer's");

    // Into the inner view: the inner hover begins; the outer one, which cannot be prevented, keeps
    // updating.
    f.hover({60, 60});
    require(innerHover->state() == GestureState::Began, "Entering the inner view did not begin its hover");
    require(
        outerHover->state() == GestureState::Changed, "The outer hover stopped updating over its subview"
    );
    location = innerHover->locationInView(f.inner);
    require(location && location->x == 10 && location->y == 10, "The inner hover location is wrong");

    // Over a view without recognizers: both exit.
    f.hover({300, 300});
    require(outerLog.states.back() == GestureState::Ended, "Leaving the outer view did not end its hover");
    require(innerLog.states.back() == GestureState::Ended, "Leaving the inner view did not end its hover");

    // Entering again begins a new hover; leaving the window ends it, and the touch leaves the event.
    f.hover({10, 10});
    require(outerHover->state() == GestureState::Began, "Re-entering did not begin the hover again");
    f.exit({10, 10});
    require(outerLog.states.back() == GestureState::Ended, "Leaving the window did not end the hover");
    require(
        f.dispatcher->hoverEvent()->hoverTouch() == nullptr, "The exited touch stayed in the hover event"
    );
}

// The updating recognizers exit when a beginning recognizer in their view's subtree can prevent them;
// HoverGestureRecognizer cannot be prevented.
void preventableRecognizersExitForDeeperOnes() {
    Fixture f;
    auto outer = std::make_shared<PreventableHover>();
    auto inner = std::make_shared<PreventableHover>();
    outer->setSimultaneousRecognition([](auto) { return true; });
    inner->setSimultaneousRecognition([](auto) { return true; });
    f.outer->addGestureRecognizer(outer);
    f.inner->addGestureRecognizer(inner);
    Recorder outerLog(outer);
    f.hover({10, 10});
    require(outer->state() == GestureState::Began, "The preventable outer recognizer did not begin");
    f.hover({60, 60});
    require(inner->state() == GestureState::Began, "The preventable inner recognizer did not begin");
    require(
        outerLog.states.back() == GestureState::Ended,
        "An updating recognizer that the deeper beginning one can prevent did not exit"
    );
}

void pointerLockCancelsAndFilters() {
    Fixture f;
    auto hover = std::make_shared<HoverGestureRecognizer>();
    auto locked = std::make_shared<PreventableHover>();
    locked->wantsLocked = true;
    hover->setSimultaneousRecognition([](auto) { return true; });
    locked->setSimultaneousRecognition([](auto) { return true; });
    f.outer->addGestureRecognizer(hover);
    f.outer->addGestureRecognizer(locked);
    Recorder hoverLog(hover);
    f.hover({10, 10});
    require(hover->state() == GestureState::Began, "The hover did not begin");
    f.dispatcher->setPointerLocked(true);
    require(f.dispatcher->hoverEvent()->isPointerLocked(), "The hover event is not locked");
    require(
        hoverLog.states.back() == GestureState::Cancelled, "Locking the pointer did not cancel the hover"
    );
    f.hover({20, 10});
    require(
        hover->state() == GestureState::Possible, "A hover recognizer began while the pointer was locked"
    );
    require(recognizingState(locked->state()), "A recognizer that wants locked hover events did not begin");
    f.dispatcher->setPointerLocked(false);
    f.hover({30, 10});
    f.hover({40, 10});
    require(recognizingState(hover->state()), "The hover did not begin after the pointer was unlocked");
}

// Only hover events; other recognizers do not conform to hover delivery.
void eventTypesStaySeparate() {
    Fixture f;
    auto hover = std::make_shared<HoverGestureRecognizer>();
    auto tap = std::make_shared<TapGestureRecognizer>();
    f.outer->addGestureRecognizer(hover);
    f.outer->addGestureRecognizer(tap);
    Recorder tapLog(tap);
    f.hover({10, 10});
    require(
        tapLog.states.empty() && tap->numberOfTouches() == 0, "A tap recognizer received the hover event"
    );
    require(f.dispatcher->hoverEvent()->type() == EventType::Hover, "The hover event's type is not 11");
    f.press(PointerPhase::Began, {10, 10});
    require(hover->numberOfTouches() == 0, "The hover recognizer received a touch");
    f.press(PointerPhase::Ended, {10, 10});
    require(
        !tapLog.states.empty() && tapLog.states.back() == GestureState::Ended,
        "The click did not reach the tap recognizer"
    );
}

// The pressed pointer's touch continues the hover touch: while it is down the hover recognizer is paused,
// and the hover resumes when the pointer moves again.
void pressPausesHover() {
    Fixture f;
    auto hover = std::make_shared<HoverGestureRecognizer>();
    f.outer->addGestureRecognizer(hover);
    Recorder log(hover);
    require(hover->pausesWhilePanning(), "A hover recognizer does not pause while panning by default");
    f.hover({10, 10});
    f.press(PointerPhase::Began, {10, 10});
    require(hover->isPaused(), "The hover recognizer is not paused while the pointer is pressed");
    f.press(PointerPhase::Moved, {12, 10});
    require(hover->isPaused(), "The hover recognizer is not paused while the press moves");
    f.press(PointerPhase::Ended, {12, 10});
    require(!hover->isPaused(), "The hover recognizer stayed paused after the press ended");
    const auto actions = log.states.size();
    f.hover({14, 10});
    require(
        log.states.size() == actions + 1 && log.states.back() == GestureState::Changed,
        "The hover did not resume after the press"
    );
}

// Hover entry caches the hover event's buttons and modifiers; the hover recognizer's
// location is zero once it exits.
void cachedPropertiesAndExitLocation() {
    Fixture f;
    auto hover = std::make_shared<HoverGestureRecognizer>();
    f.outer->addGestureRecognizer(hover);
    std::optional<lightmorph::Point> endLocation;
    auto target = testing::addAction(hover, [&](auto sender) {
        if (sender->state() == GestureState::Ended) {
            endLocation = sender->locationInView(nullptr);
        }
    });
    f.hover({10, 10}, KeyModifierFlags::Shift | KeyModifierFlags::Command);
    require(
        hover->modifierFlags() == (KeyModifierFlags::Shift | KeyModifierFlags::Command),
        "The hover recognizer did not take the hover event's modifier flags"
    );
    f.exit({10, 10});
    require(endLocation && endLocation->x == 0 && endLocation->y == 0, "The exited hover kept its location");
}

struct RegionCounter final : PointerInteractionDelegate {
    void willEnterRegion(
        PointerInteraction &, const std::shared_ptr<PointerRegion> &, PointerInteractionAnimator &
    ) override {
        ++entered;
    }

    int entered = 0;
};

// A scene hovers under the platform's cursor too, as a menu's rows need. Pointer interactions, which reshape
// the drawn pointer, wait until the scene draws it.
void platformCursorHoversWithoutPointerInteractions() {
    const auto scene = std::make_shared<WindowScene>();
    const auto window = std::make_shared<Window>();
    const auto controller = std::make_shared<ViewController>();
    scene->setBounds({0, 0, 400, 400});
    scene->addWindow(window);
    window->setFrame({0, 0, 400, 400});
    window->setRootViewController(controller);
    window->makeKeyAndVisible();
    const auto view = std::make_shared<View>();
    controller->view()->addSubview(view);
    view->setFrame({0, 0, 200, 200});
    const auto hover = std::make_shared<HoverGestureRecognizer>();
    view->addGestureRecognizer(hover);
    const auto regions = std::make_shared<RegionCounter>();
    view->addInteraction(std::make_shared<PointerInteraction>(regions));

    scene->dispatchHover({{10, 10}, false, 0, 1});
    require(hover->state() == GestureState::Began, "The platform's cursor did not hover");
    require(regions->entered == 0, "A pointer interaction followed the platform's cursor");
    scene->setDrawsPointer(true);
    scene->dispatchHover({{12, 10}, false, 0, 1.1});
    require(hover->state() == GestureState::Began, "The drawn pointer did not hover");
    require(regions->entered == 1, "The pointer interaction did not follow the drawn pointer");
    scene->dispatchHover({{300, 300}, false, 0, 1.2});
    require(hover->state() == GestureState::Possible, "The hover did not end outside its view");
}

// A view that scrolls from under a resting pointer is not hovered any more, and the one that comes is.
void followsWhatScrolls() {
    const auto scene = std::make_shared<WindowScene>();
    scene->setBounds({0, 0, 400, 400});
    const auto window = std::make_shared<Window>();
    scene->addWindow(window);
    const auto root = std::make_shared<ViewController>();
    window->setRootViewController(root);
    window->setFrame({0, 0, 400, 400});
    window->setHidden(false);
    const auto scrollView = std::make_shared<ScrollView>();
    root->view()->addSubview(scrollView);
    scrollView->setFrame({0, 0, 400, 400});
    scrollView->setContentSize({400, 2000});
    std::vector<std::shared_ptr<HoverGestureRecognizer>> hovers;
    for (const double y : {0, 100}) {
        const auto row = std::make_shared<View>();
        scrollView->addSubview(row);
        row->setFrame({0, y, 400, 100});
        hovers.push_back(std::make_shared<HoverGestureRecognizer>());
        row->addGestureRecognizer(hovers.back());
    }
    double time = 1;
    const auto advance = [&] {
        for (int i = 0; i < 4; ++i) {
            scene->update(time += 1.0 / 60);
        }
    };
    advance();
    HoverFrame frame;
    frame.location = {200, 50};
    frame.timestamp = time;
    scene->dispatchHover(frame);
    advance();
    require(recognizingState(hovers[0]->state()) && !recognizingState(hovers[1]->state()), "The first");
    scrollView->setContentOffset({0, 100}, false);
    advance();
    require(!recognizingState(hovers[0]->state()) && recognizingState(hovers[1]->state()), "The second");
}

} // namespace

int main() {
    const std::vector<std::pair<const char *, void (*)()>> tests{
        {"deliveryAcrossNestedViews", deliveryAcrossNestedViews},
        {"preventableRecognizersExitForDeeperOnes", preventableRecognizersExitForDeeperOnes},
        {"pointerLockCancelsAndFilters", pointerLockCancelsAndFilters},
        {"eventTypesStaySeparate", eventTypesStaySeparate},
        {"pressPausesHover", pressPausesHover},
        {"followsWhatScrolls", followsWhatScrolls},
        {"cachedPropertiesAndExitLocation", cachedPropertiesAndExitLocation},
        {"platformCursorHoversWithoutPointerInteractions", platformCursorHoversWithoutPointerInteractions},
    };
    int failures = 0;
    for (const auto &[name, test] : tests) {
        try {
            test();
        } catch (const std::exception &error) {
            ++failures;
            std::cerr << "[FAIL] " << name << ": " << error.what() << '\n';
        }
    }
    if (failures) {
        return 1;
    }
    std::cout << "Hover event tests passed\n";
    return 0;
}
