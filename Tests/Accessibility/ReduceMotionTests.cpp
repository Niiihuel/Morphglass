//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Glass/GlassGroupView/GlassGroupView.h"
#include "Source/Menus/ContextMenu/Internal/ContextMenuView.h"
#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Animation/Animation.h"
#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include "Morphglass/Interactions/FlexInteraction/FlexInteraction.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/LiquidLens/LiquidLensView.h"
#include "Morphglass/Views/SegmentedControl/SegmentedControl.h"
#include "Morphglass/Views/Switch/Switch.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include "Morphglass/VisualEffects/GlassContainerEffect.h"
#include "Morphglass/VisualEffects/GlassEffect.h"
#include <iostream>

// What moves in Apple's when a person asks for less motion, and what does not, as recorded there.
namespace {
using namespace morphglass;
using namespace morphglass::testing;

struct Fixture : ComponentScene {
    Fixture() {
        reduce(true);
    }

    void reduce(bool reduces) {
        auto traits = scene->traitCollection();
        traits.accessibilityReduceMotion = reduces;
        scene->setTraitCollection(traits);
        advance();
    }
};

const lightmorph::Layer *layerNamed(const lightmorph::Layer &layer, const std::string &name) {
    if (layer.name() == name) {
        return &layer;
    }
    for (const auto &child : layer.sublayers()) {
        if (const auto *found = layerNamed(*child, name)) {
            return found;
        }
    }
    return nullptr;
}

void lensesStayDown() {
    Fixture f;
    const auto lens = std::make_shared<LiquidLensView>();
    f.root->view()->addSubview(lens);
    lens->setLensGeometry({50, 50}, {40, 24}, {60, 40});
    int calls = 0;
    lens->setLifted(true, true, [&](const auto &) { ++calls; });
    f.advance(0.3);
    require(!lens->isLifted() && near(lens->liftProgress(), 0) && calls == 0, "It lifts");
    f.reduce(false);
    lens->setLifted(true);
    f.advance(1);
    require(lens->isLifted() && near(lens->liftProgress(), 1), "It does not lift any more");
    // It goes down also when the preference changes under the finger.
    f.reduce(true);
    lens->setLifted(false);
    f.advance(1);
    require(!lens->isLifted() && near(lens->liftProgress(), 0), "It stays up");
}

void aSwitchStillWorks() {
    Fixture f;
    const auto control = std::make_shared<Switch>();
    control->setFrame({100, 100, 64, 28});
    f.root->view()->addSubview(control);
    f.advance(0.1);
    f.tap(f.centerOf(control));
    f.advance(1);
    require(control->isOn(), "A tap does not turn it on");
}

void segmentsFade() {
    Fixture f;
    const auto control = std::make_shared<SegmentedControl>();
    control->setSegments({{.title = "One"}, {.title = "Two"}, {.title = "Three"}});
    control->setSelectedSegmentIndex(0);
    control->setFrame({0, 0, 300, 32});
    f.root->view()->addSubview(control);
    f.advance(0.5);
    const auto selection = [&] {
        return layerNamed(*control->outermostLayer(), "SegmentSelectionIndicator");
    };
    require(control->liquidLensView()->isHidden() && selection(), "The selection is the lens that slides");
    f.send(PointerPhase::Began, {50, 16});
    for (int step = 1; step <= 10; ++step) {
        f.send(PointerPhase::Moved, {50.0 + 20 * step, 16});
    }
    require(control->selectedSegmentIndex() == 0u && selection(), "The selection follows the finger");
    f.send(PointerPhase::Ended, {250, 16});
    require(control->selectedSegmentIndex() == 2u, "It does not select where the finger ends");
    f.advance(0.05);
    const auto opacity = [&] {
        // Of the view that the indicator's layers are in.
        double result = 1;
        for (auto layer = selection(); layer && layer != control->outermostLayer().get();
             layer = layer->superlayer()) {
            result *= layer->opacity();
        }
        return result;
    };
    require(opacity() > 0 && opacity() < 1, "It does not fade in");
    f.advance(0.5);
    require(near(opacity(), 1), "It does not arrive");
    f.reduce(false);
    f.advance(0.5);
    require(!control->liquidLensView()->isHidden() && !selection(), "It does not go back to the lens");
}

void glassDoesNotStretch() {
    Fixture f;
    const auto view = std::make_shared<View>();
    view->setFrame({100, 100, 100, 50});
    const auto flex = std::make_shared<FlexInteraction>();
    view->addInteraction(flex);
    f.root->view()->addSubview(view);
    f.advance();
    const auto rests = [&] {
        const auto update = flex->currentUpdate();
        return update.scale == lightmorph::Point{1, 1} && update.translation == lightmorph::Point{};
    };
    f.send(PointerPhase::Began, {150, 125});
    for (int step = 1; step <= 10; ++step) {
        f.send(PointerPhase::Moved, {150.0 + 4 * step, 125});
        require(flex->isActive() && rests(), "It follows the finger");
    }
    f.reduce(false);
    f.advance(0.3);
    require(!rests(), "It does not stretch any more");
    f.send(PointerPhase::Ended, {190, 125});
}

void menusFade() {
    for (const bool ofGlass : {true, false}) {
        Fixture f;
        const auto button = std::make_shared<Button>(ButtonType::System);
        auto configuration = ofGlass ? ButtonConfiguration::glass() : ButtonConfiguration{};
        configuration.title = "Go";
        button->setConfiguration(configuration);
        button->setFrame({120, 200, 90, 44});
        button->setMenu(Menu::create({Action::create("One"), Action::create("Two")}));
        button->setShowsMenuAsPrimaryAction(true);
        f.root->view()->addSubview(button);
        f.advance(0.1);
        f.tap(f.centerOf(button));
        const auto menu =
            std::dynamic_pointer_cast<detail::contextMenu::ContextMenuView>(f.window->subviews().back());
        require(menu != nullptr, "The menu does not open");
        const auto shown = menu->currentListView()->superview()->superview()->superview();
        const auto size = shown->bounds().size;
        const auto fades = [&](const char *when) {
            const double alpha = shown->alpha();
            require(alpha > 0.05 && alpha < 0.95, std::string("It does not fade ") + when);
            require(
                shown->transform() == lightmorph::Transform3D{} && shown->bounds().size == size,
                std::string("It has another size ") + when
            );
            const auto glass = menu->morphGlassView();
            require(
                ofGlass ? glass->alpha() > 0.05 && glass->alpha() < 0.95 : near(glass->alpha(), 0),
                std::string("Its button's glass does not fade ") + when
            );
        };
        f.advance(0.1);
        fades("in");
        const double before = shown->alpha();
        menu->dismiss(detail::contextMenu::DismissalReason::Cancel, true);
        require(near(shown->alpha(), before), "It jumps when it closes on its way");
        require(menu->resumePresentation(nullptr), "It does not open again");
        f.advance(1.5);
        require(near(shown->alpha(), 1) && !menu->morphGlassView()->window(), "It does not arrive");
        menu->dismiss(detail::contextMenu::DismissalReason::Cancel, true);
        f.advance(0.1);
        fades("out");
        f.advance(1.5);
        require(!menu->window(), "It stays after it closes");
    }
}

void joiningGlassFades() {
    Fixture f;
    const auto container = std::make_shared<VisualEffectView>(GlassContainerEffect::effectWithSpacing(20));
    container->setFrame({0, 0, 300, 100});
    f.root->view()->addSubview(container);
    std::vector<std::shared_ptr<VisualEffectView>> circles;
    for (int index = 0; index < 2; ++index) {
        circles.push_back(
            std::make_shared<VisualEffectView>(GlassEffect::effectWithStyle(GlassEffectStyle::Regular))
        );
        circles.back()->setFrame({10 + 50.0 * index, 30, 40, 40});
        circles.back()->setCornerRadius(20, true);
        container->contentView()->addSubview(circles.back());
    }
    circles[1]->setHidden(true);
    f.advance();
    circles[1]->setGlassHidden(false, GlassEffectTransition::MatchedGeometry, Animation::linear(1));
    f.advance(0.5);
    const auto group = container->glassGroupViewForTesting();
    require(group && group->contourShapes().size() == 2, "Its glass is not the container's");
    for (const auto &shape : group->contourShapes()) {
        const auto extent = shape.extent();
        require(near(extent.size.width, 40, 0.5) && near(extent.size.height, 40, 0.5), "It has another size");
    }
    require(near(circles[1]->contentView()->alpha(), 0.5, 0.05), "Its content does not fade");
    require(circles[1]->contentView()->layer()->filters().empty(), "Its content is blurred");
    f.advance(1);
    require(near(circles[1]->contentView()->alpha(), 1), "It does not arrive");
}

// A page gives way to the other in its place; one taken by a finger still follows it.
void pagesFade() {
    Fixture f;
    auto traits = f.scene->traitCollection();
    traits.accessibilityPrefersCrossFadeTransitions = true;
    f.scene->setTraitCollection(traits);
    const auto first = std::make_shared<ViewController>();
    const auto second = std::make_shared<ViewController>();
    const auto navigation = std::make_shared<NavigationController>();
    navigation->setViewControllers({first});
    f.window->setRootViewController(navigation);
    f.advance(0.1);
    const auto fades = [&](ViewController &from, ViewController &to) {
        f.advance(0.25);
        for (auto *page : {&from, &to}) {
            require(near(page->view()->alpha(), 0.5, 0.1), "It does not fade halfway");
            require(near(page->view()->frame().origin.x, 0), "It moves");
        }
        f.advance(0.5);
        require(near(from.view()->alpha(), 1) && near(to.view()->alpha(), 1), "It stays faded");
        require(!from.view()->window() && to.view()->window(), "It does not arrive");
    };
    navigation->pushViewController(second, true);
    fades(*first, *second);
    navigation->popViewController(true);
    fades(*second, *first);
}
} // namespace

int main() {
    try {
        lensesStayDown();
        aSwitchStillWorks();
        segmentsFade();
        glassDoesNotStretch();
        menusFade();
        joiningGlassFades();
        pagesFade();
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    std::cout << "Reduce motion tests passed\n";
}
