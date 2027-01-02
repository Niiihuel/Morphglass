//
//  Created by ktiays on 2026/9/25.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Morphglass/Views/CollectionViewListCell/CollectionViewListCell.h"
#include "Source/Animation/ViewAnimation/Internal/ViewAnimationState.h"
#include "Source/Application/Internal/TelevisionMeasures.h"
#include "Source/Views/CollectionViewList/Internal/ListLayoutSection.h"
#include "Source/Views/CollectionViewListCell/Internal/AccessoryView.h"
#include "Morphglass/Views/ListContent/ListContentView.h"
#include <algorithm>
#include <cmath>

namespace morphglass {
namespace {
using Appearance = CollectionLayoutListAppearance;
using detail::ViewAnimationState;

// Spacing between neighboring list accessories.
constexpr double accessorySpacing = 8;
constexpr double leadingAccessorySpacing = 16;

bool isSidebar(Appearance appearance) {
    return appearance == Appearance::Sidebar || appearance == Appearance::SidebarPlain;
}
} // namespace

ListContentConfiguration CollectionViewListCell::defaultContentConfiguration() const {
    // The cell style of the list, or the header and footer styles of its appearance.
    const auto appearance = list_ ? list_->appearance : Appearance::Plain;
    const bool grouped = appearance == Appearance::Grouped || appearance == Appearance::InsetGrouped;
    if (list_ && list_->styledAsHeader) {
        auto header = appearance == Appearance::Sidebar ? ListContentConfiguration::sidebarHeader()
                      : grouped                         ? ListContentConfiguration::groupedHeader()
                                                        : ListContentConfiguration::plainHeader();
        if (list_->isTable) {
            header.directionalLayoutMargins.top = grouped ? 11.5 : 4;
            header.directionalLayoutMargins.bottom = grouped ? 6 : 11.0 / 3;
        }
        return header;
    }
    if (list_ && list_->styledAsFooter) {
        auto footer =
            grouped ? ListContentConfiguration::groupedFooter() : ListContentConfiguration::plainFooter();
        if (list_->isTable && !grouped) {
            footer.directionalLayoutMargins.top = 6;
        }
        return footer;
    }
    return isSidebar(appearance) ? ListContentConfiguration::sidebarCell() : ListContentConfiguration::cell();
}

BackgroundConfiguration CollectionViewListCell::defaultBackgroundConfiguration() const {
    const auto appearance = list_ ? list_->appearance : Appearance::Plain;
    const bool headerOrFooter = list_ && (list_->styledAsHeader || list_->styledAsFooter);
    const auto idiom = traitCollection().userInterfaceIdiom;
    // The material of a sidebar shows through its rows.
    const bool wide = idiom == UserInterfaceIdiom::Pad || idiom == UserInterfaceIdiom::Mac;
    if (appearance == Appearance::SidebarPlain && wide && !headerOrFooter) {
        return BackgroundConfiguration::listSidebarCell();
    }
    switch (appearance) {
        case Appearance::Plain:
        case Appearance::SidebarPlain:
            return headerOrFooter ? BackgroundConfiguration::listPlainHeaderFooter()
                                  : BackgroundConfiguration::listPlainCell();
        case Appearance::Grouped:
        case Appearance::InsetGrouped:
            return headerOrFooter ? BackgroundConfiguration::listGroupedHeaderFooter()
                                  : BackgroundConfiguration::listGroupedCell();
        case Appearance::Sidebar: {
            if (headerOrFooter) {
                return BackgroundConfiguration::listSidebarHeader();
            }
            auto background = BackgroundConfiguration::listSidebarCell();
            // On a tablet it fills the row. With a mouse, the one that is pressed is beside the one that is
            // selected for longer, and they would look like one.
            if (idiom == UserInterfaceIdiom::Mac) {
                background.backgroundInsets.top = background.backgroundInsets.bottom = 2;
            }
            return background;
        }
    }
    return BackgroundConfiguration::listPlainCell();
}

std::optional<BackgroundConfiguration> CollectionViewListCell::automaticBackgroundConfiguration() const {
    return defaultBackgroundConfiguration();
}

void CollectionViewListCell::setAccessories(std::vector<CellAccessory> accessories) {
    accessories_ = std::move(accessories);
    rebuildAccessories();
}

void CollectionViewListCell::setExpanded(bool expanded) {
    if (std::exchange(expanded_, expanded) != expanded) {
        for (const auto &slot : slots_) {
            slot.view->setExpanded(expanded);
        }
        setNeedsUpdateConfiguration();
    }
}

CellConfigurationState CollectionViewListCell::configurationState() const {
    auto state = CollectionViewCell::configurationState();
    state.isExpanded = expanded_;
    state.isInSidebar = list_ && isSidebar(list_->appearance);
    return state;
}

void CollectionViewListCell::setIndentationLevel(size_t level) {
    indentationLevel_ = level;
    setNeedsLayout();
}

void CollectionViewListCell::setIndentationWidth(double width) {
    setsIndentationWidth_ = true;
    indentationWidth_ = width;
    setNeedsLayout();
}

void CollectionViewListCell::rebuildAccessories() {
    auto before = std::exchange(slots_, {});
    for (const auto &accessory : accessories_) {
        // A view that was there stays in the window: a slider may be in use while its row changes its text.
        const auto known = std::ranges::find_if(before, [&](const AccessorySlot &slot) {
            return accessory.view && slot.view->accessory().view == accessory.view;
        });
        std::shared_ptr<detail::list::AccessoryView> view;
        if (known != before.end()) {
            view = known->view;
            before.erase(known);
            view->setAccessory(accessory);
        } else {
            view = std::make_shared<detail::list::AccessoryView>(accessory);
            addSubview(view);
            view->configure();
        }
        view->setExpanded(expanded_);
        const bool displayed = accessory.isDisplayed(editing_);
        view->setAlpha(displayed ? 1 : 0);
        slots_.push_back({view, false, displayed});
    }
    for (const auto &slot : before) {
        slot.view->removeFromSuperview();
    }
    placeAccessories();
}

void CollectionViewListCell::placeAccessories() {
    // The Mac has the arrow of an outline before its content, but for the header of a section.
    const bool before =
        traitCollection().userInterfaceIdiom == UserInterfaceIdiom::Mac && !(list_ && list_->styledAsHeader);
    for (auto &slot : slots_) {
        const auto &accessory = slot.view->accessory();
        slot.leading = accessory.placement == CellAccessoryPlacement::Leading ||
                       (before && accessory.kind() == CellAccessory::Kind::OutlineDisclosure);
    }
    setNeedsLayout();
}

void CollectionViewListCell::updateConfiguration(const CellConfigurationState &state) {
    CollectionViewCell::updateConfiguration(state);
    if (state.isEditing != editing_) {
        editing_ = state.isEditing;
        for (auto &slot : slots_) {
            slot.displayed = slot.view->accessory().isDisplayed(editing_);
            slot.view->setAlpha(slot.displayed ? 1 : 0);
        }
        setNeedsLayout();
        // The separators start at the text, which the controls push, and it may need more lines.
        subviewIntrinsicContentSizeDidChange(*this);
    }
    for (const auto &slot : slots_) {
        slot.view->setSelected(state.isSelected);
        slot.view->setEmphasized(state.isSelectedInTabletSidebar());
    }
}

void CollectionViewListCell::applyLayoutAttributes(const CollectionViewLayoutAttributes &attributes) {
    CollectionViewCell::applyLayoutAttributes(attributes);
    list_ = attributes.listAttributes();
    placeAccessories();
    if (list_) {
        applyListLayoutMargins();
        // Sidebars indent by 20 points per level; other lists indent by 10.
        if (!setsIndentationWidth_) {
            indentationWidth_ = list_->appearance == Appearance::Sidebar ? 20 : 10;
        }
    }
    setNeedsUpdateConfiguration();
    setNeedsLayout();
}

std::optional<FocusEffect> CollectionViewListCell::focusEffect() const {
    if (!detail::isTelevision(traitCollection())) {
        return CollectionViewCell::focusEffect();
    }
    const auto size = bounds().size;
    return FocusEffect{
        {0, 0, size.width, size.height}, detail::television::rowCornerRadius, nullptr, FocusStyle::Row
    };
}

bool CollectionViewListCell::reversesLayout() const {
    return effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
}

void CollectionViewListCell::applyListLayoutMargins() {
    // The list's margins are directional: leading is the right edge of a right-to-left cell.
    const auto &margins = list_->layoutMargins;
    const bool reverse = reversesLayout();
    setLayoutMargins(
        {margins.top,
         reverse ? margins.trailing : margins.leading,
         margins.bottom,
         reverse ? margins.leading : margins.trailing}
    );
}

void CollectionViewListCell::traitCollectionDidChange(const TraitCollection &previous) {
    CollectionViewCell::traitCollectionDidChange(previous);
    if (list_ && previous.layoutDirection != traitCollection().layoutDirection) {
        applyListLayoutMargins();
    }
    if (previous.userInterfaceIdiom != traitCollection().userInterfaceIdiom) {
        placeAccessories();
    }
}

double CollectionViewListCell::slotWidth(const AccessorySlot &slot) const {
    return slot.view->slotWidth(list_ && isSidebar(list_->appearance), list_ && list_->isTable);
}

std::pair<double, double> CollectionViewListCell::accessoryMargins() const {
    const auto margins = layoutMargins();
    const double least = list_ && list_->isTable ? detail::list::tableMargin : 0;
    const double left = std::max(margins.left, least);
    const double right = std::max(margins.right, least);
    return reversesLayout() ? std::pair{right, left} : std::pair{left, right};
}

std::pair<double, double> CollectionViewListCell::accessoryWidths() const {
    double leading = 0;
    double trailing = 0;
    size_t leadingCount = 0;
    size_t trailingCount = 0;
    for (const auto &slot : slots_) {
        if (!slot.displayed) {
            continue;
        }
        const double width = slotWidth(slot);
        (slot.leading ? leading : trailing) += width;
        ++(slot.leading ? leadingCount : trailingCount);
    }
    const auto [leadingMargin, trailingMargin] = accessoryMargins();
    // The content ends where the first accessory's slot begins.
    if (leadingCount) {
        leading += leadingMargin + leadingAccessorySpacing * (leadingCount - 1);
    }
    if (trailingCount) {
        trailing += trailingMargin + accessorySpacing * (trailingCount - 1);
    }
    return {leading, trailing};
}

lightmorph::Size CollectionViewListCell::sizeThatFits(lightmorph::Size size) const {
    const double width = std::isfinite(size.width) && size.width > 0 ? size.width : bounds().size.width;
    const auto [leading, trailing] = accessoryWidths();
    const double indentation = indentationLevel_ * indentationWidth_;
    const double contentWidth = std::max(0.0, width - leading - trailing - indentation);
    double height = 0;
    if (const auto &content = contentViewIfLoaded()) {
        height = content->sizeThatFits({contentWidth, std::numeric_limits<double>::infinity()}).height;
        if (list_ && list_->isTable && !list_->styledAsHeader && !list_->styledAsFooter &&
            traitCollection().userInterfaceIdiom != UserInterfaceIdiom::Mac) {
            // A table's row has its separator below the content.
            height += 1;
        }
    }
    for (const auto &slot : slots_) {
        if (slot.displayed) {
            height = std::max(height, slot.view->sizeThatFits({0, 0}).height);
        }
    }
    return {width, height};
}

bool CollectionViewListCell::reorderControlContains(lightmorph::Point point) const {
    constexpr double margin = 10;
    return point.y >= 0 && point.y < bounds().size.height &&
           std::ranges::any_of(
               slots_,
               [&](const AccessorySlot &slot) {
                   const double reach = slot.view->bounds().size.width / 2 + margin;
                   return slot.displayed && slot.view->accessory().kind() == CellAccessory::Kind::Reorder &&
                          std::abs(point.x - slot.view->center().x) <= reach;
               }
           );
}

lightmorph::Rect CollectionViewListCell::separatorLayoutFrame() const {
    // Separator spans from the content's primary text leading edge to the trailing margin.
    const auto size = ViewAnimationState::finalBounds(*this).size;
    const double scale = traitCollection().displayScale > 0 ? traitCollection().displayScale : 1;
    const double hairline = 1 / scale;
    const bool reverse = reversesLayout();
    double left = layoutMargins().left;
    double right = layoutMargins().right;
    if (const auto content = std::dynamic_pointer_cast<ListContentView>(contentViewIfLoaded())) {
        const auto text = content->textLayoutFrame();
        const auto origin = ViewAnimationState::finalCenter(*content);
        const double textLeft =
            origin.x - ViewAnimationState::finalBounds(*content).size.width / 2 + text.origin.x;
        double leading = reverse ? size.width - textLeft - text.size.width : textLeft;
        if (list_ && list_->isTable) {
            // A table's separators stay where they are while its rows make room for the editing controls.
            leading = std::max(leading - accessoryWidths().first, detail::list::tableMargin);
        }
        (reverse ? right : left) = leading;
    } else {
        (reverse ? right : left) += indentationLevel_ * indentationWidth_;
    }
    return {left, size.height - hairline, std::max(0.0, size.width - left - right), hairline};
}

void CollectionViewListCell::layoutSubviews() {
    CollectionViewCell::layoutSubviews();
    const auto size = ViewAnimationState::finalBounds(*this).size;
    const auto [leading, trailing] = accessoryWidths();
    const double indentation = indentationLevel_ * indentationWidth_;
    const double scale = traitCollection().displayScale > 0 ? traitCollection().displayScale : 1;
    const auto pixel = [scale](double value) { return std::round(value * scale) / scale; };
    // Frames are laid out from the leading edge and mirrored in a right-to-left cell.
    const bool reverse = reversesLayout();
    const auto mirrored = [&](lightmorph::Rect frame) {
        if (reverse) {
            frame.origin.x = size.width - frame.origin.x - frame.size.width;
        }
        return frame;
    };
    if (const auto &content = contentViewIfLoaded()) {
        content->setFrame(mirrored(
            {leading + indentation,
             0,
             std::max(0.0, size.width - leading - trailing - indentation),
             size.height}
        ));
    }
    // Accessories are centered in their slots, walking inward from the margins.
    auto [leadingEdge, trailingMargin] = accessoryMargins();
    double trailingEdge = size.width - trailingMargin;
    for (auto slot = slots_.rbegin(); slot != slots_.rend(); ++slot) {
        if (slot->leading) {
            continue;
        }
        const double width = slotWidth(*slot);
        const auto fitting = slot->view->sizeThatFits({0, 0});
        if (!slot->displayed) {
            slot->view->setFrame(mirrored(
                {size.width, pixel((size.height - fitting.height) / 2), fitting.width, fitting.height}
            ));
            continue;
        }
        trailingEdge -= width;
        slot->view->setFrame(mirrored(
            {pixel(trailingEdge + (width - fitting.width) / 2),
             pixel((size.height - fitting.height) / 2),
             fitting.width,
             fitting.height}
        ));
        trailingEdge -= accessorySpacing;
    }
    for (const auto &slot : slots_) {
        if (!slot.leading) {
            continue;
        }
        const double width = slotWidth(slot);
        const auto fitting = slot.view->sizeThatFits({0, 0});
        if (!slot.displayed) {
            slot.view->setFrame(mirrored(
                {-fitting.width, pixel((size.height - fitting.height) / 2), fitting.width, fitting.height}
            ));
            continue;
        }
        // The arrow of an outline goes with the content.
        const double inset =
            slot.view->accessory().kind() == CellAccessory::Kind::OutlineDisclosure ? indentation : 0;
        slot.view->setFrame(mirrored(
            {pixel(leadingEdge + inset + (width - fitting.width) / 2),
             pixel((size.height - fitting.height) / 2),
             fitting.width,
             fitting.height}
        ));
        leadingEdge += width + leadingAccessorySpacing;
    }
}

std::shared_ptr<CollectionViewLayoutAttributes>
CollectionViewListCell::preferredLayoutAttributesFittingAttributes(
    const std::shared_ptr<CollectionViewLayoutAttributes> &attributes
) {
    // The list lays out the separators from the insets the cell prefers: from its edges to its text and to
    // its trailing margin. The text's position does not depend on the row's height.
    auto preferred = CollectionViewCell::preferredLayoutAttributesFittingAttributes(attributes);
    if (!list_ || !preferred) {
        return preferred;
    }
    layoutIfNeeded();
    const auto guide = separatorLayoutFrame();
    const double left = guide.origin.x;
    const double right =
        std::max(0.0, ViewAnimationState::finalBounds(*this).size.width - guide.origin.x - guide.size.width);
    const DirectionalEdgeInsets insets = reversesLayout() ? DirectionalEdgeInsets{0, right, 0, left}
                                                          : DirectionalEdgeInsets{0, left, 0, right};
    const auto &current = preferred->listAttributes();
    if (current && current->preferredSeparatorInsets == insets) {
        return preferred;
    }
    if (preferred == attributes) {
        preferred = attributes->copy();
    }
    auto list =
        current ? std::make_shared<ListLayoutAttributes>(*current) : std::make_shared<ListLayoutAttributes>();
    list->preferredSeparatorInsets = insets;
    preferred->setListAttributes(std::move(list));
    return preferred;
}

AccessibilityTraits CollectionViewListCell::defaultAccessibilityTraits() const {
    const auto traits = CollectionViewCell::defaultAccessibilityTraits();
    const bool checked = std::ranges::any_of(accessories(), [](const CellAccessory &accessory) {
        return accessory.kind() == CellAccessory::Kind::Checkmark;
    });
    return checked ? traits | AccessibilityTraits::Selected : traits;
}
} // namespace morphglass
