//
//  Created by ktiays on 2026/9/19.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Morphglass/Views/View/View.h"
#include "Morphglass/Views/View/LayoutStatistics.h"
#include "Morphglass/Application/WindowScene.h"
#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include <cmath>
#include <iostream>
#include <numbers>
#include <stdexcept>

namespace {

void require(bool condition, const char *message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

class LayoutView : public morphglass::View {
    public:
    int count_ = 0;
    bool invalidateDuringLayout_ = false;

    protected:
    void layoutSubviews() override {
        ++count_;
        if (invalidateDuringLayout_) {
            setNeedsLayout();
            layoutIfNeeded();
        }
    }
};

void runTests() {
    auto first = std::make_shared<LayoutView>();
    auto second = std::make_shared<morphglass::View>();
    auto child = std::make_shared<LayoutView>();
    first->addSubview(child);
    require(child->superview() == first, "View parent missing");
    require(child->layer()->superlayer() == first->layer().get(), "Layer parent missing");
    auto sibling = std::make_shared<morphglass::View>();
    first->addSubview(sibling);
    first->addSubview(child);
    require(first->subviews().size() == 2 && first->subviews().back() == child, "View reorder failed");
    require(first->layer()->sublayers().back() == child->layer(), "Layer reorder failed");
    bool rejected = false;
    try {
        child->addSubview(first);
    } catch (const std::invalid_argument &) {
        rejected = true;
    }
    require(rejected && child->superview() == first, "Cycle changed hierarchy");
    second->addSubview(child);
    require(first->subviews().size() == 1 && child->superview() == second, "Reparent failed");
    require(child->layer()->superlayer() == second->layer().get(), "Layer reparent failed");
    child->removeFromSuperview();
    require(second->subviews().empty() && !child->layer()->superlayer(), "Removal failed");
    second->addSubview(child);
    auto retainedLayer = second->layer();
    second.reset();
    require(!child->superview() && !child->layer()->superlayer(), "Destroyed parent retained attachment");
    require(retainedLayer->sublayers().empty(), "Retained parent layer retained child");

    first->addSubview(child);
    first->layoutIfNeeded();
    require(first->count_ == 1 && child->count_ == 1, "Initial layout missing");
    first->layoutIfNeeded();
    require(first->count_ == 1, "Clean view laid out twice");
    child->layer()->setBounds({5, 6, 100, 80});
    first->layoutIfNeeded();
    require(child->count_ == 2 && first->count_ == 1, "Direct layer bounds not observed");
    child->invalidateDuringLayout_ = true;
    child->setNeedsLayout();
    first->layoutIfNeeded();
    require(child->count_ == 3 && child->needsLayout(), "Reentrant layout lost invalidation");
    child->invalidateDuringLayout_ = false;
    first->layoutIfNeeded();
    require(child->count_ == 4 && !child->needsLayout(), "Deferred layout missing");
    child->setFrame({10, 20, 100, 80});
    require(child->center() == lightmorph::Point{60, 60}, "Frame not delegated to Lightmorph");
    child->setAlpha(0.5);
    child->setClipsToBounds(true);
    require(child->layer()->opacity() == 0.5 && child->layer()->clipToBounds(), "Properties diverged");
}

} // namespace

class MarginView : public morphglass::View {
    public:
    int changes_ = 0;

