//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Scene/GlassBackgroundFilter.h"
#include "Scene/LuminanceCurveMapFilter.h"
#include "Source/Colors/Internal/ControlColors.h"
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
#include "Morphglass/VisualEffects/BlurEffect.h"
#include "Morphglass/VisualEffects/GlassEffect.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <iostream>
#include <string>
#include <tuple>
#include <vector>

// What Apple's glass is when a person asks for less transparency or for more contrast, and that every glass
// here follows, as the blurs do.
namespace {
using namespace morphglass;
using namespace morphglass::testing;
using detail::glass::GlassMaterialProvider;
using detail::glass::GlassVariant;
using detail::glass::ResolvedGlass;

enum class Wish { None, LessTransparency, MoreContrast };

ResolvedGlass resolve(GlassVariant variant, double side, bool dark, Wish wish) {
    return GlassMaterialProvider::resolve(
        {variant,
         {side, side},
         dark ? UserInterfaceStyle::Dark : UserInterfaceStyle::Light,
         std::nullopt,
         3,
         std::nullopt,
         wish == Wish::LessTransparency,
         wish == Wish::MoreContrast}
    );
}

// What a glass makes of a plain color behind it, as the filter does.
double drawn(const ResolvedGlass &glass, const std::array<double, 3> &behind, size_t channel) {
    const auto lumaOf = [](const std::array<double, 3> &color) {
        return 0.2126 * color[0] + 0.7152 * color[1] + 0.0722 * color[2];
    };
    const double ceiling = 1 - (1 - glass.faceMaxLuminance) * lumaOf(behind) / 255;
    const double luma = lumaOf(behind) * ceiling;
    const double face = glass.faceBlack * 255 + (glass.faceWhite - glass.faceBlack) * luma +
                        glass.faceSaturation * (behind[channel] * ceiling - luma);
    const double filled = std::lerp(face, glass.faceFillWhite * 255, glass.faceFillOpacity);
    return std::clamp(filled, 0.0, 255.0);
}

struct Row {
    std::array<double, 3> behind, light, dark, clearLight, clearDark;
};

// The middle of Apple's, of 255, over the same colors.
void colors(Wish wish, const std::vector<Row> &rows, const std::vector<double> &sides) {
    for (const double side : sides) {
        for (const auto &row : rows) {
            for (size_t channel = 0; channel < 3; ++channel) {
                const auto is = [&](GlassVariant variant, bool dark, const std::array<double, 3> &apple) {
                    return std::abs(
                               drawn(resolve(variant, side, dark, wish), row.behind, channel) - apple[channel]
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

void lensesStayClear(Wish wish) {
    for (const auto variant : {GlassVariant::Control, GlassVariant::Slider, GlassVariant::Loupe}) {
        for (const bool dark : {false, true}) {
            require(
                resolve(variant, 40, dark, wish) == resolve(variant, 40, dark, Wish::None), "A lens changes"
            );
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
    const auto ask = [&](Wish wish) {
        auto traits = f.scene->traitCollection();
        traits.accessibilityReduceTransparency = wish == Wish::LessTransparency;
        traits.accessibilityContrast =
            wish == Wish::MoreContrast ? AccessibilityContrast::High : AccessibilityContrast::Normal;
        f.scene->setTraitCollection(traits);
        f.advance(0.1);
    };
    std::vector<lightmorph::GlassFace> before;
    for (const auto *glass : glasses) {
        before.push_back(glass->face());
    }
    ask(Wish::LessTransparency);
    for (const auto *glass : glasses) {
        const auto &inputs = glass->inputs();
        require(
            near(inputs.faceColorMatrixWhite, inputs.faceColorMatrixBlack, 0.03) &&
                inputs.blurFillBlurRadius == 0 && inputs.innerRefractionAmount == 0,
            name + " still shows what is behind it"
        );
    }
    ask(Wish::MoreContrast);
    for (const auto *glass : glasses) {
        require(
            near(glass->face().fillColor.alpha, 0.5425) && glass->inputs().innerRefractionAmount != 0,
            name + " has no more contrast"
        );
    }
    ask(Wish::None);
    for (size_t index = 0; index < glasses.size(); ++index) {
        require(glasses[index]->face() == before[index], name + " stays as it was");
    }
}

// What stays legible over a color that is light with more contrast in the dark appearance.
void colorsOverTints() {
    const auto resolved = [](const Color &color, UserInterfaceStyle style, AccessibilityContrast contrast) {
        TraitCollection traits;
        traits.userInterfaceStyle = style;
        traits.accessibilityContrast = contrast;
        const auto components = color.components(traits);
        return std::array{
            std::lround(components.red * 255),
            std::lround(components.green * 255),
            std::lround(components.blue * 255)
        };
    };
    constexpr auto light = UserInterfaceStyle::Light, dark = UserInterfaceStyle::Dark;
    constexpr auto normal = AccessibilityContrast::Normal, high = AccessibilityContrast::High;
    const std::array white{255L, 255L, 255L}, black{0L, 0L, 0L}, deepRed{233L, 21L, 45L};
    const auto mark = detail::prominentForegroundColor();
    require(
        resolved(mark, dark, normal) == white && resolved(mark, light, high) == white &&
            resolved(mark, dark, high) == black,
        "A prominent button's mark has another color"
    );
    const auto badge = detail::badgeColor();
    require(
        resolved(badge, light, high) == deepRed && resolved(badge, dark, high) == deepRed &&
            resolved(badge, dark, normal) == resolved(Color::systemRed(), dark, normal),
        "A badge has another color"
    );
}

// Of the materials only those of bars hide more, and the older blurs become a color.
void blurs() {
    const auto layers = [](const std::shared_ptr<View> &view, const auto &visit) {
        const auto walk = [&](const auto &self, const lightmorph::Layer &layer) -> void {
            visit(layer);
            for (const auto &sublayer : layer.sublayers()) {
                self(self, *sublayer);
            }
        };
        walk(walk, *view->outermostLayer());
    };
    for (const auto &[style, normal, reduced] :
         {std::tuple(BlurEffectStyle::SystemMaterial, 0.75, 0.75),
          std::tuple(BlurEffectStyle::SystemChromeMaterial, 0.75, 0.818),
          std::tuple(BlurEffectStyle::SystemChromeMaterialDark, 0.75, 0.9255)}) {
        ComponentScene f;
        const auto view = std::make_shared<VisualEffectView>(BlurEffect::effectWithStyle(style));
        view->setFrame({20, 100, 200, 60});
        f.root->view()->addSubview(view);
        for (const bool reduces : {false, true, false}) {
            auto traits = f.scene->traitCollection();
            traits.accessibilityReduceTransparency = reduces;
            f.scene->setTraitCollection(traits);
            f.advance(0.1);
            double amount = 0;
            layers(view, [&](const lightmorph::Layer &layer) {
                for (const auto &filter : layer.filters()) {
                    if (const auto *curve =
                            dynamic_cast<const lightmorph::LuminanceCurveMapFilter *>(filter.get())) {
                        amount = curve->amount();
                    }
                }
            });
            require(near(amount, reduces ? reduced : normal), "A material hides another amount");
        }
    }
    ComponentScene f;
    auto traits = f.scene->traitCollection();
    traits.accessibilityReduceTransparency = true;
    f.scene->setTraitCollection(traits);
    const auto view = std::make_shared<VisualEffectView>(BlurEffect::effectWithStyle(BlurEffectStyle::Light));
    view->setFrame({20, 100, 200, 60});
    f.root->view()->addSubview(view);
    f.advance(0.1);
    bool covered = false;
    layers(view, [&](const lightmorph::Layer &layer) {
        const auto color = layer.backgroundColor();
        covered |= color.alpha == 1 && near(color.red, 212.0 / 255);
    });
    require(covered, "An older blur still shows what is behind it");
}
} // namespace

int main() {
    try {
        colors(
            Wish::LessTransparency,
            {
                {{0, 0, 0}, {250, 250, 250}, {20, 20, 20}, {88, 88, 88}, {24, 24, 24}},
                {{128, 128, 128}, {253, 253, 253}, {20, 20, 20}, {76, 76, 76}, {12, 12, 12}},
                {{255, 255, 255}, {255, 255, 255}, {20, 20, 20}, {64, 64, 64}, {0, 0, 0}},
                {{255, 0, 0}, {255, 242, 242}, {72, 7, 7}, {218, 46, 46}, {124, 0, 0}},
                {{0, 0, 255}, {247, 247, 255}, {15, 15, 85}, {74, 74, 246}, {13, 13, 146}},
                {{51, 128, 153}, {242, 255, 255}, {6, 24, 29}, {35, 87, 104}, {0, 21, 34}},
            },
            {44, 88, 200}
        );
        // A large one also takes light from around it, which this does not count.
        colors(
            Wish::MoreContrast,
            {
                {{0, 0, 0}, {185, 185, 185}, {27, 27, 27}, {17, 17, 17}, {17, 17, 17}},
                {{128, 128, 128}, {222, 222, 222}, {40, 40, 40}, {58, 58, 58}, {58, 58, 58}},
                {{255, 255, 255}, {254, 254, 254}, {46, 46, 46}, {99, 99, 99}, {99, 99, 99}},
                {{255, 0, 0}, {255, 177, 177}, {124, 9, 9}, {139, 6, 6}, {139, 6, 6}},
                {{0, 0, 255}, {182, 182, 255}, {21, 21, 141}, {13, 13, 146}, {13, 13, 146}},
                {{51, 128, 153}, {190, 223, 234}, {13, 45, 55}, {21, 61, 74}, {21, 61, 74}},
            },
            {44}
        );
        lensesStayClear(Wish::LessTransparency);
        lensesStayClear(Wish::MoreContrast);
        blurs();
        colorsOverTints();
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
