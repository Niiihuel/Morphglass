//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/CollectionViewListCell/CollectionViewListCell.h"

namespace morphglass {
namespace detail::tableView {
class TableContent;
}

enum class TableViewCellStyle {
    // A title.
    Default,
    // A title, and a value beside it at the trailing edge.
    Value1,
    // A small title in the tint color, at the end of a column, and its value after it.
    Value2,
    // A title, and a smaller subtitle below it.
    Subtitle
};

enum class TableViewCellAccessoryType {
    None,
    DisclosureIndicator,
    DetailDisclosureButton,
    Checkmark,
    DetailButton
};

enum class TableViewCellSelectionStyle { None, Default };

enum class TableViewCellEditingStyle { None, Delete, Insert };

// A row of a table view. Describe its content with defaultContentConfiguration(), whose text and secondary
// text follow the cell's style, or add views to contentView().
class TableViewCell : public CollectionViewListCell {
    public:
    explicit TableViewCell(TableViewCellStyle style = TableViewCellStyle::Default) : style_(style) {}

    TableViewCellStyle style() const {
        return style_;
    }

    ListContentConfiguration defaultContentConfiguration() const;

    TableViewCellAccessoryType accessoryType() const {
        return accessoryType_;
    }

    void setAccessoryType(TableViewCellAccessoryType type);

    // Takes the place of the accessory type.
    const std::shared_ptr<View> &accessoryView() const {
        return accessoryView_;
    }

    void setAccessoryView(std::shared_ptr<View> view);

    TableViewCellAccessoryType editingAccessoryType() const {
        return editingAccessoryType_;
    }

    void setEditingAccessoryType(TableViewCellAccessoryType type);

    TableViewCellSelectionStyle selectionStyle() const {
        return selectionStyle_;
    }

    void setSelectionStyle(TableViewCellSelectionStyle style);

    // Shown while the table edits, on rows its data source lets move. True by default.
    bool showsReorderControl() const {
        return showsReorderControl_;
    }

    void setShowsReorderControl(bool shows);

    // The control the cell shows while the table edits, as the table's delegate answered.
    TableViewCellEditingStyle editingStyle() const {
        return editingStyle_;
    }

    void prepareForReuse() override;

    std::shared_ptr<CollectionViewLayoutAttributes> preferredLayoutAttributesFittingAttributes(
        const std::shared_ptr<CollectionViewLayoutAttributes> &attributes
    ) override;

    protected:
    void updateConfiguration(const CellConfigurationState &state) override;

    private:
    friend class TableView;

    // The controls a table gives the row it shows.
    struct RowControls {
        TableViewCellEditingStyle editingStyle = TableViewCellEditingStyle::None;
        bool moves = false;
        bool selectsSeveral = false;
        std::function<void()> edit;
        std::function<void()> showDetail;
        std::optional<double> height;
    };

    void setRowControls(RowControls controls);

    void updateAccessories();

    TableViewCellStyle style_;
    TableViewCellAccessoryType accessoryType_ = TableViewCellAccessoryType::None;
    TableViewCellAccessoryType editingAccessoryType_ = TableViewCellAccessoryType::None;
    TableViewCellSelectionStyle selectionStyle_ = TableViewCellSelectionStyle::Default;
    TableViewCellEditingStyle editingStyle_ = TableViewCellEditingStyle::None;
    std::shared_ptr<View> accessoryView_;
    RowControls controls_;
    bool showsReorderControl_ = true;
};

// The header or footer of a table's section. Set a content configuration, or add views to contentView().
class TableViewHeaderFooterView : public CollectionViewListCell {
    public:
    std::shared_ptr<CollectionViewLayoutAttributes> preferredLayoutAttributesFittingAttributes(
        const std::shared_ptr<CollectionViewLayoutAttributes> &attributes
    ) override;

    private:
    friend class detail::tableView::TableContent;

    std::optional<double> height_;
};
} // namespace morphglass
