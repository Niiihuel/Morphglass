//
//  Created by ktiays on 2026/9/25.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Morphglass/Views/ListContent/ListContentView.h"
#include "Source/Animation/ViewAnimation/Internal/ViewAnimationState.h"
#include <algorithm>
#include <cmath>

namespace morphglass {
using detail::ViewAnimationState;

ListContentView::ListContentView(ListContentConfiguration configuration)
    : configuration_(std::move(configuration)) {
    setUserInteractionEnabled(false);
}

std::shared_ptr<const ContentConfiguration> ListContentView::configuration() const {
    return std::make_shared<ListContentConfiguration>(configuration_);
}

void ListContentView::setConfiguration(std::shared_ptr<const ContentConfiguration> configuration) {
    if (const auto list = std::dynamic_pointer_cast<const ListContentConfiguration>(configuration)) {
        configuration_ = *list;
        applyConfiguration();
    }
}

bool ListContentView::supportsConfiguration(const ContentConfiguration &configuration) const {
    return dynamic_cast<const ListContentConfiguration *>(&configuration) != nullptr;
}

namespace {
void applyText(
    const std::shared_ptr<Label> &label,
    const std::optional<std::string> &text,
    const std::optional<AttributedString> &attributedText,
    const ListContentTextProperties &properties,
    bool emphasized,
    const Color &tint
) {
    label->setFont(properties.font);
    label->setAdjustsFontForContentSizeCategory(true);
    const bool followsTint = properties.color == Color::tintColor();
    label->setTextColor(emphasized ? Color::white() : (followsTint ? tint : properties.color));
    label->setTextAlignment(properties.alignment);
    label->setLineBreakMode(properties.lineBreakMode);
    label->setNumberOfLines(properties.numberOfLines);
    label->setAdjustsFontSizeToFitWidth(properties.adjustsFontSizeToFitWidth);
    label->setMinimumScaleFactor(properties.minimumScaleFactor);
    if (attributedText) {
        label->setAttributedText(*attributedText);
    } else {
        label->setText(text.value_or(std::string()));
    }
    label->setHidden(label->text().empty());
}
} // namespace

void ListContentView::applyConfiguration() {
    if (!textLabel_) {
        imageView_ = std::make_shared<ImageView>();
        textLabel_ = std::make_shared<Label>();
        secondaryTextLabel_ = std::make_shared<Label>();
        addSubview(imageView_);
        addSubview(textLabel_);
        addSubview(secondaryTextLabel_);
    }
    applyText(
        textLabel_,
        configuration_.text,
        configuration_.attributedText,
        configuration_.textProperties,
        configuration_.isEmphasized,
        tintColor()
    );
    applyText(
        secondaryTextLabel_,
        configuration_.secondaryText,
        configuration_.secondaryAttributedText,
        configuration_.secondaryTextProperties,
        configuration_.isEmphasized,
        tintColor()
    );
    auto image = configuration_.image;
    if (image && image->isSymbolImage()) {
        // A symbol takes the body text style's size at the large scale unless configured.
        auto symbol = ImageSymbolConfiguration::withPointSize(
            Font::preferredFont(FontTextStyle::Body, traitCollection()).pointSize(),
            ImageSymbolWeight::Unspecified,
            ImageSymbolScale::Large
        );
        if (configuration_.imageProperties.preferredSymbolConfiguration) {
            symbol = symbol.applying(*configuration_.imageProperties.preferredSymbolConfiguration);
        }
        image = image->applyingSymbolConfiguration(symbol);
    }
    imageView_->setImage(image);
    imageView_->setTintColor(
        configuration_.isEmphasized ? Color::white()
                                    : configuration_.imageProperties.tintColor.value_or(Color::tintColor())
    );
    imageView_->layer()->setCornerRadius(configuration_.imageProperties.cornerRadius);
    imageView_->setClipsToBounds(configuration_.imageProperties.cornerRadius > 0);
    imageView_->setHidden(!image);
    // It takes them itself, and has to hear of their changes, as when its list comes in from a side.
    setPreservesSuperviewLayoutMargins(configuration_.axesPreservingSuperviewLayoutMargins != Axis::Neither);
    setNeedsLayout();
}

void ListContentView::tintColorDidChange() {
    View::tintColorDidChange();
    applyConfiguration();
}

EdgeInsets ListContentView::effectiveMargins() const {
    // The configuration's margins, at least the superview's on the preserved axes.
    // Directional margins resolve according to the effective layout direction.
    const auto &own = configuration_.directionalLayoutMargins;
    const bool reverse = effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    EdgeInsets margins{
        own.top, reverse ? own.trailing : own.leading, own.bottom, reverse ? own.leading : own.trailing
    };
    const auto parent = superview();
    if (!parent) {
        return margins;
    }
    const auto inherited = parent->layoutMargins();
    const auto frame = ViewAnimationState::finalBounds(*this).size;
    const auto position = ViewAnimationState::finalCenter(*this);
    const double x = position.x - frame.width / 2;
    const double y = position.y - frame.height / 2;
    const auto container = ViewAnimationState::finalBounds(*parent).size;
    if (contains(configuration_.axesPreservingSuperviewLayoutMargins, Axis::Horizontal)) {
        margins.left = std::max(margins.left, inherited.left - x);
        margins.right = std::max(margins.right, inherited.right - (container.width - x - frame.width));
    }
    if (contains(configuration_.axesPreservingSuperviewLayoutMargins, Axis::Vertical)) {
        margins.top = std::max(margins.top, inherited.top - y);
        margins.bottom = std::max(margins.bottom, inherited.bottom - (container.height - y - frame.height));
    }
    return margins;
}

ListContentView::Layout
ListContentView::computeLayout(double width, double proposedHeight, bool place) const {
    Layout layout;
    if (!textLabel_) {
        return layout;
    }
    // The content is laid out from its leading edge and mirrored when the layout runs right to left.
    const bool reverse = effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    auto margins = effectiveMargins();
    if (reverse) {
        std::swap(margins.left, margins.right);
    }
    const double scale = traitCollection().displayScale > 0 ? traitCollection().displayScale : 1;
    const auto pixel = [scale](double value) { return std::round(value * scale) / scale; };
    const double available = std::max(0.0, width - margins.left - margins.right);
    const auto &properties = configuration_.imageProperties;
    lightmorph::Size imageSize;
    lightmorph::Size slot;
    const auto &image = imageView_->image();
    if (image) {
        imageSize = image->size();
        const auto limit = properties.maximumSize;
        double factor = 1;
        if (limit.width > 0 && imageSize.width > limit.width) {
            factor = std::min(factor, limit.width / imageSize.width);
        }
        if (limit.height > 0 && imageSize.height > limit.height) {
            factor = std::min(factor, limit.height / imageSize.height);
        }
        imageSize = {imageSize.width * factor, imageSize.height * factor};
        double reserved = properties.reservedLayoutSize.width;
        if (reserved <= 0 && image->isSymbolImage()) {
            reserved = pixel(configuration_.standardImageWidth() / 17 * textLabel_->font().pointSize());
        }
        // A larger image reaches out of its room on both sides.
        slot = {
            reserved > 0 ? reserved : imageSize.width,
            std::max(imageSize.height, properties.reservedLayoutSize.height)
        };
    }
    const double textAvailable =
        std::max(0.0, image ? available - slot.width - configuration_.imageToTextPadding : available);
    const bool hasText = !textLabel_->isHidden();
    const bool hasSecondary = !secondaryTextLabel_->isHidden();
    lightmorph::Size text = hasText ? textLabel_->sizeThatFits({textAvailable, 0}) : lightmorph::Size{};
    text.width = std::min(text.width, textAvailable);
    if (hasText && configuration_.textProperties.alignment != TextAlignment::Natural) {
        text.width = textAvailable;
    }
    const auto singleLine = [](const Label &label, double height) {
        return height <= label.font().lineHeight() + std::max(0.0, label.font().leading()) + 0.5;
    };
    lightmorph::Size secondary;
    bool sideBySide = false;
    const bool column = configuration_.textColumnWidth && hasSecondary;
    if (column) {
        text.width = std::min(*configuration_.textColumnWidth, textAvailable);
        const double remaining =
            std::max(0.0, textAvailable - text.width - configuration_.textToSecondaryTextHorizontalPadding);
        secondary = secondaryTextLabel_->sizeThatFits({remaining, 0});
        secondary.width = std::min(secondary.width, remaining);
        sideBySide = true;
    } else if (
        hasSecondary && configuration_.prefersSideBySideTextAndSecondaryText && hasText &&
        singleLine(*textLabel_, text.height)
    ) {
        const double remaining =
            textAvailable - text.width - configuration_.textToSecondaryTextHorizontalPadding;
        if (remaining >= 0) {
            secondary = secondaryTextLabel_->sizeThatFits({remaining, 0});
            sideBySide = secondary.width <= remaining && singleLine(*secondaryTextLabel_, secondary.height);
        }
    }
    if (sideBySide) {
        layout.block = {
            text.width + configuration_.textToSecondaryTextHorizontalPadding + secondary.width,
            std::max(text.height, secondary.height)
        };
    } else {
        if (hasSecondary) {
            secondary = secondaryTextLabel_->sizeThatFits({textAvailable, 0});
            secondary.width = std::min(secondary.width, textAvailable);
            if (configuration_.secondaryTextProperties.alignment != TextAlignment::Natural) {
                secondary.width = textAvailable;
            }
        }
        const double padding =
            hasText && hasSecondary ? configuration_.textToSecondaryTextVerticalPadding : 0;
        layout.block = {std::max(text.width, secondary.width), text.height + padding + secondary.height};
    }
    const double vertical = margins.top + margins.bottom;
    // Symbols do not make a row higher.
    layout.height = std::max(
        vertical + layout.block.height, slot.height + (image && image->isSymbolImage() ? 0 : vertical)
    );
    if (configuration_.enforcesMinimumHeight()) {
        layout.height = std::max(layout.height, configuration_.minimumHeight(traitCollection()));
    }
    if (!place) {
        return layout;
    }
    const double height = proposedHeight;
    if (image) {
        layout.image = {
            pixel(margins.left + (slot.width - imageSize.width) / 2),
            pixel((height - imageSize.height) / 2),
            imageSize.width,
            imageSize.height
        };
    }
    const double textX = margins.left + (image ? slot.width + configuration_.imageToTextPadding : 0);
    const double blockY = margins.top + pixel((height - vertical - layout.block.height) / 2);
    if (sideBySide) {
        // The first baselines line up: the label whose baseline sits higher moves down.
        const double textBaseline = textLabel_->font().ascender();
        const double secondaryBaseline = secondaryTextLabel_->font().ascender();
        layout.text = {
            textX, pixel(blockY + std::max(0.0, secondaryBaseline - textBaseline)), text.width, text.height
        };
        layout.secondaryText = {
            column ? textX + text.width + configuration_.textToSecondaryTextHorizontalPadding
                   : width - margins.right - secondary.width,
            pixel(blockY + std::max(0.0, textBaseline - secondaryBaseline)),
            secondary.width,
            secondary.height
        };
    } else {
        layout.text = {textX, blockY, text.width, text.height};
        const double padding =
            hasText && hasSecondary ? configuration_.textToSecondaryTextVerticalPadding : 0;
        layout.secondaryText = {textX, blockY + text.height + padding, secondary.width, secondary.height};
    }
    if (reverse) {
        for (auto *frame : {&layout.image, &layout.text, &layout.secondaryText}) {
            frame->origin.x = width - frame->origin.x - frame->size.width;
        }
    }
    return layout;
}

lightmorph::Size ListContentView::sizeThatFits(lightmorph::Size size) const {
    const double width = std::isfinite(size.width) && size.width > 0 ? size.width : bounds().size.width;
    return {width, computeLayout(width, 0, false).height};
}

lightmorph::Rect ListContentView::textLayoutFrame() const {
    if (!textLabel_) {
        return {};
    }
    const auto size = ViewAnimationState::finalBounds(*textLabel_).size;
    const auto position = ViewAnimationState::finalCenter(*textLabel_);
    return {position.x - size.width / 2, position.y - size.height / 2, size.width, size.height};
}

void ListContentView::layoutSubviews() {
    View::layoutSubviews();
    const auto size = ViewAnimationState::finalBounds(*this).size;
    const auto layout = computeLayout(size.width, size.height, true);
    if (!textLabel_) {
        return;
    }
    if (configuration_.textColumnWidth) {
        const bool reverse =
            effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
        textLabel_->setTextAlignment(reverse ? TextAlignment::Left : TextAlignment::Right);
    }
    imageView_->setFrame(layout.image);
    textLabel_->setFrame(layout.text);
    secondaryTextLabel_->setFrame(layout.secondaryText);
}
} // namespace morphglass
