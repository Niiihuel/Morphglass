//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Source/Views/Widget/WidgetPanel.h"
#include "Morphglass/Text/Localization/Localization.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace morphglass::detail::widget {
namespace {
// Measured on macOS 27, where it is dark in the light too.
constexpr double cornerRadius = 22;
constexpr float shadowOpacity = 0.3F;
constexpr double shadowRadius = 9;
constexpr double boxInset = 20;
constexpr double boxTop = 114;
constexpr double boxRadius = 9;
constexpr double boxPadding = 19;
constexpr double rowHeight = 53;
constexpr float boxWhite = 70.0F / 255;
constexpr float buttonWhite = 19.0F / 255;

std::shared_ptr<Label>
addText(View &view, const std::string &text, Font font, Color color, lightmorph::Rect frame) {
    const auto label = std::make_shared<Label>();
    label->setText(text);
    label->setFont(std::move(font));
    label->setTextColor(std::move(color));
    label->setNumberOfLines(0);
    label->setFrame(frame);
    view.addSubview(label);
    return label;
}
} // namespace

std::shared_ptr<View>
makePanel(const Widget &widget, const std::string &identifier, std::function<void()> done) {
    const auto panel = std::make_shared<View>();
    panel->setOverrideUserInterfaceStyle(UserInterfaceStyle::Dark);
    panel->setBounds({0, 0, panelSize.width, panelSize.height});
    panel->setBackgroundColor(Color::black());
    panel->layer()->setCornerRadius(cornerRadius);
    panel->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
    panel->layer()->setShadowOpacity(shadowOpacity);
    panel->layer()->setShadowRadius(shadowRadius);
    panel->layer()->setShadowOffset({0, 2});
    if (widget.applicationImage) {
        const auto icon = std::make_shared<ImageView>(widget.applicationImage);
        icon->setFrame({26, 20, 30, 30});
        panel->addSubview(icon);
    }
    addText(*panel, widget.name, Font::systemFont(13, FontWeight::Bold), Color::white(), {70, 20, 180, 17});
    addText(*panel, widget.application, Font::systemFont(11), Color::secondaryLabel(), {70, 36, 180, 15});
    const auto description = addText(
        *panel,
        widget.description,
        Font::systemFont(12),
        Color::secondaryLabel(),
        {30, 68, panelSize.width - 60, 0}
    );
    const double height = std::ceil(description->sizeThatFits({panelSize.width - 60, 1e4}).height);
    description->setFrame({30, 68, panelSize.width - 60, height});

    ButtonConfiguration configuration;
    configuration.style = ButtonConfiguration::Style::Filled;
    configuration.title = Localization::text("Done");
    configuration.titleFont = Font::systemFont(13);
    configuration.contentInsets = {};
    configuration.cornerRadius = 6;
    configuration.backgroundColor = Color(lightmorph::Color{buttonWhite, buttonWhite, buttonWhite, 1});
    configuration.foregroundColor = Color::white();
    const auto button = std::make_shared<Button>(ButtonType::System);
    button->setConfiguration(configuration);
    button->setFrame({panelSize.width - 27 - 56, 16, 56, 24});
    button->addAction([done = std::move(done)](const auto &) { done(); }, ControlEvent::TouchUpInside);
    panel->addSubview(button);

    if (const auto controls = widget.makeConfiguration(identifier)) {
        const double top = std::max(boxTop, 68 + height + 16);
        const double width = panelSize.width - 2 * boxInset;
        const double wanted = controls->sizeThatFits({width - 2 * boxPadding, 1e4}).height;
        const double room = panelSize.height - top - boxInset;
        const auto box = std::make_shared<View>();
        box->setBackgroundColor(Color(lightmorph::Color{boxWhite, boxWhite, boxWhite, 1}));
        box->layer()->setCornerRadius(boxRadius);
        box->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
        box->setFrame({boxInset, top, width, std::clamp(wanted, rowHeight, std::max(rowHeight, room))});
        controls->setFrame({boxPadding, 0, width - 2 * boxPadding, box->bounds().size.height});
        box->addSubview(controls);
        panel->addSubview(box);
    }
    return panel;
}
} // namespace morphglass::detail::widget
