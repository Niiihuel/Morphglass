//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Images/Image.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include <tuple>
#include <vector>

namespace {
using namespace morphglass;
using namespace morphglass::testing;
using Style = ButtonConfiguration::Style;
using Size = ButtonConfiguration::Size;

ButtonConfiguration titled(Style style = Style::Plain) {
    ButtonConfiguration configuration;
    configuration.style = style;
    configuration.title = "Title";
    return configuration;
}

lightmorph::Size sizeOf(const ButtonConfiguration &configuration) {
    const auto button = std::make_shared<Button>();
    button->setConfiguration(configuration);
    return button->sizeThatFits({});
}

lightmorph::Size symbolSize(const std::shared_ptr<View> &button) {
    for (const auto &child : button->subviews()) {
        if (const auto view = std::dynamic_pointer_cast<ImageView>(child); view && view->image()) {
            return view->image()->size();
        }
    }
    throw std::runtime_error("The button shows no symbol");
}

void hasTheSizesOfTheSystem() {
    auto configuration = titled();
    const double medium = sizeOf(configuration).height;
    configuration.setButtonSize(Size::Medium);
    require(near(sizeOf(configuration).height, medium), "The medium size is not the default");
    configuration.setButtonSize(Size::Small);
    require(sizeOf(configuration).height < medium, "The small size is not smaller");
    configuration.setButtonSize(Size::Large);
    require(near(sizeOf(configuration).height, medium + 16), "The large size has other margins");
}

// A symbol goes with the title, and does not make the button taller.
void fitsSymbolsToTheTitle() {
    for (const Size size : {Size::Mini, Size::Small, Size::Medium, Size::Large}) {
        auto configuration = titled();
        configuration.setButtonSize(size);
        const double height = sizeOf(configuration).height;
        configuration.image = Image::systemNamed("star");
        require(configuration.image != nullptr, "There is no star");
        require(near(sizeOf(configuration).height, height, 0.4), "The symbol makes the button taller");
        configuration.title.reset();
        require(near(sizeOf(configuration).height, height, 0.4), "A symbol alone is not as tall as a title");
    }
    ComponentScene f;
    const auto button = std::make_shared<Button>();
    auto configuration = titled();
    configuration.image = Image::systemNamed("star");
    button->setConfiguration(configuration);
    button->setFrame({20, 100, 200, 50});
    f.root->view()->addSubview(button);
    f.advance(0.1);
    const double automatic = symbolSize(button).width;
    configuration.image = Image::systemNamed("star", ImageSymbolConfiguration::withPointSize(40));
    button->setConfiguration(configuration);
    f.advance(1);
    require(symbolSize(button).width > 1.5 * automatic, "A symbol loses its own size");
}

void marksTheSelectedState() {
    ComponentScene f;
    const auto color = [&](Style style, bool selected) {
        const auto button = std::make_shared<Button>();
        button->setTintColor(Color(1, 0, 0, 1));
        button->setConfiguration(titled(style));
        button->setSelected(selected);
        button->setFrame({20, 100, 200, 50});
        f.root->view()->addSubview(button);
        f.advance(1);
        const auto result = button->titleLabel()->textColor().components(button->traitCollection());
        button->removeFromSuperview();
        return result;
    };
    const lightmorph::Color tint{1, 0, 0, 1};
    const lightmorph::Color white{1, 1, 1, 1};
    require(!(color(Style::Gray, false) == tint), "A gray button has the tint");
    require(color(Style::Gray, true) == tint, "A selected gray button does not have the tint");
    require(color(Style::Tinted, false) == tint, "A tinted button does not have the tint");
    require(color(Style::Tinted, true) == white, "A selected tinted button is not filled");
    require(color(Style::Glass, true) == white, "A selected glass is not prominent");
}

// Measured on iOS 27: a button taller than a line keeps the corners of one that is not, and glass is a
// capsule.
void keepsItsCorners() {
    ComponentScene f({402, 874});
    auto traits = f.scene->traitCollection();
    traits.userInterfaceIdiom = UserInterfaceIdiom::Phone;
    traits.displayScale = 3;
    f.scene->setTraitCollection(traits);
    const auto button = std::make_shared<Button>();
    f.root->view()->addSubview(button);
    button->setFrame({10, 100, 88, 150});
    const auto radius = [&](Size size, Style style = Style::Gray) {
        auto configuration = titled(style);
        configuration.setButtonSize(size);
        button->setConfiguration(configuration);
        f.advance();
        double result = button->layer()->cornerRadius();
        for (const auto &child : button->subviews()) {
            result = std::max(result, static_cast<double>(child->layer()->cornerRadius()));
        }
        return result;
    };
    require(near(radius(Size::Mini), 14), "Mini");
    require(near(radius(Size::Small), 14), "Small");
    require(near(radius(Size::Medium), 17), "Medium");
    require(near(radius(Size::Large), 25), "Large");
    require(near(radius(Size::Medium, Style::Glass), 44), "Glass");
    // In a page that has no width yet, less its margins.
    button->setFrame({10, 100, -6, 44});
    require(near(radius(Size::Medium, Style::Glass), 0), "Glass without a size");
    button->setFrame({10, 100, 88, 150});
    const std::vector<std::tuple<ContentSizeCategory, double, double>> measured{
        {ContentSizeCategory::ExtraSmall, 14.667, 14},
        {ContentSizeCategory::ExtraExtraExtraLarge, 22.333, 23},
        {ContentSizeCategory::AccessibilityLarge, 31, 33}
    };
    for (const auto &[category, corner, size] : measured) {
        traits.preferredContentSizeCategory = category;
        f.scene->setTraitCollection(traits);
        f.advance();
        require(near(radius(Size::Medium), corner, 0.34), "The corners follow the text's size");
        require(
            near(button->titleLabel()->font().pointSize(), size), "The title is that of the text style's size"
        );
    }
}
} // namespace

int main() {
    try {
        hasTheSizesOfTheSystem();
        fitsSymbolsToTheTitle();
        marksTheSelectedState();
        keepsItsCorners();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
