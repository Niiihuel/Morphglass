//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "UiUi/Views/ControlGroup/ControlGroup.h"
#include "UiUi/Views/Button/Button.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace uiui {
namespace {
constexpr double height = 44;
constexpr double separatorInset = 12;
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
    setBackgroundColor(Color::secondarySystemFill());
    layer()->setCornerCurve(ipr::CornerCurve::Continuous);
    setClipsToBounds(true);
    for (const auto &button : buttons_) {
        addSubview(button);
    }
    for (size_t index = 1; index < buttons_.size(); ++index) {
        separators_.push_back(std::make_shared<View>());
        separators_.back()->setUserInteractionEnabled(false);
        separators_.back()->setBackgroundColor(Color::separator());
        addSubview(separators_.back());
    }
}

void ControlGroup::setSpacing(double spacing) {
    if (!(spacing >= 0)) {
        throw std::invalid_argument("The spacing of a control group cannot be negative");
    }
    spacing_ = spacing;
    setBackgroundColor(spacing > 0 ? Color::clear() : Color::secondarySystemFill());
    for (const auto &separator : separators_) {
        separator->setHidden(spacing > 0);
    }
    setNeedsLayout();
}

ipr::Size ControlGroup::sizeThatFits(ipr::Size) const {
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
    const double line = 1 / std::max(1.0, traitCollection().displayScale);
    for (size_t index = 0; index < buttons_.size(); ++index) {
        const double x = width * static_cast<double>(reversed ? buttons_.size() - 1 - index : index);
        buttons_[index]->setFrame({x, 0, width - spacing_, size.height});
        if (index > 0) {
            separators_[index - 1]->setFrame(
                {width * static_cast<double>(index) - line / 2,
                 separatorInset,
                 line,
                 std::max(0.0, size.height - separatorInset * 2)}
            );
        }
    }
}
} // namespace uiui
