//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Views/ContentUnavailable/ContentUnavailableView.h"
#include "Morphglass/Views/ActivityIndicatorView/ActivityIndicatorView.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include <algorithm>
#include <cmath>

namespace morphglass {
ContentUnavailableView::ContentUnavailableView(ContentUnavailableConfiguration configuration)
    : configuration_(std::move(configuration)) {
    layer()->setName("ContentUnavailableView");
}

std::shared_ptr<const ContentConfiguration> ContentUnavailableView::configuration() const {
    return std::make_shared<ContentUnavailableConfiguration>(configuration_);
}

void ContentUnavailableView::setConfiguration(std::shared_ptr<const ContentConfiguration> configuration) {
    if (const auto value = std::dynamic_pointer_cast<const ContentUnavailableConfiguration>(configuration)) {
        configuration_ = *value;
        if (stack_) {
            stack_->removeFromSuperview();
            stack_.reset();
        }
        invalidateIntrinsicContentSize();
        setNeedsLayout();
    }
}

bool ContentUnavailableView::supportsConfiguration(const ContentConfiguration &configuration) const {
    return dynamic_cast<const ContentUnavailableConfiguration *>(&configuration) != nullptr;
}

void ContentUnavailableView::safeAreaInsetsDidChange() {
    View::safeAreaInsetsDidChange();
    setNeedsLayout();
}

void ContentUnavailableView::rebuild() {
    std::vector<std::shared_ptr<View>> views;
    std::vector<double> gaps;
    const auto add = [&](std::shared_ptr<View> view, double gap) {
        views.push_back(std::move(view));
        gaps.push_back(gap);
    };
    if (configuration_.showsActivityIndicator()) {
        auto indicator = std::make_shared<ActivityIndicatorView>();
        indicator->setGear({.diameter = 32, .spokeLength = 10, .spokeThickness = 4});
        indicator->startAnimating();
        add(std::move(indicator), 0);
    } else if (configuration_.image) {
        const auto &properties = configuration_.imageProperties;
        auto image = std::make_shared<ImageView>();
        image->setImage(
            properties.preferredSymbolConfiguration && configuration_.image->isSymbolImage()
                ? configuration_.image->withConfiguration(*properties.preferredSymbolConfiguration)
                : configuration_.image
        );
        if (properties.tintColor) {
            image->setTintColor(*properties.tintColor);
        }
        add(std::move(image), 0);
    }
    const auto addText =
        [&](const std::optional<std::string> &text, const ListContentTextProperties &properties, double gap) {
            if (!text || text->empty()) {
                return;
            }
            auto label = std::make_shared<Label>();
            label->setFont(properties.font);
            label->setAdjustsFontForContentSizeCategory(true);
            label->setTextColor(properties.color);
            label->setTextAlignment(properties.alignment);
            label->setNumberOfLines(properties.numberOfLines);
            label->setText(*text);
            add(std::move(label), gap);
        };
    addText(configuration_.text, configuration_.textProperties, configuration_.imageToTextPadding);
    addText(
        configuration_.secondaryText,
        configuration_.secondaryTextProperties,
        configuration_.textToSecondaryTextPadding
    );
    double gap = configuration_.textToButtonPadding;
    for (const auto *properties : {&configuration_.button, &configuration_.secondaryButton}) {
        if (!properties->configuration.title && !properties->configuration.image) {
            continue;
        }
        auto button = std::make_shared<Button>(ButtonType::System);
        button->setConfiguration(properties->configuration);
        if (properties->action) {
            button->addAction(
                [action = properties->action](const auto &) { action(); },
                ControlEvent::PrimaryActionTriggered
            );
        }
        add(std::move(button), gap);
        gap = configuration_.buttonToSecondaryButtonPadding;
    }
    stack_ = StackView::create(views);
    stack_->setAxis(Axis::Vertical);
    stack_->setAlignment(StackViewAlignment::Center);
    for (size_t index = 1; index < views.size(); ++index) {
        stack_->setCustomSpacing(gaps[index], views[index - 1]);
    }
    addSubview(stack_);
}

lightmorph::Rect ContentUnavailableView::contentArea() const {
    const auto safe = safeAreaInsets();
    const auto &margins = configuration_.directionalLayoutMargins;
    const bool rtl = effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    const double left = safe.left + (rtl ? margins.trailing : margins.leading);
    const double right = safe.right + (rtl ? margins.leading : margins.trailing);
    const double top = safe.top + margins.top;
    const auto size = bounds().size;
    return {
        left,
        top,
        std::max(0.0, size.width - left - right),
        std::max(0.0, size.height - top - safe.bottom - margins.bottom)
    };
}

lightmorph::Size ContentUnavailableView::sizeThatFits(lightmorph::Size size) const {
    // It fills the room it is given.
    return size;
}

void ContentUnavailableView::layoutSubviews() {
    if (!stack_) {
        rebuild();
    }
    const auto area = contentArea();
    const auto size = stack_->sizeThatFits(area.size);
    const double width = std::min(size.width, area.size.width);
    stack_->setFrame(
        {std::round(area.origin.x + (area.size.width - width) / 2),
         std::round(area.origin.y + (area.size.height - size.height) / 2),
         width,
         size.height}
    );
}
} // namespace morphglass
