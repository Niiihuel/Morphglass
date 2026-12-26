//
//  Created by ktiays on 2026/9/20.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Source/Views/TabBar/Internal/ItemView.h"
#include "Source/Views/TabBar/Internal/MaterialUtilities.h"
#include "UiUi/Views/TabBar/TabBar.h"
#include "UiUi/Text/StringLayout/StringLayout.h"
#include <algorithm>

namespace uiui::detail::tabBar {
ItemView::ItemView(const TabBarItem &item)
    : normalTemplate_(std::make_shared<ipr::Layer>()), selectedTemplate_(std::make_shared<ipr::Layer>()) {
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
    ipr::Rect rect{position.x - size.width / 2, position.y - size.height / 2, size.width, size.height};
    setGeometry(normalTemplate_, rect);
    if (isSelected()) {
        // The middle of the image, above the title.
        const double image = minimizedTemplate_->content() ? 20 : size.height / 2;
        rect.origin.x = std::lerp(rect.origin.x, (platter_.width - size.width) / 2, minimization_);
        rect.origin.y = std::lerp(rect.origin.y, platter_.height / 2 - image, minimization_);
        setGeometry(minimizedTemplate_, {rect.origin.x, rect.origin.y + image - 27, 94, 54});
    }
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
    // The others are gone by the time the platter reaches half its way.
    const double others = std::clamp(1 - 2 * minimization_, 0.0, 1.0);
    const bool hasImage = minimizedTemplate_->content() != nullptr;
    const double minimized = isSelected() && hasImage ? std::clamp(minimization_, 0.0, 1.0) : 0;
    normalTemplate_->setOpacity(enabled * others);
    selectedTemplate_->setOpacity(enabled * (isSelected() ? 1 - minimized : others));
    minimizedTemplate_->setOpacity(minimized);
}

void ItemView::setMinimization(double progress, ipr::Size platter) {
    minimization_ = progress;
    platter_ = platter;
    stateDidChange();
}

void ItemView::setLift(double lift) {
    const double scale = 1 + 0.16 * std::clamp(lift, 0.0, 1.0);
    selectedTemplate_->setTransform(ipr::Transform3D::scale(scale, scale));
}
} // namespace uiui::detail::tabBar
