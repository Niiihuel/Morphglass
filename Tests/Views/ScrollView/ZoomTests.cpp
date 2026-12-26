//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Gestures/PinchGestureRecognizer/PinchGestureRecognizer.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include <iostream>
#include <limits>

namespace {
using namespace morphglass;
using namespace morphglass::testing;

struct Fixture : ComponentScene, ScrollViewDelegate {
    std::shared_ptr<ScrollView> scrollView = std::make_shared<ScrollView>();
    std::shared_ptr<View> page = std::make_shared<View>();
    int zooms = 0;
    std::string said;

    Fixture() {
        scrollView->setFrame({0, 0, 400, 800});
        page->setFrame({0, 0, 400, 800});
        scrollView->setContentSize({400, 800});
        scrollView->addSubview(page);
        root->view()->addSubview(scrollView);
        // The fixture owns itself.
        delegate = std::shared_ptr<ScrollViewDelegate>(this, [](ScrollViewDelegate *) {});
        scrollView->setDelegate(delegate);
        scrollView->setMinimumZoomScale(1);
        scrollView->setMaximumZoomScale(4);
        advance();
    }

    std::shared_ptr<View> viewForZooming(ScrollView &) override {
        return page;
    }

    void scrollViewWillBeginZooming(ScrollView &, const std::shared_ptr<View> &) override {
        said += "begin ";
    }

    void scrollViewDidZoom(ScrollView &) override {
        ++zooms;
    }

    void scrollViewDidEndZooming(ScrollView &, const std::shared_ptr<View> &, double) override {
        said += "end ";
    }

    void finger(PointerPhase phase, uint64_t identifier, lightmorph::Point point) {
        PointerEvent event;
        event.phase = phase;
        event.identifier = identifier;
        event.timestamp = time;
        event.location = point;
        sendTouch(scene, event);
        advance();
    }

    // Two fingers this far from their middle.
    void spread(PointerPhase phase, lightmorph::Point middle, double distance) {
        finger(phase, 1, {middle.x, middle.y - distance});
        finger(phase, 2, {middle.x, middle.y + distance});
    }

    // What of the page is at a point of the scroll view.
    lightmorph::Point under(lightmorph::Point point) const {
        return scrollView
            ->convertPointToView(
                {point.x + scrollView->contentOffset().x, point.y + scrollView->contentOffset().y}, page
            )
            .value();
    }