    void layoutMarginsDidChange() override {
        ++changes_;
    }
};

// Layout margin resolution across plain views, windows, safe areas, and view controllers.
void layoutMarginTests() {
    const auto equal = [](morphglass::EdgeInsets a, morphglass::EdgeInsets b) {
        return std::abs(a.top - b.top) < 1e-9 && std::abs(a.left - b.left) < 1e-9 &&
               std::abs(a.bottom - b.bottom) < 1e-9 && std::abs(a.right - b.right) < 1e-9;
    };
    auto plain = std::make_shared<morphglass::View>();
    require(equal(plain->layoutMargins(), {8, 8, 8, 8}), "A plain view has 8-point margins");

    auto scene = std::make_shared<morphglass::WindowScene>();
    auto window = std::make_shared<morphglass::Window>();
    scene->setBounds({0, 0, 402, 874});
    scene->setSafeAreaInsets({62, 0, 34, 0});
    scene->addWindow(window);
    window->setFrame({0, 0, 402, 874});
    auto controller = std::make_shared<morphglass::ViewController>();
    window->setRootViewController(controller);
    window->makeKeyAndVisible();
    window->layoutIfNeeded();
    auto root = controller->view();
    require(
        equal(root->layoutMargins(), {62, 16, 34, 16}),
        "A 402-point root view has 16-point margins inside the safe area"
    );
    auto wide = std::make_shared<morphglass::WindowScene>();
    auto wideWindow = std::make_shared<morphglass::Window>();
    wide->setBounds({0, 0, 440, 956});
    wide->addWindow(wideWindow);
    wideWindow->setFrame({0, 0, 440, 956});
    auto wideController = std::make_shared<morphglass::ViewController>();
    wideWindow->setRootViewController(wideController);
    wideWindow->makeKeyAndVisible();
    wideWindow->layoutIfNeeded();
    require(
        wideController->systemMinimumLayoutMargins().leading == 20, "A wider root view has 20-point margins"
    );
    wide->setSafeAreaInsets({0, 62, 21, 62});
    wideWindow->layoutIfNeeded();
    require(
        wideController->systemMinimumLayoutMargins().leading == 16, "Safe areas on both sides use 16 points"
    );
    controller->setViewRespectsSystemMinimumLayoutMargins(false);
    require(
        equal(root->layoutMargins(), {62, 0, 34, 0}),
        "Without the system minimum a root view's margins are its safe area"
    );
    controller->setViewRespectsSystemMinimumLayoutMargins(true);

    auto child = std::make_shared<MarginView>();
    child->setLayoutMargins({0, 0, 0, 0});
    child->setPreservesSuperviewLayoutMargins(true);
    root->addSubview(child);
    child->setFrame({0, 100, 402, 100});
    require(
        equal(child->layoutMargins(), {0, 16, 0, 16}),
        "A preserving view takes the superview margins at its edges"
    );
    child->setFrame({5, 100, 392, 100});
    require(
        equal(child->layoutMargins(), {0, 11, 0, 11}), "Inherited margins shrink by the distance to the edge"
    );
    child->setFrame({30, 100, 342, 100});
    require(
        equal(child->layoutMargins(), {0, 0, 0, 0}), "Margins that do not reach the view are not inherited"
    );
    child->setPreservesSuperviewLayoutMargins(false);
    child->setFrame({0, 0, 402, 100});
    require(equal(child->layoutMargins(), {62, 0, 0, 0}), "The safe area adds to a view's own margins");
    child->setInsetsLayoutMarginsFromSafeArea(false);
    require(equal(child->layoutMargins(), {0, 0, 0, 0}), "Margins can ignore the safe area");
    child->setDirectionalLayoutMargins({1, 2, 3, 4});
    require(equal(child->layoutMargins(), {1, 2, 3, 4}), "Directional margins map leading to left");
    window->layoutIfNeeded();
    const int before = child->changes_;
    child->setLayoutMargins({5, 5, 5, 5});
    window->layoutIfNeeded();
    require(child->changes_ == before + 1, "A margin change notifies once");
    window->layoutIfNeeded();
    require(child->changes_ == before + 1, "Unchanged margins do not notify");

    // A navigation controller's children take its system minimum margins.
    auto navigation = std::make_shared<morphglass::NavigationController>();
    auto page = std::make_shared<morphglass::ViewController>();
    navigation->setViewControllers({page});
    auto navigationWindow = std::make_shared<morphglass::Window>();
    wide->addWindow(navigationWindow);
    navigationWindow->setFrame({0, 0, 440, 956});
    wide->setSafeAreaInsets({62, 0, 34, 0});
    navigationWindow->setRootViewController(navigation);
    navigationWindow->makeKeyAndVisible();
    navigationWindow->layoutIfNeeded();
    require(
        page->systemMinimumLayoutMargins().leading == 20, "A navigation child uses the container's margins"
    );

    // The readable column on a wide view.
    auto padScene = std::make_shared<morphglass::WindowScene>();
    auto padWindow = std::make_shared<morphglass::Window>();
    padScene->setBounds({0, 0, 1200, 800});
    padScene->addWindow(padWindow);
    padWindow->setFrame({0, 0, 1200, 800});
    auto readable = std::make_shared<morphglass::View>();
    padWindow->addSubview(readable);
    readable->setFrame({0, 0, 1200, 400});
    const auto frame = readable->readableContentFrame();
    require(
        frame.size.width < 1200 - 16 && frame.size.width > 400, "A wide view narrows to the readable width"
    );
    require(std::abs(frame.origin.x + frame.size.width / 2 - 600) < 1e-6, "The readable column is centered");
    readable->setFrame({0, 0, 300, 400});
    require(
        std::abs(readable->readableContentFrame().size.width - (300 - 16)) < 1e-6,
        "A narrow view reads within its margins"
    );
}

// The counters hosts print in MORPHGLASS_STATS: one entry per outermost pass, one visit per view the
// pass reaches, and layoutSubviews only for views that needed layout.
void layoutStatisticsTests() {
    auto root = std::make_shared<LayoutView>();
    auto middle = std::make_shared<LayoutView>();
    auto leaf = std::make_shared<LayoutView>();
    root->addSubview(middle);
    middle->addSubview(leaf);
    root->layoutIfNeeded();
    const auto before = morphglass::layoutStatistics();
    root->layoutIfNeeded();
    auto after = morphglass::layoutStatistics();
    require(after.entries - before.entries == 1, "A layout pass is one entry");
    require(after.visits - before.visits == 1, "A clean pass visits only the view it starts at");
    require(after.skippedSubviews - before.skippedSubviews == 1, "A clean pass skips the clean subtree");
    require(after.layoutSubviewsCalls == before.layoutSubviewsCalls, "A clean pass lays nothing out");
    leaf->setNeedsLayout();
    const auto invalidated = morphglass::layoutStatistics();
    root->layoutIfNeeded();
    after = morphglass::layoutStatistics();
    require(after.visits - invalidated.visits == 3, "An invalid leaf is reached from the root");
    require(
        after.layoutSubviewsCalls - invalidated.layoutSubviewsCalls == 1, "Only the invalid view lays out"
    );
}

void frameTests() {
    const auto view = std::make_shared<morphglass::View>();
    const lightmorph::Rect place{10, 20, 100, 40};
    view->setFrame(place);
    require(view->frame() == place, "What is set is what is told");
    view->setTransform(lightmorph::Transform3D::scale(0.5, 2));
    require(view->frame() == lightmorph::Rect{35, 0, 50, 80}, "It grows and shrinks from its center");
    view->setTransform(lightmorph::Transform3D::rotation(std::numbers::pi / 2, 0, 0, 1));
    const auto turned = view->frame();
    require(
        std::abs(turned.origin.x - 40) < 1e-9 && std::abs(turned.origin.y + 10) < 1e-9 &&
            std::abs(turned.size.width - 40) < 1e-9 && std::abs(turned.size.height - 100) < 1e-9,
        "A turned view does not say what it takes"
    );
}

int main() {
    try {
        runTests();
        frameTests();
        layoutMarginTests();
        layoutStatisticsTests();
        std::cout << "Morphglass view tests passed\n";
        return 0;
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
