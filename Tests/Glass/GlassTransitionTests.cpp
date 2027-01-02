//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Scene/BlurFilter.h"
#include "Source/Glass/GlassGroupView/GlassGroupView.h"
#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Views/StackView/StackView.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include "Morphglass/VisualEffects/GlassContainerEffect.h"
#include "Morphglass/VisualEffects/GlassEffect.h"
#include <iostream>

namespace {
using namespace morphglass;
using namespace morphglass::testing;

std::shared_ptr<VisualEffectView> glass() {
    return std::make_shared<VisualEffectView>(GlassEffect::effectWithStyle(GlassEffectStyle::Regular));
}

// Three circles of 40 in a row, 10 apart, the last one hidden.
struct Fixture : ComponentScene {
    std::shared_ptr<VisualEffectView> container =
        std::make_shared<VisualEffectView>(GlassContainerEffect::effectWithSpacing(20));
    std::vector<std::shared_ptr<VisualEffectView>> circles{glass(), glass(), glass()};

    Fixture() {
        container->setFrame({0, 0, 300, 100});
        root->view()->addSubview(container);
        for (size_t index = 0; index < circles.size(); ++index) {
            circles[index]->setFrame({10 + 50.0 * static_cast<double>(index), 30, 40, 40});
            circles[index]->setCornerRadius(20, true);
            container->contentView()->addSubview(circles[index]);
        }
        circles[2]->setHidden(true);
        advance();
    }

    std::vector<detail::glass::GlassShape> shapes() const {
        const auto group = container->glassGroupViewForTesting();
        return group ? group->contourShapes() : std::vector<detail::glass::GlassShape>{};
    }

