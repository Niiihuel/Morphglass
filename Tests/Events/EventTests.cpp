//
//  Created by ktiays on 2026/9/19.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Morphglass/Events/EventDispatcher.h"
#include "Morphglass/Views/Control/Control.h"
#include <cmath>
#include <functional>
#include <iostream>
#include <limits>
#include <stdexcept>
#include "Tests/Support/TouchInput.h"

namespace {

void require(bool value, const char *message) {
    if (!value) {
        throw std::runtime_error(message);
    }
}

class Recorder : public morphglass::View {
    public:
    std::vector<morphglass::PointerEvent> events_;
    std::function<bool(const morphglass::PointerEvent &)> handler_;

    bool handlePointerEvent(const morphglass::PointerEvent &event) override {
        events_.push_back(event);
        const auto handler = handler_;
        return handler ? handler(event) : false;
    }
};

void geometryAndOwnership() {
    auto root = std::make_shared<Recorder>();
    root->setFrame({0, 0, 400, 400});
    auto back = std::make_shared<Recorder>();
    auto front = std::make_shared<Recorder>();
    back->setFrame({20, 30, 100, 80});
    front->setFrame({20, 30, 100, 80});
    root->addSubview(back);
    root->addSubview(front);
    require(root->hitTest({25, 35}) == front, "Hit order does not match drawing order");
    front->setHidden(true);
    require(!front->layer()->compositesInParent(), "Hidden view remains composited");
    require(root->hitTest({25, 35}) == back, "Hidden view intercepts pointer");
    front->setHidden(false);
    front->setUserInteractionEnabled(false);
    require(root->hitTest({25, 35}) == back, "Disabled interaction intercepts pointer");
    front->setUserInteractionEnabled(true);
    front->setAlpha(0);
    require(root->hitTest({25, 35}) == back, "Transparent view intercepts pointer");
    front->setAlpha(1);
    front->setBounds({5, 7, 100, 80});
    auto converted = root->convertPointToView({25, 35}, front);
    require(converted && *converted == lightmorph::Point{10, 12}, "Bounds origin conversion incorrect");
    lightmorph::Transform3D transform;
    transform.m11 = 0;
    transform.m12 = 2;
    transform.m21 = -2;
    transform.m22 = 0;
    front->layer()->setTransform(transform);
    const lightmorph::Point original{60, 50};
    converted = front->convertPointToView(original, root);
    require(converted.has_value(), "Affine conversion missing");
    const auto roundTrip = root->convertPointToView(*converted, front);
    require(
        roundTrip && std::abs(roundTrip->x - original.x) < 1e-9 && std::abs(roundTrip->y - original.y) < 1e-9,
        "Affine inverse incorrect"
    );
    require(root->hitTest(*converted) == front, "Transformed hit failed");
    transform.m21 = 0;
    transform.m22 = 0;
    front->layer()->setTransform(transform);
    require(!root->convertPointToView({25, 35}, front), "Singular transform accepted");
    transform = {};
    transform.m14 = 0.01;
    front->layer()->setTransform(transform);
    require(!root->convertPointToView({25, 35}, front), "Perspective hit silently approximated");
    auto detached = std::make_shared<morphglass::View>();
    require(!root->convertPointToView({}, detached), "Disconnected trees converted");
    const auto snapshot = root->subviews();
    const auto layer = front->layer();
    auto parent = front->superview();
    std::weak_ptr<morphglass::View> weakRoot = root;
    root.reset();
    require(!weakRoot.expired(), "Returned parent did not retain lifetime");
    parent.reset();
    require(weakRoot.expired() && !front->superview(), "Child retains parent cycle");
    require(snapshot.size() == 2 && !layer->superlayer(), "Snapshot or layer lifetime broken");
    auto releasedDuringChange = std::make_shared<morphglass::View>();
    const auto retainedLayer = releasedDuringChange->layer();
    std::weak_ptr<morphglass::View> weakReleased = releasedDuringChange;
    int observer = 0;
    retainedLayer->addChangeObserver(&observer, [&releasedDuringChange](lightmorph::LayerChange) {
        releasedDuringChange.reset();
    });
    releasedDuringChange->setFrame({10, 20, 40, 60});
    require(
        weakReleased.expired() && retainedLayer->position() == lightmorph::Point{30, 50},
        "Setter failed when observer released the caller's last reference"
    );
    retainedLayer->removeChangeObserver(&observer);
}

void dispatchAndCancellation() {
    auto root = std::make_shared<Recorder>();
    root->setFrame({0, 0, 400, 400});
    auto child = std::make_shared<Recorder>();
    child->setFrame({20, 30, 100, 80});
    root->addSubview(child);
    auto dispatcher = morphglass::EventDispatcher::create(root);
    morphglass::testing::sendTouch(dispatcher, {1, morphglass::PointerPhase::Began, {25, 35}});
    require(child->events_.back().location == lightmorph::Point{5, 5}, "Target coordinates incorrect");
    bool rejected = false;
    try {
        morphglass::testing::sendTouch(
            dispatcher, {1, morphglass::PointerPhase::Ended, {std::numeric_limits<double>::quiet_NaN(), 0}}
        );
    } catch (const std::invalid_argument &) {
        rejected = true;
    }
    require(rejected && dispatcher->activePointerCount() == 1, "Invalid input changed active capture");
    require(root->events_.back().location == lightmorph::Point{25, 35}, "Parent coordinates incorrect");
    morphglass::testing::sendTouch(dispatcher, {1, morphglass::PointerPhase::Moved, {300, 300}});
    require(
        child->events_.back().phase == morphglass::PointerPhase::Moved, "Pointer capture lost outside bounds"
    );
    const auto delivered = child->events_.size();
    child->removeFromSuperview();
    root->addSubview(child);
    dispatcher->update();
    require(child->events_.size() == delivered, "Removal sent the view a callback");
    require(dispatcher->activePointerCount() == 1, "The touch left the touch map before its contact lifted");
    morphglass::testing::sendTouch(dispatcher, {1, morphglass::PointerPhase::Moved, {30, 35}});
    morphglass::testing::sendTouch(dispatcher, {1, morphglass::PointerPhase::Ended, {25, 35}});
    require(child->events_.size() == delivered, "A cleared touch reached its former view");
    require(dispatcher->activePointerCount() == 0, "The ended touch stayed in the touch map");
    morphglass::testing::sendTouch(dispatcher, {2, morphglass::PointerPhase::Began, {25, 35}});
    child->setHidden(true);
    dispatcher->update();
    morphglass::testing::sendTouch(dispatcher, {2, morphglass::PointerPhase::Moved, {30, 35}});
    require(child->events_.back().phase == morphglass::PointerPhase::Moved, "A hidden view lost its touch");
    morphglass::testing::sendTouch(dispatcher, {2, morphglass::PointerPhase::Ended, {30, 35}});
    require(
        child->events_.back().phase == morphglass::PointerPhase::Ended, "A hidden view missed its touch's end"
    );
    child->setHidden(false);
    morphglass::testing::sendTouch(dispatcher, {3, morphglass::PointerPhase::Began, {25, 35}});
    std::weak_ptr<Recorder> weakChild = child;
    child->removeFromSuperview();
    child.reset();
    require(weakChild.expired(), "A touch strongly retains its removed view");
    dispatcher->update();
    morphglass::testing::sendTouch(dispatcher, {3, morphglass::PointerPhase::Ended, {25, 35}});
    require(dispatcher->activePointerCount() == 0, "The touch of a destroyed view survived its contact");
}

void controlAndReentrancy() {
    auto root = std::make_shared<Recorder>();
    root->setFrame({0, 0, 400, 400});
    auto control = std::make_shared<morphglass::Control>();
    control->setFrame({20, 20, 100, 100});
    root->addSubview(control);
    auto dispatcher = morphglass::EventDispatcher::create(root);
    int actions = 0;
    uint64_t upInside = 0;
    upInside = control->addAction(
        [&actions, &upInside](std::shared_ptr<morphglass::Control> sender) {
            require(sender->isHighlighted() && !sender->isTracking(), "Action runs before tracking ends");
            ++actions;
            sender->removeAction(upInside);
        },
        morphglass::ControlEvent::TouchUpInside
    );
    morphglass::testing::sendTouch(dispatcher, {1, morphglass::PointerPhase::Began, {30, 30}});
    require(control->isHighlighted() && root->events_.empty(), "Control did not consume begin");
    morphglass::testing::sendTouch(dispatcher, {2, morphglass::PointerPhase::Began, {30, 30}});
    morphglass::testing::sendTouch(dispatcher, {2, morphglass::PointerPhase::Ended, {30, 30}});
    require(actions == 0 && control->isHighlighted(), "Second pointer stole control tracking");
    morphglass::testing::sendTouch(dispatcher, {1, morphglass::PointerPhase::Moved, {300, 300}});
    require(!control->isHighlighted(), "Drag outside remains highlighted");
    morphglass::testing::sendTouch(dispatcher, {1, morphglass::PointerPhase::Moved, {30, 30}});
    require(control->isHighlighted(), "Drag inside did not restore highlight");
    morphglass::testing::sendTouch(dispatcher, {1, morphglass::PointerPhase::Ended, {30, 30}});
    require(actions == 1 && !control->isHighlighted(), "Activation failed");
    morphglass::testing::sendTouch(dispatcher, {4, morphglass::PointerPhase::Began, {30, 30}});
    dispatcher->cancelAllPointers();
    require(!control->isHighlighted() && dispatcher->activePointerCount() == 0, "Host cancellation failed");
    morphglass::testing::sendTouch(dispatcher, {5, morphglass::PointerPhase::Began, {30, 30}});
    control->setEnabled(false);
    morphglass::testing::sendTouch(dispatcher, {5, morphglass::PointerPhase::Ended, {30, 30}});
    require(actions == 1 && !control->isHighlighted(), "Disabled control activated");
    control->removeFromSuperview();
    auto child = std::make_shared<Recorder>();
    child->setFrame({20, 20, 100, 100});
    root->addSubview(child);
    std::weak_ptr<morphglass::EventDispatcher> weakDispatcher = dispatcher;
    child->handler_ = [weakDispatcher](const morphglass::PointerEvent &event) {
        if (event.phase == morphglass::PointerPhase::Began) {
            if (auto owner = weakDispatcher.lock()) {
                morphglass::testing::sendTouch(
                    owner, {event.identifier, morphglass::PointerPhase::Ended, {30, 30}}
                );
            }
        }
        return false;
    };
    morphglass::testing::sendTouch(dispatcher, {6, morphglass::PointerPhase::Began, {30, 30}});
    require(
        child->events_.size() == 2 && child->events_[1].phase == morphglass::PointerPhase::Ended,
        "Reentrant dispatch not queued"
    );
    require(dispatcher->activePointerCount() == 0, "Queued end left capture");
    std::weak_ptr<Recorder> weakChild = child;
    child->handler_ = [weakChild, &child](const morphglass::PointerEvent &) {
        if (auto sender = weakChild.lock()) {
            sender->removeFromSuperview();
            child.reset();
        }
        return false;
    };
    const auto rootEvents = root->events_.size();
    morphglass::testing::sendTouch(dispatcher, {7, morphglass::PointerPhase::Began, {30, 30}});
    require(weakChild.expired(), "Delivery retained child after completion");
    require(root->events_.size() >= rootEvents + 1, "Removal interrupted retained responder route");
}

} // namespace

int main() {
    try {
        geometryAndOwnership();
        dispatchAndCancellation();
        controlAndReentrancy();
        std::cout << "Morphglass event tests passed\n";
        return 0;
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
