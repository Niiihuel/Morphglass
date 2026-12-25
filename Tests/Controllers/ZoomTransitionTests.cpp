//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "UiUi/Controllers/NavigationController/NavigationController.h"
#include "UiUi/Views/ScrollView/ScrollView.h"
#include <iostream>

namespace {
using namespace uiui;
using namespace uiui::testing;

struct Fixture : ComponentScene {
    std::shared_ptr<NavigationController> navigation = std::make_shared<NavigationController>();
    std::shared_ptr<ViewController> list = std::make_shared<ViewController>();
    std::shared_ptr<ViewController> page = std::make_shared<ViewController>();
    std::shared_ptr<View> thumbnail = std::make_shared<View>();
    std::shared_ptr<ScrollView> scrollView;

    Fixture() {
        window->setRootViewController(navigation);
        thumbnail->setFrame({20, 200, 100, 80});
        thumbnail->setBackgroundColor(Color::red());
        thumbnail->layer()->setCornerRadii({12, 12, 12, 12});
        list->view()->addSubview(thumbnail);
        page->view()->setBackgroundColor(Color::blue());
        page->setPreferredTransition(ZoomTransition{[this](ViewController &) { return thumbnail; }});
        navigation->pushViewController(list, false);
        advance();
    }

    // Where the page is seen.
    ipr::Rect shown() const {
        const auto view = page->view();
        const auto card = view->superview();
        const auto start = card->convertPointToView({0, 0}, window).value();
        return {start.x, start.y, card->bounds().size.width, card->bounds().size.height};
    }

    void scroll() {
        scrollView = std::make_shared<ScrollView>();
        scrollView->setFrame({0, 0, 400, 800});
        scrollView->setContentSize({400, 3000});
        page->view()->addSubview(scrollView);
    }
};

void pushing() {
    Fixture f;
    f.navigation->pushViewController(f.page, true);
    f.advance();
    const auto start = f.shown();
    require(
        near(start.origin.x, 20, 12) && near(start.size.width, 100, 40), "The page does not leave its source"
    );
    require(
        f.page->view()->superview()->layer()->cornerRadii().topLeft > 8, "The card does not have its corners"
    );
    f.advance(0.12);
    const auto middle = f.shown();
    require(middle.size.width > 150 && middle.size.width < 400, "The card does not grow");
    // The page keeps its layout and is seen smaller.
    require(near(f.page->view()->bounds().size.width, 400), "The page is laid out again");
    f.advance(1);
    require(
        f.navigation->topViewController() == f.page && !f.navigation->isTransitioning(), "It does not end"
    );
    require(f.page->view()->transform() == ipr::Transform3D(), "The page stays small");
    require(near(f.page->view()->bounds().size.width, 400), "The page is not whole");

    // The back button takes it to the thumbnail, wherever it is then.
    f.thumbnail->setCenter({300, 600});
    f.navigation->popViewController(true);
    f.advance(0.3);
    const auto end = f.shown();
    require(end.origin.x > 180 && end.origin.y > 400, "It does not go back to its source");
    f.advance(1);
    require(f.navigation->topViewController() == f.list && f.thumbnail->alpha() == 1, "It does not go back");
    require(!f.page->view()->superview(), "The page stays");
}

void dragging() {
    Fixture f;
    f.scroll();
    f.navigation->pushViewController(f.page, true);
    f.advance(1.5);
    // A short drag lets it come back.
    f.send(PointerPhase::Began, {200, 300});
    for (int step = 1; step <= 6; ++step) {
        f.send(PointerPhase::Moved, {200, 300 + step * 10.0});
    }
    require(f.navigation->isTransitioning(), "The drag does not take the page");
    const auto held = f.shown();
    require(held.size.width < 400 && held.origin.y > 20, "The page does not follow the finger");
    require(
        f.scrollView->contentOffset().y <= 0.5 && f.scrollView->contentOffset().y > -70,
        "The page scrolls too"
    );
    f.advance(0.3);
    f.send(PointerPhase::Moved, {200, 361});
    f.send(PointerPhase::Ended, {200, 361});
    f.advance(1.5);
    require(
        f.navigation->topViewController() == f.page && !f.navigation->isTransitioning(),
        "It goes for so little"
    );
    require(f.page->view()->transform() == ipr::Transform3D(), "The page does not come back whole");

    // Content that is not at its start scrolls.
    f.scrollView->setContentOffset({0, 500});
    f.drag({200, 300}, {200, 500});
    f.advance(1);
    require(f.navigation->topViewController() == f.page, "Scrolling takes the page away");
    require(f.scrollView->contentOffset().y < 480, "The page does not scroll");
    f.scrollView->setContentOffset(f.scrollView->minimumContentOffset());
    f.advance(0.5);

    f.drag({200, 200}, {260, 600});
    f.advance(1.5);
    require(
        f.navigation->topViewController() == f.list && !f.navigation->isTransitioning(), "It does not let go"
    );

    // Towards the back button too.
    f.navigation->pushViewController(f.page, true);
    f.advance(1.5);
    f.drag({40, 400}, {360, 420});
    f.advance(1.5);
    require(f.navigation->topViewController() == f.list, "A drag to the side does not take it back");
}

void presenting() {
    Fixture f;
    f.scene->setSafeAreaInsets({50, 0, 30, 0});
    f.page->setModalPresentationStyle(PresentationStyle::FullScreen);
    f.navigation->present(f.page, true);
    f.advance();
    require(f.shown().size.width < 160, "A presented page does not leave its source");
    // It is laid out as it is at the end while it moves.
    const auto safe = f.window->safeAreaInsets();
    require(safe.top > 0 && f.page->view()->safeAreaInsets() == safe, "The safe area moves with the card");
    f.advance(1.5);
    require(f.navigation->presentedViewController() == f.page, "It is not presented");
    f.drag({200, 200}, {200, 600});
    f.advance(1.5);
    require(!f.navigation->presentedViewController(), "It is not dismissed");
    require(f.navigation->view()->window() != nullptr, "What was behind does not come back");

    // Without a source it does as any other.
    f.page->setPreferredTransition(ZoomTransition{[](ViewController &) { return nullptr; }});
    f.navigation->pushViewController(f.page, true);
    f.advance(0.1);
    require(near(f.page->view()->bounds().size.width, 400), "It zooms from nothing");
    f.advance(1);
    f.drag({200, 200}, {200, 600});
    f.advance(1);
    require(f.navigation->topViewController() == f.page, "It is dragged to nothing");
    bool refused = false;
    try {
        f.page->setPreferredTransition(ZoomTransition{});
    } catch (const std::invalid_argument &) {
        refused = true;
    }
    require(refused, "A zoom from nowhere is taken");
}
} // namespace

int main() {
    try {
        pushing();
        dragging();
        presenting();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
