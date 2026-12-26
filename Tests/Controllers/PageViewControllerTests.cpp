//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Controllers/PageViewController/PageViewController.h"
#include <iostream>
#include <vector>

using namespace morphglass;
using namespace morphglass::testing;

namespace {
class Page final : public ViewController {
    public:
    int appeared = 0;
    int disappeared = 0;

    protected:
    void viewDidAppear(bool animated) override {
        ViewController::viewDidAppear(animated);
        ++appeared;
    }

    void viewDidDisappear(bool animated) override {
        ViewController::viewDidDisappear(animated);
        ++disappeared;
    }
};

class Book final : public PageViewControllerDataSource, public PageViewControllerDelegate {
    public:
    std::vector<std::shared_ptr<Page>> pages;
    std::vector<std::pair<std::shared_ptr<ViewController>, bool>> finished;
    int started = 0;

    explicit Book(size_t count) {
        for (size_t index = 0; index < count; ++index) {
            pages.push_back(std::make_shared<Page>());
        }
    }

    std::shared_ptr<ViewController>
    viewControllerBefore(PageViewController &, const std::shared_ptr<ViewController> &page) override {
        const auto found = std::find(pages.begin(), pages.end(), page);
        return found == pages.begin() ? nullptr : *std::prev(found);
    }

    std::shared_ptr<ViewController>
    viewControllerAfter(PageViewController &, const std::shared_ptr<ViewController> &page) override {
        const auto found = std::next(std::find(pages.begin(), pages.end(), page));
        return found == pages.end() ? nullptr : *found;
    }

    void willTransitionTo(PageViewController &, const std::shared_ptr<ViewController> &) override {
        ++started;
    }

    void didFinishTransitionFrom(
        PageViewController &, const std::shared_ptr<ViewController> &previous, bool completed
    ) override {
        finished.emplace_back(previous, completed);
    }
};

struct Stage : ComponentScene {
    std::shared_ptr<Book> book = std::make_shared<Book>(4);
    std::shared_ptr<PageViewController> pages = std::make_shared<PageViewController>(Axis::Horizontal, 20);

    Stage() {
        pages->setDataSource(book);
        pages->setDelegate(book);
        pages->setViewController(book->pages[0]);
        window->setRootViewController(pages);
        advance();
    }

    void requireShows(size_t index, const std::string &message) {
        require(pages->visibleViewController() == book->pages[index], message + ": the visible page");
        const auto view = book->pages[index]->view();
        const auto origin = view->convertPointToView({0, 0}, window);
        require(origin && near(origin->x, 0) && near(origin->y, 0), message + ": the page's place");
        require(near(view->bounds().size.width, 400) && near(view->bounds().size.height, 800), "Its size");
        for (size_t other = 0; other < book->pages.size(); ++other) {
            const bool visible = book->pages[other]->appearanceState() == AppearanceState::Appeared;
            require(visible == (other == index), message + ": appearance of " + std::to_string(other));
        }
    }
};

// What turns the pages would otherwise blur them under a navigation bar.
void leavesBarsWithoutAnEdge() {
    Stage stage;
    const auto pager = std::dynamic_pointer_cast<ScrollView>(stage.pages->view()->subviews().front());
    require(pager != nullptr, "What turns the pages scrolls");
    require(pager->topEdgeEffect().isHidden() && pager->bottomEdgeEffect().isHidden(), "Without edges");
}

void swipesBetweenNeighbors() {
    Stage stage;
    stage.requireShows(0, "At first");
    require(stage.pages->children().size() == 2, "Only the neighbors are loaded");
    stage.drag({350, 400}, {60, 400});
    stage.advance(2);
    stage.requireShows(1, "After a swipe");
    require(stage.book->started == 1 && stage.book->finished.size() == 1, "The delegate hears one swipe");
    require(
        stage.book->finished[0].first == stage.book->pages[0] && stage.book->finished[0].second,
        "The swipe completed"
    );
    require(stage.pages->children().size() == 3, "Both neighbors are loaded");
    stage.drag({350, 400}, {60, 400});
    stage.advance(2);
    stage.requireShows(2, "After another");
    require(!stage.book->pages[0]->parentViewController(), "A page out of reach is released");
    stage.drag({60, 400}, {350, 400});
    stage.advance(2);
    stage.requireShows(1, "Backwards");
}

void shortDragReturns() {
    Stage stage;
    stage.send(PointerPhase::Began, {300, 400});
    for (int step = 1; step <= 10; ++step) {
        stage.send(PointerPhase::Moved, {300.0 - 6 * step, 400});
    }
    // The finger stops before it lifts.
    for (int step = 0; step < 10; ++step) {
        stage.send(PointerPhase::Moved, {240.0 + step % 2, 400});
    }
    stage.send(PointerPhase::Ended, {240, 400});
    stage.advance(2);
    stage.requireShows(0, "A short drag returns");
    require(
        stage.book->finished.size() == 1 && !stage.book->finished[0].second, "The delegate hears it returned"
    );
    require(stage.book->pages[0]->appeared == 2, "The first page appears again");
    stage.drag({60, 400}, {350, 400});
    stage.advance(2);
    stage.requireShows(0, "There is nothing before the first page");
}

void changesPagesByCode() {
    Stage stage;
    int completed = 0;
    stage.pages->setViewController(
        stage.book->pages[2], PageViewControllerNavigationDirection::Forward, true, [&](bool finished) {
            completed += finished ? 1 : 100;
        }
    );
    stage.advance(0.1);
    require(stage.pages->visibleViewController() == stage.book->pages[0], "The animation runs");
    stage.advance(2);
    require(completed == 1, "The completion runs once");
    stage.requireShows(2, "After an animation");
    require(stage.book->finished.empty(), "The delegate hears only the person's swipes");
    stage.pages->setViewController(stage.book->pages[0]);
    stage.advance();
    stage.requireShows(0, "Without animation");
    stage.pages->setViewController(
        stage.book->pages[1], PageViewControllerNavigationDirection::Forward, true, [&](bool finished) {
            completed += finished ? 1 : 100;
        }
    );
    stage.advance(0.1);
    stage.pages->setViewController(stage.book->pages[3]);
    stage.advance(1);
    require(completed == 101, "An interrupted animation says so");
    stage.requireShows(3, "The last one set stays");
}
} // namespace

int main() {
    try {
        leavesBarsWithoutAnEdge();
        swipesBetweenNeighbors();
        shortDragReturns();
        changesPagesByCode();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
