//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Interactions/ScrollTransition/ScrollTransitionInteraction.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include <iostream>

namespace {
using namespace morphglass;
using namespace morphglass::testing;
using Transition = ScrollTransitionInteraction;

struct Fixture : ComponentScene {
    std::shared_ptr<ScrollView> scrollView = std::make_shared<ScrollView>();
    std::shared_ptr<View> view = std::make_shared<View>();

    explicit Fixture(lightmorph::Rect frame) {
        scrollView->setContentInsetAdjustmentBehavior(ScrollViewContentInsetAdjustmentBehavior::Never);
        scrollView->setFrame({0, 0, 400, 400});
        scrollView->setContentSize({2000, 2000});
        view->setFrame(frame);
        scrollView->addSubview(view);
        root->view()->addSubview(scrollView);
    }
};

void interactive() {
    Fixture f({0, 350, 100, 100});
    double shown = 9;
    const auto transition = Transition::interactive(
        [&](View &view, double phase) {
            shown = phase;
            view.setTransform(
                lightmorph::Transform3D::scale(1 - 0.5 * std::abs(phase), 1 - 0.5 * std::abs(phase))
            );
        },
        Transition::Axis::Vertical,
        AnimationCurve::Linear
    );
    f.view->addInteraction(transition);
    f.advance();
    require(near(shown, 0.5), "A view that is half in is not half way: " + std::to_string(shown));
    f.scrollView->setContentOffset({0, 25});
    require(near(shown, 0.25), "It does not follow the scrolling");
    f.scrollView->setContentOffset({0, 200});
    require(shown == 0 && f.view->transform() == lightmorph::Transform3D(), "A view that is in is not whole");
    f.scrollView->setContentOffset({0, 425});
    require(near(shown, -0.75), "It does not leave by the top");
    f.scrollView->setContentOffset({0, 900});
    require(shown == -1, "It does not end when it is gone");
    // Content under a bar is not seen.
    f.scrollView->setContentOffset({0, 300});
    f.scrollView->setContentInset({100, 0, 0, 0});
    f.scrollView->setContentOffset({0, 301});
    require(near(shown, -0.51), "The insets do not count: " + std::to_string(shown));
    f.view->removeFromSuperview();
    shown = 9;
    f.scrollView->setContentOffset({0, 0});
    require(shown == 9, "It follows a scroll view it has left");
}

void animated() {
    Fixture f({350, 0, 100, 100});
    f.view->addInteraction(
        Transition::animated(
            [](View &view, double phase) { view.setAlpha(phase == 0 ? 1 : 0.2); },
            Transition::Axis::Horizontal,
            Animation::linear(0.5),
            0.6
        )
    );
    f.advance();
    require(near(f.view->alpha(), 0.2), "The first phase is animated");
    f.scrollView->setContentOffset({30, 0});
    f.advance(0.25);
    require(f.view->alpha() > 0.4 && f.view->alpha() < 0.8, "The change is not animated");
    f.advance(0.5);
    require(f.view->alpha() == 1, "It does not come in");
}
} // namespace

int main() {
    try {
        interactive();
        animated();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
