//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "UiUi/Images/Image.h"
#include "UiUi/Views/Button/Button.h"
#include "UiUi/Views/ImageView/ImageView.h"
#include "UiUi/Views/Label/Label.h"

namespace {
using namespace uiui;
using namespace uiui::testing;
using Style = ButtonConfiguration::Style;
using Size = ButtonConfiguration::Size;

ButtonConfiguration titled(Style style = Style::Plain) {
    ButtonConfiguration configuration;
    configuration.style = style;
    configuration.title = "Title";
    return configuration;
}

ipr::Size sizeOf(const ButtonConfiguration &configuration) {
    const auto button = std::make_shared<Button>();
    button->setConfiguration(configuration);
    return button->sizeThatFits({});
}

ipr::Size symbolSize(const std::shared_ptr<View> &button) {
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
    const ipr::Color tint{1, 0, 0, 1};
    const ipr::Color white{1, 1, 1, 1};
    require(!(color(Style::Gray, false) == tint), "A gray button has the tint");
    require(color(Style::Gray, true) == tint, "A selected gray button does not have the tint");
    require(color(Style::Tinted, false) == tint, "A tinted button does not have the tint");
    require(color(Style::Tinted, true) == white, "A selected tinted button is not filled");
    require(color(Style::Glass, true) == white, "A selected glass is not prominent");
}
} // namespace

int main() {
    try {
        hasTheSizesOfTheSystem();
        fitsSymbolsToTheTitle();
        marksTheSelectedState();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
