//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "UiUi/Views/TableView/TableViewCell.h"
#include "UiUi/Views/CollectionView/CellConfigurationState.h"

namespace uiui {
namespace {
std::shared_ptr<CollectionViewLayoutAttributes>
withHeight(std::shared_ptr<CollectionViewLayoutAttributes> attributes, std::optional<double> height) {
    if (!attributes || !height || attributes->size().height == *height) {
        return attributes;
    }
    auto fixed = attributes->copy();
    fixed->setSize({attributes->size().width, *height});
    return fixed;
}
} // namespace

ListContentConfiguration TableViewCell::defaultContentConfiguration() const {
    // The margins and heights of the list the cell is in; the style only arranges its two texts.
    auto content = CollectionViewListCell::defaultContentConfiguration();
    const auto take = [&](const ListContentConfiguration &styled) {
        content.textProperties = styled.textProperties;
        content.secondaryTextProperties = styled.secondaryTextProperties;
        content.prefersSideBySideTextAndSecondaryText = styled.prefersSideBySideTextAndSecondaryText;
    };
    switch (style_) {
        case TableViewCellStyle::Default:
            break;
        case TableViewCellStyle::Value1:
            take(ListContentConfiguration::valueCell());
            break;
        case TableViewCellStyle::Value2:
            take(ListContentConfiguration::valueCell());
            content.textProperties.font = Font::preferredFont(FontTextStyle::Footnote);
            content.textProperties.color = Color::tintColor();
            content.secondaryTextProperties.font = Font::preferredFont(FontTextStyle::Footnote);
            content.secondaryTextProperties.color = Color::label();
            content.textProperties.numberOfLines = 1;
            content.prefersSideBySideTextAndSecondaryText = false;
            content.textColumnWidth = 91;
            content.textToSecondaryTextHorizontalPadding = 6;
            break;
        case TableViewCellStyle::Subtitle:
            take(ListContentConfiguration::subtitleCell());
            if (traitCollection().userInterfaceIdiom != UserInterfaceIdiom::Mac) {
                content.directionalLayoutMargins.top = 9;
                content.directionalLayoutMargins.bottom = 11;
                content.textToSecondaryTextVerticalPadding = 8.0 / 3;
            }
            break;
    }
    return content;
}

void TableViewCell::setAccessoryType(TableViewCellAccessoryType type) {
    if (std::exchange(accessoryType_, type) != type) {
        updateAccessories();
    }
}

void TableViewCell::setAccessoryView(std::shared_ptr<View> view) {
    if (accessoryView_ != view) {
        accessoryView_ = std::move(view);
        updateAccessories();
    }
}

void TableViewCell::setEditingAccessoryType(TableViewCellAccessoryType type) {
    if (std::exchange(editingAccessoryType_, type) != type) {
        updateAccessories();
    }
}

void TableViewCell::setSelectionStyle(TableViewCellSelectionStyle style) {
    selectionStyle_ = style;
    setNeedsUpdateConfiguration();
}

void TableViewCell::setShowsReorderControl(bool shows) {
    if (std::exchange(showsReorderControl_, shows) != shows) {
        updateAccessories();
    }
}

void TableViewCell::setRowControls(RowControls controls) {
    const bool same = controls.editingStyle == controls_.editingStyle && controls.moves == controls_.moves &&
                      controls.selectsSeveral == controls_.selectsSeveral;
    controls_ = std::move(controls);
    editingStyle_ = controls_.editingStyle;
    if (!same) {
        updateAccessories();
    }
}

void TableViewCell::updateAccessories() {
    using State = CellAccessoryDisplayedState;
    std::vector<CellAccessory> accessories;
    const auto weak = std::weak_ptr(std::static_pointer_cast<TableViewCell>(shared_from_this()));
    const auto edit = [weak] {
        if (const auto cell = weak.lock(); cell && cell->controls_.edit) {
            cell->controls_.edit();
        }
    };
    if (controls_.selectsSeveral) {
        accessories.push_back(CellAccessory::multiselect());
    } else if (editingStyle_ == TableViewCellEditingStyle::Delete) {
        accessories.push_back(CellAccessory::deletion(edit));
    } else if (editingStyle_ == TableViewCellEditingStyle::Insert) {
        accessories.push_back(CellAccessory::insertion(edit));
    }
    const auto add = [&](TableViewCellAccessoryType type, State state) {
        const bool discloses = type == TableViewCellAccessoryType::DisclosureIndicator ||
                               type == TableViewCellAccessoryType::DetailDisclosureButton;
        const bool details = type == TableViewCellAccessoryType::DetailButton ||
                             type == TableViewCellAccessoryType::DetailDisclosureButton;
        if (details) {
            accessories.push_back(
                CellAccessory::detail(
                    [weak] {
                        if (const auto cell = weak.lock(); cell && cell->controls_.showDetail) {
                            cell->controls_.showDetail();
                        }
                    },
                    state
                )
            );
        }
        if (discloses) {
            accessories.push_back(CellAccessory::disclosureIndicator(state));
        }
        if (type == TableViewCellAccessoryType::Checkmark) {
            accessories.push_back(CellAccessory::checkmark(state));
        }
    };
    if (accessoryView_) {
        accessories.push_back(
            CellAccessory::customView(accessoryView_, CellAccessoryPlacement::Trailing, State::WhenNotEditing)
        );
    } else {
        add(accessoryType_, State::WhenNotEditing);
    }
    add(editingAccessoryType_, State::WhenEditing);
    if (controls_.moves && showsReorderControl_) {
        accessories.push_back(CellAccessory::reorder());
    }
    setAccessories(std::move(accessories));
}

void TableViewCell::updateConfiguration(const CellConfigurationState &state) {
    auto shown = state;
    if (selectionStyle_ == TableViewCellSelectionStyle::None) {
        shown.isSelected = shown.isHighlighted = false;
    }
    CollectionViewListCell::updateConfiguration(shown);
}

void TableViewCell::prepareForReuse() {
    CollectionViewListCell::prepareForReuse();
    setAccessoryType(TableViewCellAccessoryType::None);
    setEditingAccessoryType(TableViewCellAccessoryType::None);
    setAccessoryView(nullptr);
}

std::shared_ptr<CollectionViewLayoutAttributes> TableViewCell::preferredLayoutAttributesFittingAttributes(
    const std::shared_ptr<CollectionViewLayoutAttributes> &attributes
) {
    return withHeight(
        CollectionViewListCell::preferredLayoutAttributesFittingAttributes(attributes), controls_.height
    );
}

std::shared_ptr<CollectionViewLayoutAttributes>
TableViewHeaderFooterView::preferredLayoutAttributesFittingAttributes(
    const std::shared_ptr<CollectionViewLayoutAttributes> &attributes
) {
    return withHeight(
        CollectionViewListCell::preferredLayoutAttributesFittingAttributes(attributes), height_
    );
}
} // namespace uiui
