//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Views/GroupBox/GroupBox.h"
#include "Source/Animation/ViewAnimation/Internal/ViewAnimationState.h"
#include "Morphglass/Views/Label/Label.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace morphglass {
namespace {
// No limit to the height that content may ask for.
constexpr double unlimited = 1e9;
// Measured from SwiftUI in iOS 27.
constexpr double padding = 16;
constexpr double spacing = 10.5;
constexpr double cornerRadius = 8;
} // namespace

std::shared_ptr<GroupBox> GroupBox::create(std::string title, std::shared_ptr<View> content) {
    if (!content) {
        throw std::invalid_argument("A group box needs content");
    }
    auto box = std::make_shared<GroupBox>();
    box->install(std::move(content));
    box->setTitle(std::move(title));
    return box;
}

void GroupBox::install(std::shared_ptr<View> content) {
    setBackgroundColor(Color::secondarySystemBackground());
    layer()->setCornerRadius(cornerRadius);
    layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
    label_ = std::make_shared<Label>();
    label_->setFont(Font::systemFont(17, FontWeight::Semibold));
    label_->setNumberOfLines(0);
    addSubview(label_);
    content_ = std::move(content);
    addSubview(content_);
}

void GroupBox::setTitle(std::string title) {
    title_ = std::move(title);
    label_->setText(title_);
    label_->setHidden(title_.empty());
    invalidateIntrinsicContentSize();
    setNeedsLayout();
}

double GroupBox::titleHeight(double width) const {
    return title_.empty() ? 0 : label_->sizeThatFits({width, unlimited}).height + spacing;
}

lightmorph::Size GroupBox::sizeThatFits(lightmorph::Size size) const {
    const double width = size.width > 0 ? size.width : 320;
    const double inner = std::max(0.0, width - padding * 2);
    const auto content = content_->sizeThatFits({inner, unlimited});
    const double title = title_.empty() ? 0 : label_->sizeThatFits({inner, unlimited}).width;
    return {
        std::min(width, std::max(title, content.width) + padding * 2),
        titleHeight(inner) + content.height + padding * 2
    };
}

void GroupBox::layoutSubviews() {
    View::layoutSubviews();
    // The view lays itself out during its own animations, so it goes by where they end.
    const auto size = detail::ViewAnimationState::finalBounds(*this).size;
    const double inner = std::max(0.0, size.width - padding * 2);
    const double title = titleHeight(inner);
    label_->setFrame({padding, padding, inner, std::max(0.0, title - spacing)});
    content_->setFrame({padding, padding + title, inner, std::max(0.0, size.height - padding * 2 - title)});
}

void GroupBox::subviewIntrinsicContentSizeDidChange(View &) {
    invalidateIntrinsicContentSize();
    setNeedsLayout();
}
} // namespace morphglass
