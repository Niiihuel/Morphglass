//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Application/Application.h"
#include "Morphglass/Controllers/SplitViewController/SplitViewController.h"
#include "Morphglass/Views/Label/Label.h"
#include <vector>

namespace {
using namespace morphglass;
using namespace morphglass::testing;
using Column = SplitViewController::Column;
using DisplayMode = SplitViewController::DisplayMode;
using SplitBehavior = SplitViewController::SplitBehavior;

class Page final : public ViewController {
    public:
    int appearances = 0;

    protected:
    void viewWillAppear(bool animated) override {
        ViewController::viewWillAppear(animated);
        ++appearances;
    }

    void viewWillDisappear(bool animated) override {
        ViewController::viewWillDisappear(animated);
        --appearances;
    }
};

// Its text keeps to the safe area.
class TextPage final : public ViewController {
    public:
    std::shared_ptr<Label> label = std::make_shared<Label>();

    protected:
    void viewDidLoad() override {
        ViewController::viewDidLoad();
        label->setText("Text");
        view()->addSubview(label);
    }

    void viewDidLayoutSubviews() override {
        ViewController::viewDidLayoutSubviews();
        const auto safe = view()->safeAreaInsets();
        label->setFrame({safe.left + 20, 100, view()->bounds().size.width - safe.left - safe.right - 40, 40});
    }
};

struct Watcher final : SplitViewController::Delegate {
    std::vector<DisplayMode> modes;
    std::vector<Column> shown;
    std::vector<Column> hidden;

    void willChangeToDisplayMode(SplitViewController &, DisplayMode mode) override {
        modes.push_back(mode);
    }

    void willShowColumn(SplitViewController &, Column column) override {
        shown.push_back(column);
    }

    void willHideColumn(SplitViewController &, Column column) override {
        hidden.push_back(column);
    }
};

struct Fixture : ComponentScene {
    std::shared_ptr<SplitViewController> split = std::make_shared<SplitViewController>();
    std::shared_ptr<Page> sidebar = std::make_shared<Page>();
    std::shared_ptr<Page> list = std::make_shared<Page>();
    std::shared_ptr<Page> detail = std::make_shared<Page>();
    std::shared_ptr<Watcher> watcher = std::make_shared<Watcher>();

    Fixture(lightmorph::Size size, bool triple) : ComponentScene(size) {
        setSizeClass(UserInterfaceSizeClass::Regular);
        split->setViewController(sidebar, Column::Primary);
        if (triple) {
            split->setViewController(list, Column::Supplementary);
        }
        split->setViewController(detail, Column::Secondary);
        split->setDelegate(watcher);
        window->setRootViewController(split);
        advance(0.1);
    }

    void setSizeClass(UserInterfaceSizeClass size) {
        TraitCollection traits;
        traits.horizontalSizeClass = size;
        window->setTraitOverrides(traits);
        advance(0.1);
    }

    // Where the column is on the screen.
    lightmorph::Rect frame(Column column) const {
        const auto view = split->navigationController(column)->view();
        if (!view->superview()) {
            return {};
        }
        const auto center = view->center();
        const auto size = view->bounds().size;
        return {center.x - size.width / 2, center.y - size.height / 2, size.width, size.height};
    }

