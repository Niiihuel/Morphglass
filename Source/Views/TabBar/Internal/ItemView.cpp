//
//  Created by ktiays on 2026/9/20.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Source/Views/TabBar/Internal/ItemView.h"
#include "Source/Views/TabBar/Internal/MaterialUtilities.h"
#include "Morphglass/Views/TabBar/TabBar.h"
#include "Morphglass/Text/StringLayout/StringLayout.h"
#include <algorithm>

namespace morphglass::detail::tabBar {
ItemView::ItemView(const TabBarItem &item)
    : normalTemplate_(std::make_shared<lightmorph::Layer>()),
      selectedTemplate_(std::make_shared<lightmorph::Layer>()) {
    layer()->setName("TabBarItemView");
    normalTemplate_->setName("TabBarItemNormalTemplate");
    normalTemplate_->setContent(item.content);
    if (!item.content) {
        title_ = item.title;
        hasSelectedContent_ = bool(item.selectedContent);
    }
    selectedTemplate_->setName("TabBarItemSelectedTemplate");
    selectedTemplate_->setContent(item.selectedContent ? item.selectedContent : item.content);
    minimizedTemplate_->setName("TabBarItemMinimizedTemplate");
    minimizedTemplate_->setContent(item.minimizedContent);
    stateDidChange();
}

ItemView::~ItemView() {
    normalTemplate_->removeFromSuperlayer();
    selectedTemplate_->removeFromSuperlayer();
    minimizedTemplate_->removeFromSuperlayer();
}

void ItemView::layoutSubviews() {
    // Templates use content-row coordinates while the control retains its own backing layer.
    auto size = bounds().size;
    if (traitCollection().userInterfaceIdiom == UserInterfaceIdiom::Phone) {
        // TabBarItem supplies a 94 x 54 template. Native buttons change their hit/selection
        // bounds with the item count while retaining the symbol and title dimensions.
        size = {94, 54};
    }
    const double scale = traitCollection().displayScale;
    if (!title_.empty() && size.width > 0 && size.height > 0 &&
        (size != titleSize_ || scale != titleScale_)) {
        titleSize_ = size;
        titleScale_ = scale;
        TextAttributes attributes;
        attributes.font = Font::systemFont(13, FontWeight::Medium);
        ParagraphStyle paragraph;
        paragraph.alignment = TextAlignment::Center;
        paragraph.lineBreakMode = LineBreakMode::TruncatingTail;
        attributes.paragraphStyle = paragraph;
        const auto layout = StringLayout::create(
            AttributedString(title_), traitCollection(), {{size.width, size.height}, 1}, attributes
        );
        const auto image =
            layout ? layout->image(size, scale, {0, (size.height - layout->size().height) / 2}) : nullptr;
        normalTemplate_->setContent(image ? image->makeContent() : nullptr);
        if (!hasSelectedContent_) {
            selectedTemplate_->setContent(image ? image->makeContent() : nullptr);
        }
    }
    const auto position = center();
    lightmorph::Rect rect{position.x - size.width / 2, position.y - size.height / 2, size.width, size.height};
    if (remains_) {
        const bool hasImage = minimizedTemplate_->content() != nullptr;
        // The middle of the image is above the title, 20 points below the top of 54.
        const double image = hasImage ? 7 * scale_ : 0;
        const lightmorph::Point middle{
            std::lerp(position.x, middle_.x, minimization_),
            std::lerp(position.y - image, middle_.y, minimization_)
        };
        if (hasImage) {
            setGeometry(minimizedTemplate_, {middle.x - 47, middle.y - 27, 94, 54});
        } else {
            rect.origin = {middle.x - size.width / 2, middle.y - size.height / 2};
        }
    }
    setGeometry(normalTemplate_, rect);
    setGeometry(selectedTemplate_, rect);
}

// The template size depends on the idiom (layoutSubviews).
void ItemView::traitCollectionDidChange(const TraitCollection &previous) {
    Control::traitCollectionDidChange(previous);
    if (previous.userInterfaceIdiom != traitCollection().userInterfaceIdiom ||
        previous.displayScale != traitCollection().displayScale) {
        setNeedsLayout();
    }
}

void ItemView::stateDidChange() {
    const double enabled = (isEnabled() ? 1 : 0.35) * presence_;
    const double minimized = std::clamp(minimization_, 0.0, 1.0);
    const bool hasImage = minimizedTemplate_->content() != nullptr;
    // Without an image the title is what remains.
    const double row = remains_ && !hasImage ? 1 : 1 - minimized;
    normalTemplate_->setOpacity(enabled * row);
    selectedTemplate_->setOpacity(enabled * row);
    minimizedTemplate_->setOpacity(remains_ && minimized > 0 ? enabled : 0);
}

void ItemView::setMinimization(double progress, lightmorph::Point middle, double scale, bool remains) {
    minimization_ = progress;
    middle_ = middle;
    scale_ = scale;
    remains_ = remains;
    stateDidChange();
    updateScale();
}

void ItemView::setLift(double lift) {
    lift_ = std::clamp(lift, 0.0, 1.0);
    updateScale();
}

void ItemView::updateScale() {
    const double lifted = scale_ * (1 + 0.16 * lift_);
    normalTemplate_->setTransform(lightmorph::Transform3D::scale(scale_, scale_));
    selectedTemplate_->setTransform(lightmorph::Transform3D::scale(lifted, lifted));
}
} // namespace morphglass::detail::tabBar
