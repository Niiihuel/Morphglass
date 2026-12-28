//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Scene/GlassBackgroundFilter.h"
#include "Source/Glass/GlassMaterialProvider/GlassMaterialProvider.h"
#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Controllers/AlertController/AlertController.h"
#include "Morphglass/Controllers/Presentation/PopoverPresentationController.h"
#include "Morphglass/Controllers/Presentation/SheetPresentationController.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/NavigationBar/NavigationBar.h"
#include "Morphglass/Views/TabBar/TabBar.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include "Morphglass/VisualEffects/GlassEffect.h"
#include <algorithm>
#include <array>
#include <functional>
#include <iostream>
#include <string>
#include <vector>

// What Apple's glass is when a person asks for less transparency, and that every glass here follows.
namespace {
using namespace morphglass;
using namespace morphglass::testing;
using detail::glass::GlassMaterialProvider;
using detail::glass::GlassVariant;
using detail::glass::ResolvedGlass;

ResolvedGlass resolve(GlassVariant variant, double side, bool dark, bool reduces) {
    return GlassMaterialProvider::resolve(
        {variant,
         {side, side},
         dark ? UserInterfaceStyle::Dark : UserInterfaceStyle::Light,
         std::nullopt,
         3,
         std::nullopt,
         reduces}
    );
}

// What a glass makes of a plain color behind it, as the filter does.
double drawn(const ResolvedGlass &glass, const std::array<double, 3> &behind, size_t channel) {
    const double luma = 0.2126 * behind[0] + 0.7152 * behind[1] + 0.0722 * behind[2];
    const double color = glass.faceBlack * 255 + (glass.faceWhite - glass.faceBlack) * luma +
                         glass.faceSaturation * (behind[channel] - luma);
    return std::clamp(color, 0.0, 255.0);
}

// The middle of Apple's, of 255, over the same colors.
void colors() {
    struct Row {
        std::array<double, 3> behind, light, dark, clearLight, clearDark;
    };

    const Row rows[] = {
        {{0, 0, 0}, {242, 242, 242}, {20, 20, 20}, {66, 66, 66}, {11, 11, 11}},
        {{128, 128, 128}, {242, 242, 242}, {20, 20, 20}, {131, 131, 131}, {69, 69, 69}},
        {{255, 255, 255}, {242, 242, 242}, {20, 20, 20}, {195, 195, 195}, {126, 126, 126}},
        {{255, 0, 0}, {255, 233, 233}, {74, 5, 5}, {198, 65, 65}, {117, 14, 13}},
        {{0, 0, 255}, {239, 239, 255}, {15, 15, 84}, {65, 65, 199}, {12, 12, 116}},
        {{51, 128, 153}, {231, 245, 249}, {3, 24, 31}, {91, 131, 144}, {37, 68, 79}},
    };
    for (const double side : {44.0, 88.0, 200.0}) {
        for (const auto &row : rows) {
            for (size_t channel = 0; channel < 3; ++channel) {
                const auto is = [&](GlassVariant variant, bool dark, const std::array<double, 3> &apple) {
                    return std::abs(
                               drawn(resolve(variant, side, dark, true), row.behind, channel) - apple[channel]
                           ) < 3;
                };
                require(is(GlassVariant::Regular, false, row.light), "Another light glass");
                require(is(GlassVariant::Regular, true, row.dark), "Another dark glass");
                require(is(GlassVariant::Clear, false, row.clearLight), "Another clear glass");
                require(is(GlassVariant::Clear, true, row.clearDark), "Another clear glass in the dark");
            }
        }
    }
}

void lensesStayClear() {
    for (const auto variant : {GlassVariant::Control, GlassVariant::Slider, GlassVariant::Loupe}) {
        for (const bool dark : {false, true}) {
            require(resolve(variant, 40, dark, true) == resolve(variant, 40, dark, false), "A lens changes");
        }
    }
}

using Glasses = std::vector<const lightmorph::GlassBackgroundFilter *>;

// Every glass in a layer tree; lenses have no blur fill.
void collect(const lightmorph::Layer &layer, Glasses &glasses) {
    for (const auto &filter : layer.filters()) {
        const auto *glass = dynamic_cast<const lightmorph::GlassBackgroundFilter *>(filter.get());
        if (glass && glass->inputs().blurFillBlurRadius > 0) {
            glasses.push_back(glass);
        }
    }
    for (const auto &sublayer : layer.sublayers()) {
        collect(*sublayer, glasses);
    }
}

// What is on screen hides what is behind it as soon as a person asks for it, and shows it again after.
void everyGlassFollows(
    const std::string &name, size_t count, const std::function<void(ComponentScene &)> &show
) {
    ComponentScene f;
    show(f);
    f.advance(1.5);
    Glasses glasses;
    collect(*f.window->outermostLayer(), glasses);
    require(glasses.size() == count, name + " has " + std::to_string(glasses.size()) + " glasses");
    const auto reduce = [&](bool reduces) {
        auto traits = f.scene->traitCollection();
        traits.accessibilityReduceTransparency = reduces;
        f.scene->setTraitCollection(traits);
        f.advance(0.1);
    };
    std::vector<double> before;
    for (const auto *glass : glasses) {
        before.push_back(glass->inputs().faceColorMatrixWhite);
    }
    reduce(true);
    for (const auto *glass : glasses) {
        const auto &inputs = glass->inputs();
        require(
            near(inputs.faceColorMatrixWhite, inputs.faceColorMatrixBlack) &&
                inputs.blurFillBlurRadius == 0 && inputs.innerRefractionAmount == 0,
            name + " still shows what is behind it"
        );
    }
    reduce(false);
    for (size_t index = 0; index < glasses.size(); ++index) {
        require(
            near(glasses[index]->inputs().faceColorMatrixWhite, before[index]), name + " stays as it was"
        );
    }
}
} // namespace

