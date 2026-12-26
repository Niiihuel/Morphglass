//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Views/ControlGroup/ControlGroup.h"
#include "Morphglass/Views/Button/Button.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace morphglass {
namespace {
// Measured from SwiftUI in iOS 27, which draws it as a segmented control.
constexpr double height = 32;
constexpr double fontSize = 13;

// A plain button looks like a segment, but for what the app chose.
void restyle(Button &button) {
    if (!button.configuration()) {
        return;
    }
    auto configuration = *button.configuration();
    if (configuration.style != ButtonConfiguration::Style::Plain || configuration.backgroundColor) {
        return;
    }
    if (!configuration.foregroundColor) {
        configuration.foregroundColor = Color::label();
    }
    if (!configuration.titleFont) {
        configuration.titleFont = Font::systemFont(fontSize);
    }
    if (configuration.image && configuration.image->symbolConfiguration()) {
        // The symbols of segments are smaller than those of buttons.
        configuration.image = configuration.image->withConfiguration(
            ImageSymbolConfiguration::withScale(ImageSymbolScale::Medium)
                .applying(*configuration.image->symbolConfiguration())
        );
    }
    button.setConfiguration(std::move(configuration));
}
} // namespace

std::shared_ptr<ControlGroup> ControlGroup::create(std::vector<std::shared_ptr<Button>> buttons) {
    auto group = std::make_shared<ControlGroup>();
    group->install(std::move(buttons));
    return group;
}

void ControlGroup::install(std::vector<std::shared_ptr<Button>> buttons) {
    if (std::ranges::find(buttons, nullptr) != buttons.end()) {
        throw std::invalid_argument("A control group's buttons must exist");
    }
    buttons_ = std::move(buttons);
    setBackgroundColor(Color::tertiarySystemFill());
    layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
    setClipsToBounds(true);
    for (const auto &button : buttons_) {
        restyle(*button);
        addSubview(button);
    }
}

void ControlGroup::setSpacing(double spacing) {
    if (!(spacing >= 0)) {
        throw std::invalid_argument("The spacing of a control group cannot be negative");
    }
    spacing_ = spacing;
    setBackgroundColor(spacing > 0 ? Color::clear() : Color::tertiarySystemFill());
    setNeedsLayout();
}

lightmorph::Size ControlGroup::sizeThatFits(lightmorph::Size) const {
    double widest = 0;
    for (const auto &button : buttons_) {
        widest = std::max(widest, button->sizeThatFits({}).width);
    }
    return {(std::ceil(widest) + spacing_) * static_cast<double>(buttons_.size()) - spacing_, height};
}

void ControlGroup::layoutSubviews() {
    View::layoutSubviews();
    if (buttons_.empty()) {
        return;
    }
    const auto size = bounds().size;
    const bool reversed =
        effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    layer()->setCornerRadius(std::min(size.width, size.height) / 2);
    const double width = (size.width + spacing_) / static_cast<double>(buttons_.size());
    for (size_t index = 0; index < buttons_.size(); ++index) {
        const double x = width * static_cast<double>(reversed ? buttons_.size() - 1 - index : index);
        buttons_[index]->setFrame({x, 0, width - spacing_, size.height});
    }
}
} // namespace morphglass