    std::shared_ptr<ScrollViewDelegate> delegate;
};

void programmatic() {
    Fixture f;
    require(f.scrollView->pinchGestureRecognizer() != nullptr, "There is nothing to pinch");
    f.scrollView->setZoomScale(2);
    require(
        f.scrollView->zoomScale() == 2 && f.scrollView->contentSize() == lightmorph::Size{800, 1600},
        "It does not zoom"
    );
    const auto middle = f.under({200, 400});
    require(near(middle.x, 200, 1) && near(middle.y, 400, 1), "The middle moves");
    f.scrollView->setZoomScale(9);
    require(f.scrollView->zoomScale() == 4, "It zooms past its limit");

    f.scrollView->zoomToRect({0, 0, 200, 400}, true);
    f.advance(0.1);
    const double way = f.scrollView->zoomScale();
    require(way < 4 && way > 2, "The zoom is not animated");
    f.advance(0.4);
    require(near(f.scrollView->zoomScale(), 2), "The rectangle is not as large as it fits");
    require(f.scrollView->contentOffset() == lightmorph::Point{0, 0}, "The rectangle is not in sight");
    require(f.said == "end end end ", "The ends are not told: " + f.said);

    // Without a view there is nothing to zoom, and without room no pinch.
    f.scrollView->setDelegate(nullptr);
    f.scrollView->setZoomScale(3);
    require(f.scrollView->zoomScale() == 2, "Nothing zooms");
    f.scrollView->setMaximumZoomScale(1);
    require(!f.scrollView->pinchGestureRecognizer(), "There is a pinch without room");
    bool refused = false;
    try {
        f.scrollView->setMinimumZoomScale(0);
    } catch (const std::invalid_argument &) {
        refused = true;
    }
    require(refused, "A scale of nothing is taken");
}

void pinching() {
    Fixture f;
    const lightmorph::Point middle{120, 300};
    f.spread(PointerPhase::Began, middle, 40);
    f.spread(PointerPhase::Moved, middle, 60);
    require(f.scrollView->isZooming(), "A pinch does not zoom");
    const auto held = f.under(middle);
    f.spread(PointerPhase::Moved, middle, 100);
    const auto now = f.under(middle);
    require(f.scrollView->zoomScale() > 1.5 && f.zooms > 0, "The scale does not follow the fingers");
    require(near(now.x, held.x, 1) && near(now.y, held.y, 1), "What is under the fingers slips");
    // The fingers take it along.
    f.spread(PointerPhase::Moved, {150, 340}, 100);
    const auto moved = f.under({150, 340});
    require(near(moved.x, held.x, 1) && near(moved.y, held.y, 1), "The fingers do not take the content");
    const double scale = f.scrollView->zoomScale();
    f.spread(PointerPhase::Ended, {150, 340}, 100);
    f.advance(1);
    require(near(f.scrollView->zoomScale(), scale), "A scale within the limits goes on");
    require(f.said == "begin end ", "The pinch is not told: " + f.said);

    // It drags as any content of that size.
    const auto before = f.scrollView->contentOffset();
    f.drag({300, 400}, {200, 300});
    f.advance(2);
    const auto after = f.scrollView->contentOffset();
    require(after.x > before.x + 50 && after.y > before.y + 50, "The larger content does not scroll");
}

void limits() {
    Fixture f;
    // A pinch of 6 past a maximum of 4 reads 5.333, and one of 0.7 past 1 reads 0.769.
    f.scrollView->setZoomScale(4);
    const lightmorph::Point middle{200, 400};
    f.spread(PointerPhase::Began, middle, 100);
    f.spread(PointerPhase::Moved, middle, 120);
    f.spread(PointerPhase::Moved, middle, 200);
    const double pinched = 4 * f.scrollView->pinchGestureRecognizer()->scale();
    require(pinched > 4.5, "The pinch is too short");
    require(
        near(f.scrollView->zoomScale(), 4 * (2 - 4 / pinched), 0.01), "It does not give past the maximum"
    );
    f.spread(PointerPhase::Ended, middle, 200);
    require(f.scrollView->isZoomBouncing(), "It does not come back");
    f.advance(0.5);
    require(f.scrollView->zoomScale() == 4 && !f.scrollView->isZoomBouncing(), "It stays past the maximum");

    f.scrollView->setZoomScale(1);
    f.spread(PointerPhase::Began, middle, 200);
    f.spread(PointerPhase::Moved, middle, 180);
    f.spread(PointerPhase::Moved, middle, 120);
    const double closed = f.scrollView->pinchGestureRecognizer()->scale();
    require(closed < 0.8, "The pinch is too short");
    require(near(f.scrollView->zoomScale(), 1 / (2 - closed), 0.01), "It does not give past the minimum");
    f.spread(PointerPhase::Ended, middle, 120);
    f.advance(0.5);
    require(
        f.scrollView->zoomScale() == 1 && f.scrollView->contentOffset() == lightmorph::Point{},
        "It stays small"
    );
    require(f.page->center() == lightmorph::Point{200, 400}, "The page is not in its place");

    f.scrollView->setBouncesZoom(false);
    f.spread(PointerPhase::Began, middle, 200);
    f.spread(PointerPhase::Moved, middle, 180);
    f.spread(PointerPhase::Moved, middle, 120);
    require(f.scrollView->zoomScale() == 1, "It bounces when it should not");
    f.spread(PointerPhase::Ended, middle, 120);
}
} // namespace

int main() {
    try {
        programmatic();
        pinching();
        limits();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