int main() {
    try {
        colors();
        lensesStayClear();
        everyGlassFollows("A glass effect", 1, [](ComponentScene &f) {
            const auto view =
                std::make_shared<VisualEffectView>(GlassEffect::effectWithStyle(GlassEffectStyle::Regular));
            view->setFrame({20, 100, 200, 60});
            f.root->view()->addSubview(view);
        });
        everyGlassFollows("A tab bar", 1, [](ComponentScene &f) {
            const auto bar = std::make_shared<TabBar>();
            bar->setItems({{"first", "First"}, {"second", "Second"}});
            bar->setFrame({0, 700, 400, 83});
            f.root->view()->addSubview(bar);
        });
        everyGlassFollows("A navigation bar", 1, [](ComponentScene &f) {
            const auto bar = std::make_shared<NavigationBar>();
            const auto item = std::make_shared<NavigationItem>("Title");
            item->setRightBarButtonItem(BarButtonItem::systemItem(BarButtonSystemItem::Close));
            bar->setItems({item});
            bar->setFrame({0, 100, 400, 54});
            f.root->view()->addSubview(bar);
        });
        everyGlassFollows("An alert", 1, [](ComponentScene &f) {
            const auto alert = AlertController::create("Delete?", "It can't be undone.");
            alert->addAction(AlertAction::create("OK", AlertAction::Style::Default, nullptr));
            f.root->present(alert);
        });
        everyGlassFollows("A menu", 1, [](ComponentScene &f) {
            const auto button = std::make_shared<Button>(ButtonType::System);
            button->setFrame({120, 200, 90, 44});
            button->setMenu(Menu::create({Action::create("One"), Action::create("Two")}));
            button->setShowsMenuAsPrimaryAction(true);
            f.root->view()->addSubview(button);
            f.advance(0.1);
            f.tap(f.centerOf(button));
        });
        everyGlassFollows("A sheet", 1, [](ComponentScene &f) {
            const auto page = std::make_shared<ViewController>();
            page->setModalPresentationStyle(PresentationStyle::PageSheet);
            page->sheetPresentationController()->setDetents({SheetPresentationController::Detent::medium()});
            f.root->present(page);
        });
        everyGlassFollows("A popover", 1, [](ComponentScene &f) {
            f.becomePad();
            const auto page = std::make_shared<ViewController>();
            page->setModalPresentationStyle(PresentationStyle::Popover);
            page->setPreferredContentSize({200, 200});
            page->popoverPresentationController()->setSourceView(f.root->view());
            page->popoverPresentationController()->setSourceRect(lightmorph::Rect{100, 200, 40, 40});
            f.root->present(page);
        });
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    std::cout << "Reduce transparency tests passed\n";
}
