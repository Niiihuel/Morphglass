//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Controllers/TipPopoverController/TipPopoverController.h"
#include "Morphglass/Images/Image.h"
#include "Morphglass/Views/TipView/TipView.h"
#include <iostream>

namespace {
using namespace morphglass;
using namespace morphglass::testing;

void status() {
    const auto tip = Tip::create("favorites", {.title = "Save as a Favorite"});
    require(tip->status() == Tip::Status::Available, "A tip without a rule waits");
    int opened = 0;
    int changes = 0;
    const auto handler = tip->addStatusHandler([&](Tip &) { ++changes; });
    tip->setRule([&] { return opened >= 3; });
    require(tip->status() == Tip::Status::Pending && changes == 1, "The rule is not asked");
    opened = 3;
    tip->updateStatus();
    require(tip->status() == Tip::Status::Available && changes == 2, "The rule is not asked again");
    tip->removeStatusHandler(handler);
    tip->invalidate(Tip::InvalidationReason::ActionPerformed);
    tip->updateStatus();
    require(tip->status() == Tip::Status::Invalidated && changes == 2, "What is done comes back");
    bool refused = false;
    try {
        Tip::create("", {.title = "Nothing"});
    } catch (const std::invalid_argument &) {
        refused = true;
    }
    require(refused, "A tip without an identifier is taken");
}

void inLine() {
    ComponentScene f;
    int learned = 0;
    const auto tip = Tip::create(
        "edit",
        {.title = "Edit Together",
         .message = "Invite people and everybody sees the changes as they are made.",
         .image = Image::systemNamed("star"),
         .actions = {{"Learn More", [&](Tip &) { ++learned; }}}}
    );
    const auto view = TipView::create(tip);
    const auto size = view->sizeThatFits({360, 0});
    require(size.width == 360 && size.height > 100, "There is no room for the tip");
    view->setFrame({20, 100, size.width, size.height});
    f.root->view()->addSubview(view);
    f.advance();
    require(tip->displayCount() == 1, "Showing it is not counted");
    f.tap({20 + 80, 100 + size.height - 22});
    require(learned == 1 && tip->status() == Tip::Status::Available, "Its action does not run");
    // The arrow takes room beyond the box, at its edge.
    view->setArrowEdge(ScreenEdge::Bottom);
    require(near(view->sizeThatFits({360, 0}).height, size.height + 13), "The arrow takes none of the room");
    view->setArrowEdge(ScreenEdge::Left);
    require(view->sizeThatFits({360, 0}).height >= size.height, "The arrow does not narrow the text");
    view->setArrowEdge(ScreenEdge::Top);
    f.advance();
    require(
        near(f.centerOf(view->subviews().at(2)).y, 100 + 13 + 18 + 10.5, 2), "The arrow is over the text"
    );
    view->setArrowEdge(ScreenEdge::None);
    f.advance();
    f.tap({20 + size.width - 24, 100 + 24});
    require(tip->status() == Tip::Status::Invalidated, "It is not closed");
    require(view->sizeThatFits({360, 0}).height == 0, "A closed tip takes room");
    f.advance(0.1);
    require(!view->isHidden(), "It goes at once");
    f.advance(1);
    require(view->isHidden(), "It stays");

    // Seen as often as it may, it does not come back.
    const auto twice = Tip::create("twice", {.title = "Twice"});
    twice->setMaximumDisplayCount(2);
    const auto other = TipView::create(twice);
    for (int time = 0; time < 2; ++time) {
        require(twice->status() == Tip::Status::Available, "It is gone too soon");
        f.root->view()->addSubview(other);
        f.advance();
        other->removeFromSuperview();
    }
    require(twice->status() == Tip::Status::Invalidated, "It is shown too often");
}

void inPopover() {
    ComponentScene f;
    auto source = std::make_shared<View>();
    source->setFrame({150, 100, 60, 40});
    f.root->view()->addSubview(source);
    const auto tip = Tip::create("popover", {.title = "Here", .message = "Tap it to begin."});
    f.root->present(TipPopoverController::create(tip, source), true);
    f.advance(1);
    require(f.root->presentedViewController() != nullptr, "The popover does not come");
    tip->invalidate(Tip::InvalidationReason::ActionPerformed);
    f.advance(1);
    require(!f.root->presentedViewController(), "The popover stays");

    const auto closed = Tip::create("outside", {.title = "Here"});
    f.root->present(TipPopoverController::create(closed, source), true);
    f.advance(1);
    f.tap({200, 700});
    f.advance(1);
    require(!f.root->presentedViewController(), "A tap outside does not close it");
    require(closed->status() == Tip::Status::Invalidated, "A closed tip would come again");
}
} // namespace

int main() {
    try {
        status();
        inLine();
        inPopover();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
