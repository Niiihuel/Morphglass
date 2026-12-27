//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Scene/VariableBlurFilter.h"
#include "Source/Views/ScrollView/Internal/ScrollPocketMaskImage.h"
#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include "Morphglass/Controllers/TabBarController/TabBarController.h"
#include "Morphglass/Interactions/ScrollEdgeElementContainerInteraction/ScrollEdgeElementContainerInteraction.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include "Morphglass/Views/TableView/TableView.h"
#include "Morphglass/Views/Toolbar/Toolbar.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <tuple>
#include <vector>

namespace {
using namespace morphglass;
using namespace morphglass::testing;

// The effects that cover an edge of a scroll view, from the viewport's top.
struct Effect {
    double top = 0;
    double bottom = 0;
    double alpha = 0;
};

std::vector<Effect> effects(const ScrollView &scrollView) {
    std::vector<Effect> found;
    const auto search = [&](const auto &self, const lightmorph::Layer &layer) -> void {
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
    f.advance(1);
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

// The images the blurs of the edges are masked with.
std::vector<const void *> masks(const lightmorph::Layer &layer) {
    std::vector<const void *> found;
    for (const auto &filter : layer.filters()) {
        if (const auto *blur = dynamic_cast<const lightmorph::VariableBlurFilter *>(filter.get())) {
            found.push_back(blur->mask() ? blur->mask()->content().get() : nullptr);
        }
    }
    for (const auto &sublayer : layer.sublayers()) {
        const auto below = masks(*sublayer);
        found.insert(found.end(), below.begin(), below.end());
    }
    return found;
}

// They are stretched over the width, which a column's edge changes in every frame.
void theWidthKeepsTheMasks() {
    Fixture f;
    f.container->addInteraction(std::make_shared<ScrollEdgeElementContainerInteraction>(f.scrollView));
    f.advance(0.1);
    const auto before = masks(*f.scrollView->outermostLayer());
    require(!before.empty() && before.front(), "An edge blurs under a mask");
    f.scrollView->setFrame({0, 0, 320, 800});
    f.advance(0.1);
    require(masks(*f.scrollView->outermostLayer()) == before, "A mask is made again for its width");
}

struct Sections final : TableViewDataSource {
    size_t numberOfSections(TableView &) override {
        return 3;
    }

    size_t numberOfRowsInSection(TableView &, size_t) override {
        return 20;
    }

    std::string titleForHeaderInSection(TableView &, size_t section) override {
        return "Section " + std::to_string(section + 1);
    }

    std::string titleForFooterInSection(TableView &, size_t) override {
        return "Footer";
    }

    std::shared_ptr<TableViewCell> cellForRowAtIndexPath(TableView &table, const IndexPath &path) override {
        const auto cell = table.dequeueReusableCell("Row", path);
        auto content = cell->defaultContentConfiguration();
        content.text = "Row";
        cell->setContentConfiguration(std::make_shared<ListContentConfiguration>(content));
        return cell;
    }
};

void whatIsPinnedIsPartOfTheEdge() {
    ComponentScene f({400, 800});
    f.scene->setSafeAreaInsets({60, 0, 30, 0});
    const auto table = std::make_shared<TableView>(TableViewStyle::Plain);
    const auto sections = std::make_shared<Sections>();
    table->registerCell("Row", [] { return std::make_shared<TableViewCell>(); });
    table->setDataSource(sections);
    table->setFrame({0, 0, 400, 800});
    f.root->view()->addSubview(table);
    f.advance();
    // Where a header or a footer that is seen begins and ends in the viewport.
    const auto pinned = [&](const std::string &kind) {
        const auto view = table->supplementaryViewForElementKind(kind, IndexPath{0, 0});
        require(view != nullptr, "The table shows no " + kind);
        const double middle = view->center().y - table->contentOffset().y;
        const double half = view->bounds().size.height / 2;
        return std::tuple{middle - half, middle + half, view};
    };
    const auto shown = [&] {
        std::vector<Effect> result;
        for (auto effect : effects(*table)) {
            // An effect among the content scrolls with it.
            if (effect.alpha > 0.99) {
                result.push_back(effect);
            }
        }
        return result;
    };
    require(shown().size() == 1, "At rest only the footer at the bottom has an effect");
    table->setContentOffset({0, 200}, false);
    f.advance();
    require(shown().size() == 2, "The header and the footer have no effect behind them");
    const auto [headerTop, headerEnd, header] = pinned(CollectionElementKindSectionHeader);
    const auto [footerTop, footerEnd, footer] = pinned(CollectionElementKindSectionFooter);
    require(near(headerTop, 60) && near(footerEnd, 770), "They do not stay at the edges");
    for (const auto &effect : shown()) {
        const double top = effect.top - 200;
        const double bottom = effect.bottom - 200;
        require(
            (near(top, 0) && near(bottom, headerEnd + 40)) ||
                (near(top, footerTop - 40) && near(bottom, 800)),
            "An effect does not reach to the end of what is pinned"
        );
    }
    // They are read over the effects, and the rows are below.
    const auto place = [&](const auto &matches) {
        const auto children = table->subviews();
        return std::ranges::find_if(children, matches) - children.begin();
    };
    const auto isEffect = [](const auto &view) { return view->layer()->name() == "ScrollEdgeEffect"; };
    const auto effect = place(isEffect);
    require(
        place([&](const auto &view) { return view == header; }) > effect &&
            place([&](const auto &view) { return view == footer; }) > effect,
        "An effect covers what is pinned"
    );
    for (const auto &row : table->visibleCells()) {
        require(place([&](const auto &view) { return view == row; }) < effect, "A row is over an effect");
    }

    // The footer pushes the header away, which fades, and goes under the effect, which does not shrink.
    table->setContentOffset({0, 600}, false);
    f.advance();
    const double height = headerEnd - headerTop;
    const double end = std::get<0>(pinned(CollectionElementKindSectionFooter)) + 600;
    table->setContentOffset({0, end - 60 - height / 2}, false);
    f.advance();
    const auto [pushedTop, pushedEnd, pushed] = pinned(CollectionElementKindSectionHeader);
    require(near(pushedEnd, 60 + height / 2), "The footer does not push the header");
    require(near(pushed->alpha(), 0.5), "A header does not fade as it is pushed away");
    require(
        std::ranges::any_of(
            shown(),
            [&](const auto &shownEffect) {
                return near(shownEffect.bottom - table->contentOffset().y, 60 + height + 40);
            }
        ),
        "The effect shrinks as the header is pushed away"
    );
    const auto leaving = std::get<2>(pinned(CollectionElementKindSectionFooter));
    require(
        place([&](const auto &view) { return view == leaving; }) <
            place([&](const auto &view) { return view == pushed; }),
        "A footer is over a header"
    );

    table->setContentOffset({0, -60}, false);
    f.advance();
    require(shown().size() == 1, "The effect of the header stayed");
}

// The large title unfolds as the content comes back, and the content does not move with it whatever the frame
// it unfolds in is.
void anAnimatedScrollEndsWhereItWasSent() {
    for (const double frame : {1.0 / 60, 2.0}) {
        struct Observer : ScrollViewDelegate {
            int ends = 0;

            void scrollViewDidEndScrollingAnimation(ScrollView &) override {
                ++ends;
            }
        };

        ComponentScene f;
        const auto observer = std::make_shared<Observer>();
        const auto content = std::make_shared<ScrollView>();
        content->setContentSize({400, 2000});
        content->setDelegate(observer);
        const auto page = std::make_shared<ViewController>();
        page->setTitle("Library");
        page->setView(content);
        const auto navigation = std::make_shared<NavigationController>();
        navigation->navigationBar()->setPrefersLargeTitles(true);
        navigation->setViewControllers({page}, false);
        f.window->setRootViewController(navigation);
        f.advance(0.5);
        const double unfolded = content->adjustedContentInset().top_;
        content->setContentOffset({0, 200}, false);
        f.advance(0.5);
        const double folded = content->adjustedContentInset().top_;
        require(folded < unfolded, "The large title stayed over a scrolled content");

        content->setContentOffset({0, -unfolded}, true);
        f.advance();
        for (const double end = f.time + 2; f.time < end;) {
            f.time += frame;
            f.scene->update(f.time);
        }
        require(content->adjustedContentInset().top_ == unfolded, "The large title did not come back");
        require(content->contentOffset().y == -unfolded, "The title that unfolded moved the content");
        require(observer->ends == 1, "The end of the scroll is told once");
    }
}

// The page gives its scroll view a size after the navigation controller has placed the title in it.
void aLargeTitleHasTheWidthOfItsPage() {
    ComponentScene f;
    const auto page = std::make_shared<ViewController>();
    page->setTitle("Library");
    const auto scrollView = std::make_shared<ScrollView>();
    page->view()->addSubview(scrollView);
    const auto navigation = std::make_shared<NavigationController>();
    navigation->navigationBar()->setPrefersLargeTitles(true);
    navigation->setViewControllers({page});
    f.window->setRootViewController(navigation);
    f.advance();
    scrollView->setFrame(page->view()->bounds());
    scrollView->setContentSize({page->view()->bounds().size.width, 3000});
    f.advance();
    const auto title = scrollView->subviews().front();
    require(title->bounds().size.width == scrollView->bounds().size.width, "The large title has no width");
}

// A bar on its way in or out has no length for a moment.
void anEdgeWithoutLengthHasAMask() {
    const auto gradient = detail::thinFilmBlurGradient(0, 0, 0);
    require(std::isfinite(gradient.start), "The film of a bar without length starts nowhere");
    detail::createPocketBlurAndFillMaskImage(128, true, gradient, detail::thinFilmFillGradient());
}
} // namespace

int main() {
    try {
        anAnimatedScrollEndsWhereItWasSent();
        theContentFadesUnderWhatFloats();
        nothingFadesAtTheEnd();
        anInteractionLeavesNothingBehind();
        theBarsCoverTheirEdge();
        theWidthKeepsTheMasks();
        whatIsPinnedIsPartOfTheEdge();
        anEdgeWithoutLengthHasAMask();
        aLargeTitleHasTheWidthOfItsPage();
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
