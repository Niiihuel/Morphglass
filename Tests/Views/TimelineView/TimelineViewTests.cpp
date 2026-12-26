//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Views/TimelineView/TimelineView.h"
#include <iostream>

namespace {
using namespace morphglass;
using namespace morphglass::testing;
using namespace std::chrono_literals;
using Date = TimelineSchedule::Date;

void schedules() {
    const Date start{1000s};
    const auto periodic = TimelineSchedule::periodic(start, 10);
    require(periodic.next(start - 5s) == start, "It does not begin at its start");
    require(periodic.next(start) == start + 10s, "A date is its own next one");
    require(periodic.next(start + 25s) == start + 30s, "It does not follow its interval");
    require(
        TimelineSchedule::everyMinute().next(Date{61s}) == Date{120s},
        "The minute does not begin with the clock"
    );
    const auto dates = TimelineSchedule::dates({start + 2s, start});
    require(dates.next(start) == start + 2s && !dates.next(start + 2s), "The dates are not in order");
    bool refused = false;
    try {
        TimelineSchedule::periodic(start, 0);
    } catch (const std::invalid_argument &) {
        refused = true;
    }
    require(refused, "An empty interval is taken");
}

void views() {
    ComponentScene scene;
    int updates = 0;
    Date last;
    const auto content = std::make_shared<View>();
    const auto timeline = TimelineView::create(TimelineSchedule::animation(), content, [&](Date date) {
        ++updates;
        last = date;
    });
    timeline->setFrame({0, 0, 100, 50});
    require(updates == 1, "The first date is not shown");
    scene.root->view()->addSubview(timeline);
    updates = 0;
    scene.advance(0.5);
    require(updates >= 30 && updates <= 32, "It does not change in every frame");
    require(content->bounds().size.width == 100, "The content does not fill it");
    timeline->setPaused(true);
    scene.advance(0.1);
    updates = 0;
    scene.advance(0.5);
    require(updates == 0 && !scene.window->hasPendingAnimations(), "It goes on while it is paused");
    timeline->setSchedule(TimelineSchedule::animation(0.1));
    timeline->setPaused(false);
    updates = 0;
    scene.advance(1);
    require(updates >= 9 && updates <= 11, "It goes faster than its interval: " + std::to_string(updates));

    timeline->setSchedule(TimelineSchedule::periodic(Date{}, 1));
    scene.advance();
    updates = 0;
    require(!scene.window->hasPendingAnimations(), "It asks for frames between two dates");
    scene.advance(5.1);
    // One more when a second of the clock is about to end.
    require(updates == 5 || updates == 6, "It does not follow the clock: " + std::to_string(updates));
    require(last.time_since_epoch() % 1s == 0s, "The date is not that of the schedule");
    timeline->removeFromSuperview();
    updates = 0;
    scene.advance(3);
    require(updates == 0, "It goes on out of the window");
}
} // namespace

int main() {
    try {
        schedules();
        views();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
