//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
using namespace morphglass;
using namespace morphglass::testing;

struct Fixture : ComponentScene {
    std::shared_ptr<View> card = std::make_shared<View>();
    std::shared_ptr<View> between = std::make_shared<View>();
    std::shared_ptr<View> inner = std::make_shared<View>();

    Fixture() {
        card->setFrame({20, 20, 300, 300});
        between->setFrame({0, 0, 300, 300});
        inner->setFrame({10, 10, 280, 100});
        between->addSubview(inner);
        card->addSubview(between);
        root->view()->addSubview(card);
        card->setCornerConfiguration(CornerConfiguration::corners(40));
        advance();
    }
};

void cornersShareTheirCenter() {
    Fixture f;
    require(near(f.card->layer()->cornerRadius(), 40, 1e-6), "f.card->layer()->cornerRadius(), 40, 1e-6");
    f.inner->setCornerConfiguration(CornerConfiguration::corners(CornerRadius::containerConcentric(6)));
    f.advance();
    const auto radii = f.inner->layer()->cornerRadii();
    require(near(radii.topLeft, 30, 1e-6), "radii.topLeft, 30, 1e-6");
    require(near(radii.topRight, 30, 1e-6), "radii.topRight, 30, 1e-6");
    // Far from the bottom of the card.
    require(near(radii.bottomLeft, 6, 1e-6), "radii.bottomLeft, 6, 1e-6");
    require(
        near(f.inner->effectiveRadius(CornerMask::Bottom), 6, 1e-6),
        "f.inner->effectiveRadius(CornerMask::Bottom), 6, 1e-6"
    );
    require(
        near(f.inner->effectiveRadius(CornerMask::All), 30, 1e-6),
        "f.inner->effectiveRadius(CornerMask::All), 30, 1e-6"
    );

    // Only what is between them moves.
    f.between->setFrame({10, 10, 300, 300});
    f.advance();
    require(
        near(f.inner->layer()->cornerRadii().topLeft, 20, 1e-6),
        "f.inner->layer()->cornerRadii().topLeft, 20, 1e-6"
    );
    f.card->setCornerConfiguration(CornerConfiguration::corners(60));
    f.advance();
    f.advance();
    require(
        near(f.inner->layer()->cornerRadii().topLeft, 40, 1e-6),
        "f.inner->layer()->cornerRadii().topLeft, 40, 1e-6"
    );
}

void cornersFollowWhatIsAroundThem() {
    Fixture f;
    f.inner->setCornerConfiguration(CornerConfiguration::corners(CornerRadius::containerConcentric(6)));
    f.advance();
    f.advance();
    const auto topLeft = [&] { return f.inner->layer()->cornerRadii().topLeft; };
    require(near(topLeft(), 30, 1e-6), "The corners do not begin concentric");
    // Nothing of the view itself changes in any of these.
    f.card->setCornerConfiguration(std::nullopt);
    f.card->layer()->setCornerRadius(50);
    f.advance();
    require(near(topLeft(), 40, 1e-6), "The corners do not follow a layer's radius");
    f.between->setTransform(lightmorph::Transform3D::translation(5, 5, 0));
    f.advance();
    require(near(topLeft(), 35, 1e-6), "The corners do not follow a transform");
    f.between->setTransform({});
    const auto other = std::make_shared<View>();
    other->setFrame({0, 0, 300, 300});
    other->layer()->setCornerRadius(24);
    f.root->view()->addSubview(other);
    other->addSubview(f.between);
    f.advance();
    require(near(topLeft(), 14, 1e-6), "The corners do not follow another container");
    // The display is the container of a view with none.
    other->layer()->setCornerRadius(0);
    f.scene->setDisplayCorners(60, {});
    f.advance();
    require(near(topLeft(), 50, 1e-6), "The corners do not follow the display's");
}

void groupsAreAsRoundAsTheirRoundest() {
    Fixture f;
    const auto concentric = CornerRadius::containerConcentric();
    f.inner->setCornerConfiguration(CornerConfiguration::uniformCorners(concentric));
    f.advance();
    require(near(f.inner->layer()->cornerRadius(), 30, 1e-6), "f.inner->layer()->cornerRadius(), 30, 1e-6");
    f.inner->setFrame({10, 10, 100, 280});
    f.inner->setCornerConfiguration(CornerConfiguration::uniformEdges(concentric, 5));
    f.advance();
    require(
        near(f.inner->layer()->cornerRadii().topRight, 30, 1e-6),
        "f.inner->layer()->cornerRadii().topRight, 30, 1e-6"
    );
    require(
        near(f.inner->layer()->cornerRadii().bottomRight, 5, 1e-6),
        "f.inner->layer()->cornerRadii().bottomRight, 5, 1e-6"
    );
}

void capsulesStayCapsules() {
    Fixture f;
    f.inner->setCornerConfiguration(CornerConfiguration::capsule(26));
    f.inner->setFrame({10, 10, 280, 44});
    f.advance();
    require(near(f.inner->layer()->cornerRadius(), 22, 1e-6), "f.inner->layer()->cornerRadius(), 22, 1e-6");
    f.inner->setFrame({10, 10, 280, 200});
    f.advance();
    require(near(f.inner->layer()->cornerRadius(), 26, 1e-6), "f.inner->layer()->cornerRadius(), 26, 1e-6");
}

void otherContainersCount() {
    Fixture f;
    // Glass keeps its own corners.
    const auto glass =
        std::make_shared<VisualEffectView>(GlassEffect::effectWithStyle(GlassEffectStyle::Regular));
    glass->setFrame({0, 0, 200, 200});
    glass->setContinuousCornerRadius(50);
    f.card->addSubview(glass);
    const auto button = std::make_shared<View>();
    button->setFrame({8, 8, 184, 184});
    button->setCornerConfiguration(CornerConfiguration::corners(CornerRadius::containerConcentric()));
    glass->contentView()->addSubview(button);
    f.advance();
    f.advance();
    require(near(button->layer()->cornerRadius(), 42, 1e-6), "button->layer()->cornerRadius(), 42, 1e-6");
    button->setCornerConfiguration(std::nullopt);
    glass->setContinuousCornerRadius(20);
    f.advance();
    require(near(button->layer()->cornerRadius(), 42, 1e-6), "button->layer()->cornerRadius(), 42, 1e-6");

    bool threw = false;
    try {
        button->setCornerConfiguration(CornerConfiguration::corners(std::numeric_limits<double>::infinity()));
    } catch (const std::invalid_argument &) {
        threw = true;
    }
    require(threw, "a radius is finite");
}
} // namespace

int main() {
    try {
        cornersShareTheirCenter();
        cornersFollowWhatIsAroundThem();
        groupsAreAsRoundAsTheirRoundest();
        capsulesStayCapsules();
        otherContainersCount();
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
