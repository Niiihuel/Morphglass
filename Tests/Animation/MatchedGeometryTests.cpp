//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Animation/MatchedGeometry.h"
#include "Morphglass/Views/View/View.h"
#include <iostream>

namespace {
using namespace morphglass;
using namespace morphglass::testing;

// With something in it as large as it.
struct Page : View {
    std::shared_ptr<View> content = std::make_shared<View>();

    void layoutSubviews() override {
        View::layoutSubviews();
        const auto size = bounds().size;
        content->setFrame({0, 0, size.width, size.height});
    }
};

struct Fixture : ComponentScene {
    std::shared_ptr<View> shelf = std::make_shared<View>();
    std::shared_ptr<View> card = std::make_shared<View>();
    std::shared_ptr<Page> page = std::make_shared<Page>();
    std::shared_ptr<MatchedGeometry> matched;

    Fixture() {
        // Each in its own superview.
        shelf->setFrame({50, 500, 300, 200});
        card->setFrame({10, 20, 100, 80});
        page->setFrame({0, 100, 400, 600});
        root->view()->addSubview(shelf);
        shelf->addSubview(card);
        root->view()->addSubview(page);
        page->addSubview(page->content);
        matched = MatchedGeometry::create({card, page});
        advance();
    }

    lightmorph::Rect seen(const std::shared_ptr<View> &view) const {
        const auto size = view->bounds().size;
        const auto center = view->superview()->convertPointToView(view->center(), window).value();
        return {center.x - size.width / 2, center.y - size.height / 2, size.width, size.height};
    }

    bool together() const {
        const auto a = seen(card);
        const auto b = seen(page);
        return near(a.origin.x, b.origin.x, 0.5) && near(a.origin.y, b.origin.y, 0.5) &&
               near(a.size.width, b.size.width, 0.5) && near(a.size.height, b.size.height, 0.5);
    }
};

void opening() {
    Fixture f;
    require(f.page->isHidden() && !f.card->isHidden(), "Both are seen");
    int ended = 0;
    f.matched->show(1, Animation::smooth(0.4), {}, [&](bool) { ++ended; });
    f.advance();
    const auto start = f.seen(f.page);
    require(
        near(start.origin.x, 60, 12) && near(start.origin.y, 520, 40), "The page does not leave the card"
    );
    f.advance(0.1);
    require(f.together(), "They are not one");
    require(f.page->alpha() > 0.1 && f.card->alpha() < 0.9, "One does not fade into the other");
    f.advance(1.5);
    require(ended == 1 && f.card->isHidden() && f.card->alpha() == 1, "The card is not put away");
    require(f.seen(f.page) == lightmorph::Rect{0, 100, 400, 600}, "The page is not in its place");
    require(f.seen(f.card) == lightmorph::Rect{60, 520, 100, 80}, "The card does not wait in its place");
}

void turningBack() {
    Fixture f;
    f.matched->show(1, Animation::smooth(0.5));
    f.advance(0.15);
    const auto before = f.seen(f.page);
    f.matched->show(0, Animation::smooth(0.5));
    f.advance();
    const auto after = f.seen(f.card);
    require(near(before.origin.y, after.origin.y, 40) && f.together(), "It jumps when it turns back");
    f.advance(2);
    require(f.matched->shownIndex() == 0 && f.page->isHidden() && !f.card->isHidden(), "It does not go back");
    require(
        f.seen(f.card) == lightmorph::Rect{60, 520, 100, 80} && f.card->alpha() == 1,
        "The card is out of place"
    );
    require(f.seen(f.page) == lightmorph::Rect{0, 100, 400, 600}, "The page is out of place");
}

// However often it turns, and whenever, they are one all the way.
void turningAgainAndAgain() {
    for (const double first : {0.05, 0.16, 0.3}) {
        for (const double second : {0.03, 0.1, 0.25}) {
            Fixture f;
            size_t shown = 0;
            const auto turn = [&](double seconds) {
                shown = 1 - shown;
                f.matched->show(shown, Animation::bouncy(0.5));
                for (const double end = f.time + seconds; f.time < end;) {
                    f.advance();
                    require(
                        f.card->isHidden() || f.page->isHidden() || f.together(), "They part when they turn"
                    );
                    const auto size = f.page->bounds().size;
                    const auto content = f.page->content->bounds().size;
                    require(
                        near(content.width, size.width, 0.5) && near(content.height, size.height, 0.5),
                        "What the page holds does not go with it"
                    );
                }
            };
            turn(first);
            turn(second);
            turn(second);
            turn(3);
            require(f.seen(f.card) == lightmorph::Rect{60, 520, 100, 80}, "The card is out of place");
            require(f.seen(f.page) == lightmorph::Rect{0, 100, 400, 600}, "The page is out of place");
        }
    }
}

void movingWhatIsShown() {
    Fixture still;
    still.matched->setMatchesSize(false);
    still.matched->show(1, Animation::smooth(0.4));
    still.advance(0.1);
    require(
        still.page->bounds().size == lightmorph::Size{400, 600} &&
            still.card->bounds().size == lightmorph::Size{100, 80},
        "They change size when they should not"
    );

    // The place it goes to changes in the same animation.
    Fixture f;
    f.matched->show(1, Animation::smooth(0.4), [&] { f.page->setFrame({20, 50, 360, 300}); });
    f.advance(0.05);
    require(f.seen(f.page).origin.y > 200, "The page does not begin at the card");
    f.advance(1.5);
    require(f.seen(f.page) == lightmorph::Rect{20, 50, 360, 300}, "It does not go to its new place");
}
} // namespace

int main() {
    try {
        opening();
        turningBack();
        turningAgainAndAgain();
        movingWhatIsShown();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
