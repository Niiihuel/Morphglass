//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/View/View.h"
#include <memory>
#include <optional>
#include <vector>

namespace morphglass {
enum class GridHorizontalAlignment { Leading, Center, Trailing };
enum class GridVerticalAlignment { Top, Center, Bottom };

// Rows whose cells line up in columns. A column is as wide as its widest cell, columns whose views take any
// width share the rest, and the widest columns give way when there is too little.
class GridView : public View {
    public:
    static std::shared_ptr<GridView> create(std::vector<std::vector<std::shared_ptr<View>>> rows = {});

    // A null cell leaves its place empty.
    void addRow(std::vector<std::shared_ptr<View>> cells);

    // A row with one view across every column, such as a separator.
    void addRow(std::shared_ptr<View> view);

    // Removes the views.
    void removeAllRows();

    size_t numberOfRows() const {
        return rows_.size();
    }

    size_t numberOfColumns() const;

    // How many columns the view takes, and at least one.
    void setColumnSpan(const std::shared_ptr<View> &view, size_t columns);

    void setColumnAlignment(size_t column, GridHorizontalAlignment alignment);

    GridHorizontalAlignment horizontalAlignment() const {
        return horizontal_;
    }

    GridVerticalAlignment verticalAlignment() const {
        return vertical_;
    }

    void setAlignment(GridHorizontalAlignment horizontal, GridVerticalAlignment vertical);

    double horizontalSpacing() const {
        return horizontalSpacing_;
    }

    double verticalSpacing() const {
        return verticalSpacing_;
    }

    void setSpacing(double horizontal, double vertical);

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override;

    protected:
    void layoutSubviews() override;

    void subviewIntrinsicContentSizeDidChange(View &view) override;

    private:
    struct Cell {
        std::shared_ptr<View> view;
        size_t span = 1;
    };

    struct Row {
        std::vector<Cell> cells;
        bool spansAll = false;
    };

    void changed();

    std::vector<double> columnWidths(double width) const;

    double rowHeight(const Row &row, const std::vector<double> &widths) const;

    // The width of the columns from `first`, with the room between them.
    double spanWidth(const std::vector<double> &widths, size_t first, size_t count) const;

    std::vector<Row> rows_;
    std::vector<std::optional<GridHorizontalAlignment>> columnAlignments_;
    GridHorizontalAlignment horizontal_ = GridHorizontalAlignment::Center;
    GridVerticalAlignment vertical_ = GridVerticalAlignment::Center;
    double horizontalSpacing_ = 8;
    double verticalSpacing_ = 8;
};
} // namespace morphglass
