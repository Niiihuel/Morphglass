//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Views/RefreshControl/RefreshControl.h"
#include <iostream>

using namespace morphglass;
using namespace morphglass::testing;

namespace {
struct Stage : ComponentScene {
    std::shared_ptr<ScrollView> scrollView = std::make_shared<ScrollView>();
    std::shared_ptr<RefreshControl> control = std::make_shared<RefreshControl>();
    int refreshes = 0;

    Stage() {
        root->view()->addSubview(scrollView);
        scrollView->setFrame({0, 0, 400, 800});
        scrollView->setContentSize({400, 2000});
        scrollView->setContentInset({30, 0, 0, 0});
        scrollView->setContentOffset({0, -30});
        control->addAction([this](const auto &) { ++refreshes; }, ControlEvent::ValueChanged);
        scrollView->setRefreshControl(control);
        advance();
    }

    double offset() const {
        return scrollView->contentOffset().y;
    }

    void pull(double distance) {
        send(PointerPhase::Began, {200, 200});
        for (int step = 1; step <= 20; ++step) {
            send(PointerPhase::Moved, {200, 200 + distance * step / 20});
        }
    }
};

void refreshesOncePerDrag() {
    Stage stage;
    // The content follows about half of the finger's way.
    stage.pull(200);
    require(
        stage.offset() < -90 && !stage.control->isRefreshing(), "A pull under a fifth of the height does not"
    );
    stage.send(PointerPhase::Ended, {200, 400});
    stage.advance(2);
    require(near(stage.offset(), -30) && stage.refreshes == 0, "And returns");
    stage.pull(500);
    require(stage.control->isRefreshing() && stage.refreshes == 1, "A long one refreshes during the drag");
    stage.send(PointerPhase::Moved, {200, 710});
    stage.send(PointerPhase::Ended, {200, 710});
    stage.advance(2);
    require(stage.refreshes == 1, "Once");
    require(near(stage.offset(), -90), "The content rests below the spinner");
    require(near(stage.scrollView->adjustedContentInset().top_, 90), "Which takes room");
    stage.control->endRefreshing();
    stage.advance(2);
    require(near(stage.offset(), -30), "The content returns when it ends");
    require(near(stage.scrollView->adjustedContentInset().top_, 30), "And the room goes");
    const auto turn = stage.control->subviews()[0]->transform();
    stage.advance();
    require(
        turn == lightmorph::Transform3D{} && turn == stage.control->subviews()[0]->transform(),
        "Its spinner rests"
    );
    stage.pull(500);
    require(stage.refreshes == 2, "Another drag refreshes again");
    const double held = stage.offset();
    stage.control->endRefreshing();
    stage.advance();
    require(near(stage.offset(), held, 1), "Ending during a drag does not move the content");
    stage.send(PointerPhase::Moved, {200, 712});
    require(stage.refreshes == 2, "Nor does the same drag refresh again");
    stage.send(PointerPhase::Ended, {200, 712});
    stage.advance(2);
    require(near(stage.offset(), -30), "It returns on release");
}

void refreshesByCode() {
    Stage stage;
    stage.control->beginRefreshing();
    stage.advance();
    require(stage.refreshes == 0, "No event");
    require(near(stage.offset(), -30), "The content does not scroll by itself");
    stage.scrollView->setContentOffset({0, -90}, true);
    stage.advance(1);
    require(near(stage.offset(), -90), "It can scroll to the spinner");
    stage.scrollView->setRefreshControl(nullptr);
    stage.advance(1);
    require(!stage.control->superview(), "Removing the control");
    require(near(stage.scrollView->adjustedContentInset().top_, 30), "Takes its room back");
}
} // namespace

int main() {
    try {
        refreshesOncePerDrag();
        refreshesByCode();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
