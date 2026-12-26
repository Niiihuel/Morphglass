//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Text/AttributedString/AttributedString.h"
#include "Morphglass/Views/View/View.h"
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace morphglass {
class Control;
class ImageView;
class HoverGestureRecognizer;
class Label;
class PanGestureRecognizer;
class TableView;
class TapGestureRecognizer;

struct TableColumn {
    std::string title;
    // The text of a row in this column.
    std::function<std::string(size_t row)> value;
    // Columns without a width share what is left.
    std::optional<double> width = std::nullopt;
    double minimumWidth = 60;
    std::optional<double> maximumWidth = std::nullopt;
    TextAlignment alignment = TextAlignment::Natural;
    // Whether its title sorts the rows.
    bool isSortable = false;
    // Whether a drag of its edge makes it wider or narrower, if the column on the other side is too.
    bool isResizable = true;
};

struct TableSort {
    size_t column = 0;
    bool isAscending = true;

    bool operator==(const TableSort &) const = default;
};

// Rows of several values, in columns with titles. Where the width is compact, as in a phone, only the first
// column is shown, and its titles are not. The edges between the titles drag, and two taps on one fit the
// column before it to its text.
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
    std::vector<lightmorph::Rect> columnFrames() const;

    // Makes a column as wide as its title and the rows in sight need. The next one gives or takes the
    // difference.
    void sizeColumnToFit(size_t column);

    // Called when the user changes the width of a column.
    void setColumnResizeHandler(std::function<void()> handler) {
        resizeHandler_ = std::move(handler);
    }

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

    // The edge between a column and the next.
    struct Edge {
        std::shared_ptr<View> view;
        std::shared_ptr<View> line;
    };

    // Whether the edge after a column drags.
    bool resizes(size_t column) const;

    size_t columnOf(const std::shared_ptr<View> &edge) const;

    // Moves the edge after a column, both columns within their limits.
    void setWidth(size_t column, double width);

    void edgeDragged(PanGestureRecognizer &pan);

    void edgeTapped(TapGestureRecognizer &tap);

    void headerHovered(HoverGestureRecognizer &hover);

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
    std::vector<Edge> edges_;
    // How the columns without a width share what is left.
    std::vector<double> shares_;
    double draggedWidth_ = 0;
    std::function<void()> resizeHandler_;
};
} // namespace morphglass
