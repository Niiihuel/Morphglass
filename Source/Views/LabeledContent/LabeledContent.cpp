//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Views/LabeledContent/LabeledContent.h"
#include "Source/Animation/ViewAnimation/Internal/ViewAnimationState.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/Switch/Switch.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace morphglass {
namespace {
constexpr double unlimited = 1e9;
constexpr double spacing = 8;
// As between the image and the text of a cell.
constexpr double iconSpacing = 16;
constexpr double lineSpacing = 2;
constexpr double switchOverhang = 2;
} // namespace

std::shared_ptr<LabeledContent> LabeledContent::create(std::string title, std::shared_ptr<View> content) {
    if (!content) {
        throw std::invalid_argument("A label names some content");
    }
    auto view = std::make_shared<LabeledContent>();
    view->install(std::move(title), std::move(content));
    return view;
}

std::shared_ptr<LabeledContent> LabeledContent::create(std::string title, std::string value) {
    auto label = std::make_shared<Label>();
    label->setText(std::move(value));
    label->setFont(Font::preferredFont(FontTextStyle::Body));
    label->setAdjustsFontForContentSizeCategory(true);
    label->setTextColor(Color::secondaryLabel());
    label->setNumberOfLines(0);
    return create(std::move(title), std::shared_ptr<View>(label));
}

void LabeledContent::install(std::string title, std::shared_ptr<View> content) {
    title_ = std::make_shared<Label>();
    title_->setText(std::move(title));
    title_->setFont(Font::preferredFont(FontTextStyle::Body));
    title_->setAdjustsFontForContentSizeCategory(true);
    title_->setNumberOfLines(0);
    addSubview(title_);
    subtitle_ = std::make_shared<Label>();
    subtitle_->setFont(Font::preferredFont(FontTextStyle::Subheadline));
    subtitle_->setAdjustsFontForContentSizeCategory(true);
    subtitle_->setTextColor(Color::secondaryLabel());
    subtitle_->setNumberOfLines(0);
    subtitle_->setHidden(true);
    addSubview(subtitle_);
    content_ = std::move(content);
    addSubview(content_);
}

void LabeledContent::setSubtitle(std::string subtitle) {
    subtitleText_ = std::move(subtitle);
    subtitle_->setText(subtitleText_);
    subtitle_->setHidden(subtitleText_.empty());
    invalidateIntrinsicContentSize();
    setNeedsLayout();
}

void LabeledContent::setIconView(std::shared_ptr<View> icon) {
    if (icon == icon_) {
        return;
    }
    if (icon_) {
        icon_->removeFromSuperview();
    }
    icon_ = std::move(icon);
    if (icon_) {
        addSubview(icon_);
    }
    invalidateIntrinsicContentSize();
    setNeedsLayout();
}

LabeledContent::Layout LabeledContent::layoutForSize(lightmorph::Size size) const {
    if (!icon_) {
        return layoutBesideIcon(size);
    }
    const auto icon = icon_->sizeThatFits({});
    const double indent = icon.width + iconSpacing;
    auto layout = layoutBesideIcon({size.width > 0 ? std::max(1.0, size.width - indent) : 0, size.height});
    const double height = std::max(icon.height, layout.size.height);
    for (auto *frame : {&layout.title, &layout.subtitle, &layout.content}) {
        frame->origin.x += indent;
        frame->origin.y += (height - layout.size.height) / 2;
    }
    layout.icon = {0, (height - icon.height) / 2, icon.width, icon.height};
    layout.size = {layout.size.width + indent, height};
    return layout;
}

LabeledContent::Layout LabeledContent::layoutBesideIcon(lightmorph::Size size) const {
    const double width = size.width > 0 ? size.width : unlimited;
    const auto measure = [](const View &view, double width) {
        const auto fitted = view.sizeThatFits({width, unlimited});
        return lightmorph::Size{std::min(width, std::ceil(fitted.width)), std::ceil(fitted.height)};
    };
    const auto natural = measure(*title_, unlimited);
    const auto below = subtitleText_.empty() ? lightmorph::Size{} : measure(*subtitle_, unlimited);
    const double labels = std::max(natural.width, below.width);
    const auto wanted = measure(*content_, unlimited);
    Layout layout;
    // Content that takes any width has what the label leaves.
    const bool flexible = wanted.width >= unlimited / 2;
    const double room = width - labels - spacing;
    if (flexible ? room >= width / 3 : wanted.width <= room) {
        const auto content = flexible ? measure(*content_, room) : wanted;
        const double text = natural.height + (below.height > 0 ? lineSpacing + below.height : 0);
        const double height = std::max(text, content.height);
        layout.size = {size.width > 0 ? width : labels + spacing + content.width, height};
        layout.title = {0, (height - text) / 2, natural.width, natural.height};
        layout.subtitle = {0, (height + text) / 2 - below.height, below.width, below.height};
        layout.content = {
            layout.size.width - content.width, (height - content.height) / 2, content.width, content.height
        };
        return layout;
    }
    const auto title = measure(*title_, width);
    const auto subtitle = subtitleText_.empty() ? lightmorph::Size{} : measure(*subtitle_, width);
    const auto content = measure(*content_, width);
    double y = title.height;
    layout.title = {0, 0, title.width, title.height};
    if (subtitle.height > 0) {
        layout.subtitle = {0, y + lineSpacing, subtitle.width, subtitle.height};
        y += lineSpacing + subtitle.height;
    }
    layout.content = {0, y + lineSpacing, content.width, content.height};
    layout.size = {width, y + lineSpacing + content.height};
    return layout;
}

lightmorph::Size LabeledContent::sizeThatFits(lightmorph::Size size) const {
    return layoutForSize(size).size;
}

void LabeledContent::layoutSubviews() {
    View::layoutSubviews();
    // The view lays itself out during its own animations, so it goes by where they end.
    const auto size = detail::ViewAnimationState::finalBounds(*this).size;
    auto layout = layoutForSize(size);
    if (dynamic_cast<const Switch *>(content_.get())) {
        // Its last points go past the edge, as in SwiftUI.
        layout.content.origin.x += switchOverhang;
    }
    const bool rtl = effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    const double top = std::max(0.0, (size.height - layout.size.height) / 2);
    const auto place = [&](const std::shared_ptr<View> &view, lightmorph::Rect frame) {
        frame.origin.x = rtl ? size.width - frame.origin.x - frame.size.width : frame.origin.x;
        frame.origin.y += top;
        view->setFrame(frame);
    };
    if (icon_) {
        place(icon_, layout.icon);
    }
    place(title_, layout.title);
    place(subtitle_, layout.subtitle);
    place(content_, layout.content);
}

void LabeledContent::subviewIntrinsicContentSizeDidChange(View &) {
    invalidateIntrinsicContentSize();
    setNeedsLayout();
}
} // namespace morphglass
