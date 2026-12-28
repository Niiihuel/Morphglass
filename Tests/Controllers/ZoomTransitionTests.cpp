//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include <iostream>

namespace {
using namespace morphglass;
using namespace morphglass::testing;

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
    lightmorph::Rect shown() const {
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
    require(f.page->view()->transform() == lightmorph::Transform3D(), "The page stays small");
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
    require(f.page->view()->transform() == lightmorph::Transform3D(), "The page does not come back whole");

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

void draggingStraightDown() {
    Fixture f;
    f.page->setPreferredTransition(
        ZoomTransition{.sourceView = [&](ViewController &) { return f.thumbnail; }, .dragsStraightDown = true}
    );
    f.navigation->pushViewController(f.page, true);
    f.advance(1.5);
    f.send(PointerPhase::Began, {200, 200});
    for (int step = 1; step <= 10; ++step) {
        f.send(PointerPhase::Moved, {200 + step * 8.0, 200 + step * 20.0});
    }
    require(f.navigation->isTransitioning(), "The drag does not take the page");
    const auto held = f.shown();
    require(near(held.origin.x, 0) && near(held.size.width, 400), "It leaves the sides of the screen");
    require(held.origin.y > 100, "The page does not follow the finger");
    // Not over its place either.
    f.send(PointerPhase::Moved, {200, 60});
    require(near(f.shown().origin.y, 0), "It goes up");
    f.send(PointerPhase::Ended, {200, 60});
    f.advance(1.5);
    require(f.navigation->topViewController() == f.page, "It goes with a drag back up");

    f.drag({200, 200}, {260, 600});
    f.advance(1.5);
    require(f.navigation->topViewController() == f.list, "It does not go down");

    f.navigation->pushViewController(f.page, true);
    f.advance(1.5);
    f.drag({40, 400}, {360, 420});
    f.advance(1.5);
    require(f.navigation->topViewController() == f.page, "A drag to the side takes it");
}

// A picture in the middle of the page and its thumbnail are seen in the same place all the way.
void aligning() {
    Fixture f;
    const lightmorph::Rect picture{0, 250, 400, 320};
    f.page->setPreferredTransition(
        ZoomTransition{
            .sourceView = [&](ViewController &) { return f.thumbnail; },
            .alignmentRect = [&](ViewController &) { return std::optional(picture); },
        }
    );
    const auto seen = [&](const std::shared_ptr<View> &view, lightmorph::Rect rect) {
        const auto start = view->convertPointToView(rect.origin, f.window).value();
        const auto end = view->convertPointToView(
                                 {rect.origin.x + rect.size.width, rect.origin.y + rect.size.height}, f.window
        )
                             .value();
        return lightmorph::Rect{start.x, start.y, end.x - start.x, end.y - start.y};
    };
    const auto together = [&] {
        const auto thumbnail = f.page->view()->superview()->subviews().back();
        const auto a = seen(thumbnail, thumbnail->bounds());
        const auto b = seen(f.page->view(), picture);
        require(
            near(a.origin.x, b.origin.x, 0.5) && near(a.origin.y, b.origin.y, 0.5) &&
                near(a.size.width, b.size.width, 0.5),
            "The picture and its thumbnail are apart"
        );
        return b;
    };
    f.navigation->pushViewController(f.page, true);
    f.advance();
    const auto start = together();
    require(near(start.origin.y, 200, 12) && near(start.size.width, 100, 40), "It is not on its source");
    f.advance(0.1);
    const auto middle = together();
    require(middle.size.width > 110 && middle.size.width < 400, "The picture does not grow");
    f.advance(1.5);
    require(near(seen(f.page->view(), picture).origin.y, 250), "The page is not in its place");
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

// A second tap while the page opens does nothing, and neither does one that closes it.
void ignoresASecondRequest() {
    ComponentScene f({400, 800});
    const auto navigation = std::make_shared<NavigationController>();
    const auto first = std::make_shared<ViewController>();
    navigation->setViewControllers({first}, false);
    f.window->setRootViewController(navigation);
    f.advance(0.1);
    std::vector<bool> ended;
    const auto note = [&](bool completed) { ended.push_back(completed); };
    const auto second = std::make_shared<ViewController>();
    navigation->pushViewController(second, true, note);
    f.advance(0.1);
    navigation->pushViewController(std::make_shared<ViewController>(), true, note);
    require(!navigation->popViewController(true, note), "Nothing is popped");
    require(ended == std::vector{false, false}, "The requests are refused");
    f.advance(2);
    require(ended.size() == 3 && ended.back() && navigation->topViewController() == second, "The push ends");

    ended.clear();
    const auto sheet = std::make_shared<ViewController>();
    sheet->setModalPresentationStyle(PresentationStyle::PageSheet);
    navigation->present(sheet, true, note);
    f.advance(0.05);
    f.key(Key::Escape);
    navigation->present(std::make_shared<ViewController>(), true, note);
    require(ended == std::vector{false}, "Another presentation is refused");
    f.advance(2);
    require(navigation->presentedViewController() == sheet, "The sheet stays");
    f.key(Key::Escape);
    f.key(Key::Escape);
    f.advance(2);
    require(!navigation->presentedViewController(), "Escape closes it once");
}

int main() {
    try {
        pushing();
        dragging();
        draggingStraightDown();
        aligning();
        presenting();
        ignoresASecondRequest();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
