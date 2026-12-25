//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "UiUi/Text/AttributedString/AttributedString.h"
#include "UiUi/Views/View/View.h"
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace uiui {
class Control;
class ImageView;
class Label;
class TableView;

struct TableColumn {
    std::string title;
    // The text of a row in this column.
    std::function<std::string(size_t row)> value;
    // Columns without a width share what is left.
    std::optional<double> width = std::nullopt;
    double minimumWidth = 60;
    TextAlignment alignment = TextAlignment::Natural;
    // Whether its title sorts the rows.
    bool isSortable = false;
};

struct TableSort {
    size_t column = 0;
    bool isAscending = true;

    bool operator==(const TableSort &) const = default;
};

// Rows of several values, in columns with titles. Where the width is compact, as in a phone, only the first
// column is shown, and its titles are not. shortcut: columns do not change width by dragging their edges,
// until tables need it.
class Table : public View {
    public:
    static std::shared_ptr<Table> create(std::vector<TableColumn> columns, size_t rowCount = 0);

    ~Table() override;

    const std::vector<TableColumn> &columns() const {
        return columns_;
    }

    void setColumns(std::vector<TableColumn> columns);

    size_t rowCount() const {
        return rowCount_;
    }

    // Asks for the text of the rows again.
    void reloadData(size_t rowCount);

    const std::optional<TableSort> &sort() const {
        return sort_;
    }

    // Marks the column. The handler sorts what the columns show, and the rows are asked for again after it.
    void setSort(std::optional<TableSort> sort);

    void setSortHandler(std::function<void(const TableSort &)> handler) {
        sortHandler_ = std::move(handler);
    }

    std::vector<size_t> selectedRows() const;

    void setAllowsMultipleSelection(bool allows);

    // Called when the user changes the selection.
    void setSelectionHandler(std::function<void()> handler) {
        selectionHandler_ = std::move(handler);
    }

    const std::shared_ptr<TableView> &tableView() const {
        return tableView_;
    }

    // The place of every column that is shown, in this view.
    std::vector<ipr::Rect> columnFrames() const;

    protected:
    void layoutSubviews() override;

    void traitCollectionDidChange(const TraitCollection &previous) override;

    private:
    class Content;
    class Row;

    struct Title {
        std::shared_ptr<Control> control;
        std::shared_ptr<Label> label;
        std::shared_ptr<ImageView> chevron;
    };

    void rebuildTitles();

    void updateTitles();

    bool isCompact() const;

    std::vector<TableColumn> columns_;
    size_t rowCount_ = 0;
    std::optional<TableSort> sort_;
    std::function<void(const TableSort &)> sortHandler_;
    std::function<void()> selectionHandler_;
    std::shared_ptr<Content> content_;
    std::shared_ptr<TableView> tableView_;
    std::shared_ptr<View> header_;
    std::shared_ptr<View> separator_;
    std::vector<Title> titles_;
};
} // namespace uiui
