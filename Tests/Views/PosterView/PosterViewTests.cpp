//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Views/PosterView/PosterView.h"

namespace {
using namespace morphglass;
using namespace morphglass::testing;

std::shared_ptr<PosterView> makePoster() {
    auto poster = PosterView::create(nullptr, "Low Tide", "Drama");
    poster->setAspectRatio(0.5);
    return poster;
}

void choosing() {
    ComponentScene f;
    const auto poster = makePoster();
    int choices = 0;
    poster->addAction([&](const auto &) { ++choices; }, ControlEvent::TouchUpInside);
    const auto size = poster->sizeThatFits({200, 0});
    require(
        size.width == 200 && size.height > 130 && size.height < 160, "The texts are not below the picture"
    );
    f.root->view()->addSubview(poster);
    poster->setFrame({20, 100, size.width, size.height});
    f.advance(0.1);
    require(near(poster->contentView()->bounds().size.height, 100), "The picture has not its proportions");
    f.tap(f.centerOf(poster));
    require(choices == 1, "A poster is not chosen with a touch");
    require(poster->accessibilityLabel() == "Low Tide, Drama", "A poster is not read as it says");
}

void comingCloser() {
    ComponentScene f({1920, 1080});
    auto traits = f.scene->traitCollection();
    traits.userInterfaceIdiom = UserInterfaceIdiom::TV;
    f.scene->setTraitCollection(traits);
    const auto poster = makePoster();
    const auto card = CardView::create();
    f.root->view()->addSubview(poster);
    f.root->view()->addSubview(card);
    const auto size = poster->sizeThatFits({});
    poster->setFrame({100, 100, size.width, size.height});
    card->setFrame({600, 100, 400, 160});
    f.advance(0.1);
    require(size.width == 320, "A poster of a television has not its width");
    const auto effect = poster->focusEffect();
    require(
        effect && effect->part && effect->style == FocusStyle::Picture && near(effect->rect.size.width, 280),
        "It is not the picture alone that comes closer"
    );
    const auto surface = card->focusEffect();
    require(
        surface && surface->style == FocusStyle::Card && !surface->part, "A card does not come closer whole"
    );
}
} // namespace

int main() {
    choosing();
    comingCloser();
}