    static double left(const View &view) {
        return view.center().x - view.bounds().size.width / 2;
    }
};

void outOfTheNearest() {
    Fixture f;
    const auto &star = f.circles[2];
    require(f.shapes().size() == 2, "A hidden view has glass");
    const auto carrier = std::make_shared<View>();
    f.container->contentView()->addSubview(carrier);
    carrier->addSubview(f.circles[1]);
    f.advance();
    require(f.shapes().size() == 2, "Glass inside of a view is not the container's");
    carrier->setHidden(true);
    require(f.shapes().size() == 1, "Glass inside of a hidden view is drawn");
    carrier->setHidden(false);
    require(f.shapes().size() == 2, "It does not come back with what it is in");
    f.container->contentView()->addSubview(f.circles[1]);
    f.advance();
    star->setGlassHidden(false, GlassEffectTransition::MatchedGeometry, Animation::linear(1));
    require(near(f.left(*star), 60), "It does not begin at its neighbor: " + std::to_string(f.left(*star)));
    require(f.shapes().size() == 3, "Its glass is not the container's");
    require(near(star->contentView()->alpha(), 0), "Its content does not fade in");
    f.advance(0.5);
    require(near(f.left(*star), 85, 1), "It does not come out of it: " + std::to_string(f.left(*star)));
    f.advance(1);
    require(near(f.left(*star), 110) && near(star->contentView()->alpha(), 1), "It does not arrive");

    int endings = 0;
    star->setGlassHidden(true, GlassEffectTransition::MatchedGeometry, Animation::linear(1), {}, [&](bool) {
        ++endings;
    });
    f.advance(0.5);
    require(near(f.left(*star), 85, 1) && !star->isHidden(), "It does not go back");
    // It changes its mind, from where it is.
    star->setGlassHidden(false, GlassEffectTransition::MatchedGeometry, Animation::linear(1));
    require(near(f.left(*star), 85, 1), "It jumps: " + std::to_string(f.left(*star)));
    f.advance(2);
    require(near(f.left(*star), 110) && !star->isHidden(), "It does not stay");

    star->setGlassHidden(true, GlassEffectTransition::MatchedGeometry, Animation::linear(1));
    f.advance(2);
    require(star->isHidden() && f.shapes().size() == 2, "It does not go");
    require(near(f.left(*star), 110) && near(star->contentView()->alpha(), 1), "It does not keep its place");
    require(endings == 1, "The first one does not say that it ended");
}

// What comes out of its neighbor begins small, and both grow for an instant; so does the one that takes it
// back.
void growsOutOfIt() {
    Fixture f;
    const auto width = [&](size_t index) { return f.shapes()[index].rect.size.width; };
    const auto blurred = [&] { return !f.circles[1]->contentView()->layer()->filters().empty(); };
    const auto &star = f.circles[2];
    star->setGlassHidden(false, GlassEffectTransition::MatchedGeometry, Animation::bouncy(0.5));
    require(near(width(2), 8, 1), "It does not begin small: " + std::to_string(width(2)));
    f.advance(0.15);
    require(width(1) > 46, "Its neighbor does not grow: " + std::to_string(width(1)));
    require(near(f.shapes()[1].rect.origin.x + width(1) / 2, 80, 0.5), "In the middle, it moves");
    require(blurred(), "Nor does its content lose its focus");
    require(near(width(0), 40), "The other one has nothing to do with it");
    f.advance(1.5);
    require(near(width(1), 40) && near(width(2), 40) && !blurred(), "They do not end as they are");

    star->setGlassHidden(true, GlassEffectTransition::MatchedGeometry, Animation::bouncy(0.5));
    f.advance(0.15);
    require(width(1) > 46 && width(2) < 35, "It does not go into it");
    f.advance(1.5);
    require(near(width(1), 40) && !blurred(), "It does not end as it was");

    f.circles[0]->setHidden(true);
    f.advance();
    star->setGlassHidden(false, GlassEffectTransition::MatchedGeometry, Animation::bouncy(0.5));
    f.advance(0.15);
    require(width(0) > 46, "It does not grow again");
    require(near(f.shapes()[0].rect.origin.x, 60, 0.5), "At an end, its far side moves");
}

// What leaves with its neighbor goes into one that stays, and not where the neighbor was.
void leaveTogether() {
    Fixture f;
    f.circles[2]->setHidden(false);
    f.advance();
    for (const size_t index : {1, 2}) {
        f.circles[index]->setGlassHidden(true, GlassEffectTransition::MatchedGeometry, Animation::linear(1));
    }
    f.advance(0.99);
    for (const size_t index : {1, 2}) {
        const double left = f.left(*f.circles[index]);
        require(near(left, 10, 4), "It does not go into the one that stays: " + std::to_string(left));
    }
    f.advance(0.1);
    require(f.shapes().size() == 1, "They do not go");
    // In the other order, the first one had chosen the second.
    f.circles[1]->setHidden(false);
    f.circles[2]->setHidden(false);
    f.advance();
    for (const size_t index : {2, 1}) {
        f.circles[index]->setGlassHidden(true, GlassEffectTransition::MatchedGeometry, Animation::linear(1));
    }
    f.advance(0.99);
    require(near(f.left(*f.circles[2]), 10, 3), "It stays where its neighbor was");
}

// What appears comes out of what was there, however far. What leaves goes into what is within reach, or into
// what its neighbor goes into, and no farther.
void reaches() {
    Fixture f;
    const auto fourth = glass();
    fourth->setFrame({160, 30, 40, 40});
    fourth->setCornerRadius(20, true);
    fourth->setHidden(true);
    f.container->contentView()->addSubview(fourth);
    f.circles[1]->setHidden(true);
    f.advance();
    const std::vector coming{f.circles[1], f.circles[2], fourth};
    for (const auto &circle : coming) {
        circle->setGlassHidden(false, GlassEffectTransition::MatchedGeometry, Animation::linear(1));
        require(near(f.left(*circle), 10), "It does not come out of the first one");
    }
    f.advance(0.1);
    require(f.shapes().size() == 4 && f.shapes()[0].rect.size.width > 42, "Which does not grow");
    f.advance(2);
    for (const auto &circle : coming) {
        circle->setGlassHidden(true, GlassEffectTransition::MatchedGeometry, Animation::linear(1));
    }
    f.advance(0.99);
    require(near(f.left(*coming[0]), 10, 2) && near(f.left(*coming[1]), 10, 3), "They do not go into it");
    require(near(f.left(*fourth), 160), "The last one goes too far: " + std::to_string(f.left(*fourth)));
    f.advance(1);
    require(f.shapes().size() == 1 && fourth->isHidden(), "They do not go");
}

// Its content loses its focus little by little from the first time.
void losesItsFocus() {
    Fixture f;
    const auto &circle = f.circles[1];
    circle->setGlassHidden(true, GlassEffectTransition::Materialize, Animation::linear(1));
    f.advance(0.5);
    const auto &filters = circle->contentView()->layer()->filters();
    const auto blur =
        filters.empty() ? nullptr : std::dynamic_pointer_cast<lightmorph::BlurFilter>(filters[0]);
    require(blur && near(blur->radius(), 5, 1), "It is not halfway");
}

void materializes() {
    for (const bool far : {false, true}) {
        Fixture f;
        const auto &star = f.circles[2];
        if (far) {
            star->setFrame({200, 30, 40, 40});
        }
        star->setGlassHidden(false, GlassEffectTransition::Materialize, Animation::linear(1));
        const double place = far ? 200 : 110;
        f.advance(0.5);
        require(near(f.left(*star), place), "It moves");
        require(f.shapes().size() == 2, "Its glass appears at once");
        require(star->glassGroupViewForTesting() != nullptr, "It has no glass of its own meanwhile");
        const double alpha = star->contentView()->alpha();
        require(alpha > 0.3 && alpha < 0.7, "Its content does not fade");
        f.advance(1);
        require(f.shapes().size() == 3, "Its glass does not end in the container");
        // Beyond the spacing there is nothing to go into.
        star->setGlassHidden(
            true,
            far ? GlassEffectTransition::MatchedGeometry : GlassEffectTransition::Materialize,
            Animation::linear(1)
        );
        f.advance(0.5);
        require(near(f.left(*star), place) && f.shapes().size() == 2, "It does not go alone");
        f.advance(1);
        require(star->isHidden() && star->effect() != nullptr, "It loses its glass");
        star->setGlassHidden(false, GlassEffectTransition::Identity);
        require(
            near(star->contentView()->alpha(), 1) && f.shapes().size() == 3, "It does not appear at once"
        );
        star->setGlassHidden(true, GlassEffectTransition::Identity);
        require(star->isHidden(), "Nor go");
    }
}

// On a spring, whose motion is over long before it rests, the glass goes when its content does.
void leavesWithItsContent() {
    Fixture f;
    const auto &star = f.circles[2];
    star->setHidden(false);
    f.advance();
    star->setGlassHidden(true, GlassEffectTransition::Materialize, Animation::bouncy(0.5));
    bool gone = false;
    double full = 0;
    for (double time = 0; time < 0.6; time += 0.02) {
        f.advance(0.02);
        const double content = star->contentView()->alpha();
        const auto group = star->glassGroupViewForTesting();
        double glass = group ? group->resolvedGlass().faceOpacity : 0;
        full = full > 0 ? full : glass / content;
        require(full > 0, "It has no glass");
        glass /= full;
        require(!gone || glass == 0, "The glass comes back");
        gone = gone || glass == 0;
        require(gone || std::abs(glass - content) < 0.1, "The glass stays without its content");
    }
    require(gone, "The glass does not go");
}

void inAStack() {
    Fixture f;
    const auto stack = StackView::create({});
    stack->setSpacing(10);
    f.container->contentView()->addSubview(stack);
    stack->setFrame({0, 0, 300, 40});
    stack->setDistribution(StackViewDistribution::FillEqually);
    for (const auto &circle : f.circles) {
        circle->setHidden(false);
        stack->addArrangedSubview(circle);
    }
    f.circles[1]->setHidden(true);
    f.advance();
    require(near(f.circles[0]->bounds().size.width, 145), "Two share the row");
    f.circles[1]->setGlassHidden(false, GlassEffectTransition::MatchedGeometry, Animation::linear(1));
    f.advance(0.5);
    const double width = f.circles[0]->bounds().size.width;
    require(width > 95 && width < 143, "The others do not make room: " + std::to_string(width));
    f.advance(1);
    require(
        near(f.circles[1]->bounds().size.width, 280.0 / 3, 1),
        "It has no room: " + std::to_string(f.circles[1]->bounds().size.width)
    );
    f.circles[1]->setGlassHidden(true, GlassEffectTransition::MatchedGeometry, Animation::linear(1));
    f.advance(0.5);
    require(
        f.circles[1]->isLeaving() && f.circles[0]->bounds().size.width > 100, "The room is not given back"
    );
    f.advance(1);
    require(near(f.circles[0]->bounds().size.width, 145) && !f.circles[1]->isLeaving(), "Not all of it");
}

void unions() {
    Fixture f;
    f.circles[2]->setHidden(false);
    f.circles[0]->setGlassUnionIdentifier("pair");
    f.circles[1]->setGlassUnionIdentifier("pair");
    f.advance();
    const auto shapes = f.shapes();
    require(shapes.size() == 2, "The two are not one: " + std::to_string(shapes.size()));
    const auto &pair = shapes.front().rect;
    require(
        near(pair.origin.x, 10) && near(pair.size.width, 90) && near(pair.size.height, 40), "Around both"
    );
    require(near(shapes.front().cornerRadius, 20), "With their corners");
    f.circles[1]->setGlassUnionIdentifier(std::nullopt);
    require(f.shapes().size() == 3, "They do not part");
}
} // namespace

