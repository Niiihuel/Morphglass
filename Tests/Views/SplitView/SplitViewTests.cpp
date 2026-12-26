//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Views/SplitView/SplitView.h"
#include <iostream>

namespace {
using namespace morphglass;
using namespace morphglass::testing;

std::shared_ptr<View> pane() {
    return std::make_shared<View>();
}

void sideBySide() {
    ComponentScene f({602, 400});
    const auto first = pane();
    const auto split = SplitView::create(
        Axis::Horizontal,
        {{.view = first, .minimumLength = 100, .maximumLength = 300, .length = 150},
         {.view = pane()},
         {.view = pane(), .minimumLength = 120}}
    );
    int changes = 0;
    split->setResizeHandler([&] { ++changes; });
    split->setFrame({0, 0, 602, 400});
    f.root->view()->addSubview(split);
    f.advance();
    require(split->lengths() == std::vector<double>{150, 225, 225}, "The panes do not begin as asked");

    f.drag({150, 200}, {190, 200});
    f.advance();
    require(changes > 0 && near(split->lengths()[0], 188, 3), "The divider does not drag");
    require(
        near(split->lengths()[2], 225) && near(first->bounds().size.width, split->lengths()[0]),
        "The far one moves"
    );
    f.drag({split->lengths()[0], 200}, {600, 200});
    require(near(split->lengths()[0], 300) && near(split->lengths()[1], 75), "It goes past its maximum");
    split->setLength(1, 10);
    require(near(split->lengths()[1], 60), "It goes under its minimum");

    // They keep their parts, within their limits.
    split->setFrame({0, 0, 302, 400});
    f.advance();
    const auto small = split->lengths();
    require(near(small[0] + small[1] + small[2], 300, 0.01), "The panes do not fill it");
    require(small[1] == 60 && small[2] >= 120 && small[0] >= 100, "A pane is under its minimum");
    split->setFrame({0, 0, 602, 400});
    f.advance();
    require(near(split->lengths()[1], 60, 0.01), "They do not come back");

    TraitCollection traits;
    traits.layoutDirection = TraitEnvironmentLayoutDirection::RightToLeft;
    f.window->setTraitOverrides(traits);
    f.advance();
    require(first->center().x > 400, "The first pane is not at the right");
    const double before = split->lengths()[0];
    const double divider = 602 - before;
    f.drag({divider, 200}, {divider + 50, 200});
    require(split->lengths()[0] < before - 30, "The divider goes the other way");
}

void oneAboveTheOther() {
    ComponentScene f({400, 601});
    const auto below = pane();
    const auto split = SplitView::create(Axis::Vertical, {{.view = pane()}, {.view = below}});
    split->setFrame({0, 0, 400, 601});
    f.root->view()->addSubview(split);
    f.advance();
    f.drag({200, 300}, {200, 400});
    f.advance();
    require(
        near(below->bounds().size.height, 200, 4) && below->bounds().size.width == 400, "It does not go down"
    );
    bool refused = false;
    try {
        SplitView::create(Axis::Vertical, {{.view = nullptr}});
    } catch (const std::invalid_argument &) {
        refused = true;
    }
    require(refused, "A pane without a view is taken");
}
} // namespace

int main() {
    try {
        sideBySide();
        oneAboveTheOther();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
