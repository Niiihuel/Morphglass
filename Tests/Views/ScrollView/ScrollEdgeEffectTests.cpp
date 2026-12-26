//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "UiUi/Controllers/NavigationController/NavigationController.h"
#include "UiUi/Controllers/TabBarController/TabBarController.h"
#include "UiUi/Interactions/ScrollEdgeElementContainerInteraction/ScrollEdgeElementContainerInteraction.h"
#include "UiUi/Views/Button/Button.h"
#include "UiUi/Views/ScrollView/ScrollView.h"
#include "UiUi/Views/Toolbar/Toolbar.h"
#include <iostream>
#include <stdexcept>
#include <vector>

namespace {
using namespace uiui;
using namespace uiui::testing;

// The effects that cover an edge of a scroll view, from the viewport's top.
struct Effect {
    double top = 0;
    double bottom = 0;
    double alpha = 0;
};

std::vector<Effect> effects(const ScrollView &scrollView) {
    std::vector<Effect> found;
    const auto search = [&](const auto &self, const ipr::Layer &layer) -> void {
        for (const auto &sublayer : layer.sublayers()) {
            if (sublayer->name() == "ScrollEdgeEffect") {
                const double height = sublayer->bounds().size.height;
                const double top = sublayer->position().y - height / 2;
                found.push_back({top, top + height, sublayer->opacity()});
            }
            self(self, *sublayer);
        }
    };
    search(search, *scrollView.outermostLayer());
    return found;
}

double bottomAlpha(const ScrollView &scrollView) {
    for (const auto &effect : effects(scrollView)) {
        if (effect.top > 0) {
            return effect.alpha;
        }
    }
    return 0;
}

struct Fixture : ComponentScene {
    std::shared_ptr<ScrollView> scrollView = std::make_shared<ScrollView>();
    std::shared_ptr<View> container = std::make_shared<View>();
    std::shared_ptr<Button> button = std::make_shared<Button>(ButtonType::System);

    Fixture() {
        scrollView->setFrame({0, 0, 400, 800});
        scrollView->setContentSize({400, 2000});
        scrollView->bottomEdgeEffect().setStyle(ScrollEdgeEffectStyle::Soft);
        root->view()->addSubview(scrollView);
        // Room around the button, which is not seen.
        container->setFrame({0, 600, 400, 200});
        button->setTitle("Continue");
        button->setFrame({20, 130, 360, 50});
        container->addSubview(button);
        root->view()->addSubview(container);
        advance();
    }
};

void theContentFadesUnderWhatFloats() {
    Fixture f;
    require(effects(*f.scrollView).empty(), "nothing floats over the content");
    const auto interaction = std::make_shared<ScrollEdgeElementContainerInteraction>(f.scrollView);
    f.container->addInteraction(interaction);
    f.advance();
    f.advance();
    auto shown = effects(*f.scrollView);
    require(shown.size() == 1, "the bottom edge has an effect");
    require(
        near(shown[0].bottom - shown[0].top, 70 + 40, 0.5), "shown[0].bottom - shown[0].top, 70 + 40, 0.5"
    );
    require(near(shown[0].alpha, 1, 0.01), "shown[0].alpha, 1, 0.01");

    f.container->setFrame({0, 500, 400, 200});
    f.advance();
    f.advance();
    shown = effects(*f.scrollView);
    require(
        near(shown[0].bottom - shown[0].top, 170 + 40, 0.5), "shown[0].bottom - shown[0].top, 170 + 40, 0.5"
    );
    f.advance();
    require(!f.root->view()->hasPendingAnimations(), "nothing is left to do");

    f.button->setHidden(true);
    f.scrollView->setNeedsLayout();
    f.advance();
    f.advance();
    // The container itself is all there is.
    require(
        near(effects(*f.scrollView)[0].bottom - effects(*f.scrollView)[0].top, 300 + 40, 0.5),
        "effects(*f.scrollView)[0].bottom - effects(*f.scrollView)[0].top, 300 + 40, 0.5"
    );
}

void nothingFadesAtTheEnd() {
    Fixture f;
    f.container->addInteraction(std::make_shared<ScrollEdgeElementContainerInteraction>(f.scrollView));
    f.advance();
    f.scrollView->setContentInset({0, 0, 100, 0});
    f.scrollView->setContentOffset({0, 2000 + 100 - 800}, false);
    f.advance();
    require(near(bottomAlpha(*f.scrollView), 0, 0.01), "bottomAlpha(*f.scrollView), 0, 0.01");
    f.scrollView->setContentOffset({0, 1000}, false);
    f.advance();
    require(near(effects(*f.scrollView)[0].alpha, 1, 0.01), "effects(*f.scrollView)[0].alpha, 1, 0.01");
    f.scrollView->bottomEdgeEffect().setHidden(true);
    f.advance();
    require(near(effects(*f.scrollView)[0].alpha, 0, 0.01), "effects(*f.scrollView)[0].alpha, 0, 0.01");
}

void anInteractionLeavesNothingBehind() {
    Fixture f;
    auto interaction = std::make_shared<ScrollEdgeElementContainerInteraction>(f.scrollView);
    f.container->addInteraction(interaction);
    f.advance();
    f.advance();
    f.container->removeInteraction(interaction);
    f.advance();
    f.advance();
    require(near(effects(*f.scrollView)[0].alpha, 0, 0.01), "effects(*f.scrollView)[0].alpha, 0, 0.01");
    bool threw = false;
    try {
        interaction->setEdge(ScreenEdge::Left);
    } catch (const std::invalid_argument &) {
        threw = true;
    }
    require(threw, "only the top and the bottom have effects");
}

void theBarsCoverTheirEdge() {
    ComponentScene f({400, 800});
    const auto page = std::make_shared<ViewController>();
    const auto scrollView = std::make_shared<ScrollView>();
    page->setView(scrollView);
    scrollView->setContentSize({400, 2000});
    const auto navigation = std::make_shared<NavigationController>();
    navigation->pushViewController(page, false);
    const auto tabs = std::make_shared<TabBarController>();
    tabs->setTabs({std::make_shared<Tab>("One", nullptr, "one", [&](Tab &) { return navigation; })});
    f.window->setRootViewController(tabs);
    f.advance();
    f.advance();
    require(bottomAlpha(*scrollView) < 0.01, "the glass of the tab bar is enough");
    scrollView->bottomEdgeEffect().setStyle(ScrollEdgeEffectStyle::Soft);
    f.advance();
    f.advance();
    require(bottomAlpha(*scrollView) > 0.99, "the content fades under the tab bar");
}
} // namespace

int main() {
    try {
        theContentFadesUnderWhatFloats();
        nothingFadesAtTheEnd();
        anInteractionLeavesNothingBehind();
        theBarsCoverTheirEdge();
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