void onTopOfGlass() {
    Fixture f;
    const auto inner = glass();
    inner->setFrame({30, 10, 20, 20});
    f.circles[0]->contentView()->addSubview(inner);
    f.advance();
    require(f.shapes().size() == 2, "The glass inside another one joins the container's");
    require(inner->glassGroupViewForTesting() != nullptr, "And has none of its own");
}

// As a button has its glass: a view that isn't glass has it inside, and it is the view that moves.
void followsWhatCarriesIt() {
    Fixture f;
    const auto button = std::make_shared<View>();
    button->setFrame({200, 30, 40, 40});
    const auto background = glass();
    background->setFrame({0, 0, 40, 40});
    button->addSubview(background);
    f.container->contentView()->addSubview(button);
    f.advance();
    require(f.shapes().size() == 3, "The button's glass is not the container's");
    button->setCenter({230, 60});
    require(near(f.shapes().back().rect.origin.x, 210), "It stays where the button was");
    require(near(f.shapes().back().rect.origin.y, 40), "It does not go down with it");
    const auto row = std::make_shared<View>();
    row->setFrame({0, 0, 300, 100});
    f.container->contentView()->addSubview(row);
    row->addSubview(button);
    f.advance();
    row->setCenter({150, 45});
    require(near(f.shapes().back().rect.origin.y, 35), "It does not follow the row that the button went to");
}

int main() {
    try {
        onTopOfGlass();
        followsWhatCarriesIt();
        outOfTheNearest();
        growsOutOfIt();
        leaveTogether();
        reaches();
        losesItsFocus();
        materializes();
        leavesWithItsContent();
        inAStack();
        unions();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