    double safeLeft() const {
        return detail->view()->safeAreaInsets().left;
    }
};

void tiles() {
    Fixture f({1000, 700}, false);
    require(f.split->splitBehavior() == SplitBehavior::Tile, "Two columns fit");
    require(f.split->displayMode() == DisplayMode::OneBesideSecondary, "And both show");
    require(near(f.frame(Column::Primary).size.width, 320), "The sidebar has its preferred width");
    require(near(f.frame(Column::Secondary).size.width, 1000), "The content goes on beneath the sidebar");
    require(near(f.safeLeft(), 320), "Its safe area begins at the sidebar");
    require(f.sidebar->appearances == 1 && f.detail->appearances == 1, "Both have appeared");

    // The button is at the end of the sidebar's bar.
    f.tap({320 - 16 - 22, 22});
    require(f.split->displayMode() == DisplayMode::SecondaryOnly, "The button hides the sidebar");
    const double early = f.frame(Column::Primary).origin.x;
    require(early > -320 && early <= 0, "It slides out");
    f.advance(1);
    require(!f.split->navigationController(Column::Primary)->view()->superview(), "And it is gone");
    require(f.sidebar->appearances == 0, "Its controller knows");
    require(near(f.safeLeft(), 0), "The content has all the width");
    require(
        f.watcher->modes == std::vector{DisplayMode::SecondaryOnly} &&
            f.watcher->hidden == std::vector{Column::Primary},
        "The delegate knows what goes"
    );

    // Now it is at the start of the content's.
    f.tap({20 + 22, 22});
    f.advance(1);
    require(f.split->isShowing(Column::Primary) && f.sidebar->appearances == 1, "The button brings it back");
    require(near(f.frame(Column::Primary).origin.x, 0) && near(f.safeLeft(), 320), "To its place");
}

void contentFollows() {
    Fixture f({1000, 700}, false);
    const auto page = std::make_shared<TextPage>();
    f.split->showDetailViewController(page);
    const auto side = std::make_shared<TextPage>();
    f.split->navigationController(Column::Primary)->setViewControllers({side}, false);
    f.advance(0.1);
    const auto left = [&] { return page->label->center().x - page->label->bounds().size.width / 2; };
    require(near(left(), 340), "Beside the sidebar");
    f.split->hideColumn(Column::Primary);
    f.advance(0.1);
    require(left() > 20 && left() < 340, "The text moves with the sidebar");
    require(
        f.frame(Column::Primary).origin.x < -20 && near(side->label->bounds().size.width, 280) &&
            near(side->label->center().x, 160),
        "The sidebar leaves whole"
    );
    f.advance(2);
    require(near(left(), 20), "To its place: " + std::to_string(left()));
    f.split->showColumn(Column::Primary);
    f.advance(2);
    require(near(left(), 340), "And back: " + std::to_string(left()));
}

void resizes() {
    Fixture f({1000, 700}, false);
    f.drag({320, 300}, {380, 300});
    require(near(f.split->primaryColumnWidth(), 380, 3), "Its edge drags");
    require(near(f.safeLeft(), f.split->primaryColumnWidth()), "The content follows");
    const double width = f.split->primaryColumnWidth();
    f.drag({width, 300}, {700, 300});
    require(near(f.split->primaryColumnWidth(), 400), "To its maximum");
    f.drag({400, 300}, {200, 300});
    require(near(f.split->primaryColumnWidth(), 280), "And its minimum");
    f.drag({280, 300}, {60, 300});
    f.advance(1);
    require(!f.split->isShowing(Column::Primary), "Well below it, the column hides");
    f.split->setColumnWidth({200, 240, 300, 0.25}, Column::Primary);
    f.split->showColumn(Column::Primary, false);
    f.advance(0.1);
    require(near(f.split->primaryColumnWidth(), 250), "A fraction of the width");
}

void overlays() {
    Fixture f({700, 900}, false);
    require(f.split->splitBehavior() == SplitBehavior::Overlay, "There is no room for both");
    require(f.split->displayMode() == DisplayMode::SecondaryOnly, "The content comes first");
    require(f.sidebar->appearances == 0, "The sidebar has not appeared");

    f.split->showColumn(Column::Primary);
    f.advance(1);
    require(f.split->displayMode() == DisplayMode::OneOverSecondary, "It comes over the content");
    require(near(f.safeLeft(), 0), "Which stays as it was");
    f.tap({600, 500});
    f.advance(1);
    require(!f.split->isShowing(Column::Primary), "A tap beside it takes it away");

    // From the edge.
    f.send(PointerPhase::Began, {2, 400});
    for (int step = 1; step <= 10; ++step) {
        f.send(PointerPhase::Moved, {2 + step * 12.0, 400});
    }
    const double x = f.frame(Column::Primary).origin.x;
    require(x > -280 && x < -120, "The sidebar follows the finger: " + std::to_string(x));
    for (int step = 1; step <= 10; ++step) {
        f.send(PointerPhase::Moved, {122 + step * 12.0, 400});
    }
    f.send(PointerPhase::Ended, {242, 400});
    f.advance(1);
    require(near(f.frame(Column::Primary).origin.x, 0), "And stays when it is let go");
    f.drag({500, 400}, {250, 400});
    f.advance(1);
    require(!f.split->isShowing(Column::Primary) && f.sidebar->appearances == 0, "The way back");

    f.split->navigationController(Column::Secondary)->pushViewController(std::make_shared<Page>(), false);
    f.advance(0.1);
    f.drag({2, 400}, {300, 400});
    f.advance(1);
    require(!f.split->isShowing(Column::Primary), "Going back in the content comes first");
    require(f.split->navigationController(Column::Secondary)->viewControllers().size() == 1, "And it did");
}

void threeColumns() {
    Fixture f({1200, 800}, true);
    require(f.split->displayMode() == DisplayMode::TwoBesideSecondary, "The three fit");
    require(
        near(f.frame(Column::Supplementary).origin.x, f.split->primaryColumnWidth()) &&
            near(f.safeLeft(), f.split->primaryColumnWidth() + f.split->supplementaryColumnWidth()),
        "One after the other"
    );
    f.split->hideColumn(Column::Primary);
    f.advance(1);
    require(
        f.split->displayMode() == DisplayMode::OneBesideSecondary &&
            near(f.frame(Column::Supplementary).origin.x, 0),
        "The list takes the sidebar's place"
    );
    f.split->hideColumn(Column::Supplementary);
    f.advance(1);
    require(f.split->displayMode() == DisplayMode::SecondaryOnly, "Alone");
    f.split->showColumn(Column::Primary);
    f.advance(1);
    require(f.split->displayMode() == DisplayMode::TwoBesideSecondary, "The sidebar comes with the list");
    require(f.watcher->shown == std::vector{Column::Primary, Column::Supplementary}, "Both are told");

    f.split->setPreferredSplitBehavior(SplitBehavior::Displace);
    f.advance(0.1);
    require(f.split->displayMode() == DisplayMode::OneBesideSecondary, "One of them at first");
    f.split->showColumn(Column::Primary, false);
    f.advance(0.1);
    require(
        f.split->displayMode() == DisplayMode::TwoDisplaceSecondary &&
            near(f.frame(Column::Secondary).origin.x, f.split->primaryColumnWidth()),
        "The sidebar moves the content out"
    );
    f.split->setPreferredSplitBehavior(SplitBehavior::Overlay);
    f.split->setPreferredDisplayMode(DisplayMode::TwoBesideSecondary);
    f.advance(0.1);
    require(f.split->displayMode() == DisplayMode::TwoOverSecondary, "The mode that the behavior has");
    require(near(f.safeLeft(), 0), "Over the content");
}

void collapses() {
    Fixture f({1200, 800}, true);
    f.setSizeClass(UserInterfaceSizeClass::Compact);
    const auto stack = f.split->navigationController(Column::Primary);
    require(f.split->isCollapsed(), "It collapses");
    require(
        stack->viewControllers() == std::vector<std::shared_ptr<ViewController>>{f.sidebar, f.list, f.detail},
        "The three are one stack"
    );
    require(
        f.split->isShowing(Column::Secondary) && !f.split->isShowing(Column::Primary), "With the content"
    );
    f.split->showColumn(Column::Supplementary, false);
    f.advance(0.1);
    require(stack->topViewController() == f.list, "Back to the list");
    f.split->hideColumn(Column::Supplementary, false);
    f.advance(0.1);
    require(stack->topViewController() == f.sidebar, "And to the sidebar");
    f.split->showColumn(Column::Secondary, false);
    f.advance(0.1);
    require(stack->viewControllers().size() == 3, "Showing the content brings the list before it");
    const auto next = std::make_shared<Page>();
    f.split->showDetailViewController(next);
    f.advance(1);
    require(stack->viewControllers().size() == 3 && stack->topViewController() == next, "Another content");
    f.setSizeClass(UserInterfaceSizeClass::Regular);
    require(
        !f.split->isCollapsed() && stack->viewControllers().size() == 1 &&
            f.split->navigationController(Column::Supplementary)->topViewController() == f.list &&
            f.split->navigationController(Column::Secondary)->topViewController() == next,
        "Each goes back to its column"
    );
}

// A window that was narrow learns that it is not before its views have their new width.
void widensAgain() {
    Fixture f({1000, 700}, false);
    const auto resize = [&](UserInterfaceSizeClass sizeClass, double width) {
        TraitCollection traits;
        traits.horizontalSizeClass = sizeClass;
        f.window->setTraitOverrides(traits);
        f.window->setFrame({0, 0, width, 700});
        f.advance(1);
    };
    resize(UserInterfaceSizeClass::Compact, 500);
    require(f.split->isCollapsed(), "It collapses");
    resize(UserInterfaceSizeClass::Regular, 1000);
    require(f.split->displayMode() == DisplayMode::OneBesideSecondary, "Both columns are back");
    f.tap({320 - 16 - 22, 22});
    require(f.split->displayMode() == DisplayMode::SecondaryOnly, "And the button is in the sidebar");
}

// As on a phone, whose host says that everything is narrow before there is a controller.
void startsCollapsed() {
    ComponentScene f({400, 800});
    TraitCollection traits;
    traits.horizontalSizeClass = UserInterfaceSizeClass::Compact;
    Application::setBaseFallbackTraitCollection(traits);
    f.scene->setTraitCollection(traits);
    const auto split = std::make_shared<SplitViewController>();
    split->setViewController(std::make_shared<Page>(), Column::Primary);
    split->setViewController(std::make_shared<Page>(), Column::Secondary);
    f.window->setRootViewController(split);
    f.advance(0.1);
    require(
        split->isCollapsed() && split->navigationController(Column::Primary)->viewControllers().size() == 2,
        "It loads as one stack"
    );
}

void rightToLeft() {
    Fixture f({1000, 700}, false);
    TraitCollection traits;
    traits.horizontalSizeClass = UserInterfaceSizeClass::Regular;
    traits.layoutDirection = TraitEnvironmentLayoutDirection::RightToLeft;
    f.window->setTraitOverrides(traits);
    f.advance(0.1);
    require(near(f.frame(Column::Primary).origin.x, 680), "The sidebar is at the right");
    require(near(f.detail->view()->safeAreaInsets().right, 320), "The content ends at it");
    f.tap({680 + 16 + 22, 22});
    f.advance(1);
    require(!f.split->isShowing(Column::Primary), "The button is at the other end");
    f.drag({998, 400}, {700, 400});
    f.advance(1);
    require(f.split->isShowing(Column::Primary), "It comes from the right edge");
}
} // namespace

int main() {
    tiles();
    contentFollows();
    resizes();
    overlays();
    threeColumns();
    collapses();
    rightToLeft();
    widensAgain();
    startsCollapsed();
}
