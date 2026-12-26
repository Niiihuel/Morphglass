//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Views/GridView/GridView.h"
#include "Source/Animation/ViewAnimation/Internal/ViewAnimationState.h"
#include <algorithm>
#include <cmath>

namespace morphglass {
namespace {
constexpr double unlimited = 1e9;

// Views that take any size answer with the one they are offered.
bool isFlexible(double length) {
    return !(length < unlimited / 2);
}
} // namespace

std::shared_ptr<GridView> GridView::create(std::vector<std::vector<std::shared_ptr<View>>> rows) {
    auto grid = std::make_shared<GridView>();
    for (auto &row : rows) {
        grid->addRow(std::move(row));
    }
    return grid;
}

void GridView::addRow(std::vector<std::shared_ptr<View>> cells) {
    Row row;
    for (auto &view : cells) {
        if (view) {
            addSubview(view);
        }
        row.cells.push_back({std::move(view)});
    }
    rows_.push_back(std::move(row));
    changed();
}

void GridView::addRow(std::shared_ptr<View> view) {
    addRow(std::vector{std::move(view)});
    rows_.back().spansAll = true;
}

void GridView::removeAllRows() {
    for (const auto &row : std::exchange(rows_, {})) {
        for (const auto &cell : row.cells) {
            if (cell.view) {
                cell.view->removeFromSuperview();
            }
        }
    }
    changed();
}

size_t GridView::numberOfColumns() const {
    size_t count = 0;
    for (const auto &row : rows_) {
        size_t columns = 0;
        for (const auto &cell : row.cells) {
            columns += cell.span;
        }
        count = std::max(count, columns);
    }
    return count;
}

void GridView::setColumnSpan(const std::shared_ptr<View> &view, size_t columns) {
    for (auto &row : rows_) {
        for (auto &cell : row.cells) {
            if (cell.view == view) {
                cell.span = std::max<size_t>(1, columns);
            }
        }
    }
    changed();
}

void GridView::setColumnAlignment(size_t column, GridHorizontalAlignment alignment) {
    columnAlignments_.resize(std::max(columnAlignments_.size(), column + 1));
    columnAlignments_[column] = alignment;
    changed();
}

void GridView::setAlignment(GridHorizontalAlignment horizontal, GridVerticalAlignment vertical) {
    horizontal_ = horizontal;
    vertical_ = vertical;
    changed();
}

void GridView::setSpacing(double horizontal, double vertical) {
    horizontalSpacing_ = horizontal;
    verticalSpacing_ = vertical;
    changed();
}

void GridView::changed() {
    invalidateIntrinsicContentSize();
    setNeedsLayout();
}

double GridView::spanWidth(const std::vector<double> &widths, size_t first, size_t count) const {
    double width = -horizontalSpacing_;
    for (size_t column = first; column < std::min(first + count, widths.size()); ++column) {
        width += widths[column] + horizontalSpacing_;
    }
    return std::max(0.0, width);
}

std::vector<double> GridView::columnWidths(double width) const {
    const size_t count = numberOfColumns();
    std::vector<double> widths(count);
    std::vector<bool> flexible(count);
    const auto wanted = [](const Cell &cell) {
        return std::ceil(cell.view->sizeThatFits({unlimited, unlimited}).width);
    };
    // The cells of one column size the columns, and those across several then ask for what they lack.
    for (const bool spanning : {false, true}) {
        for (const auto &row : rows_) {
            size_t column = 0;
            for (const auto &cell : row.cells) {
                const size_t span = row.spansAll ? count : cell.span;
                if (cell.view && !cell.view->isHidden() && !cell.view->isLeaving() &&
                    (span > 1) == spanning) {
                    const double length = wanted(cell);
                    if (isFlexible(length)) {
                        // Across several columns it takes the width that the others give them.
                        if (!spanning) {
                            flexible[column] = true;
                        }
                    } else {
                        const double missing = length - spanWidth(widths, column, span);
                        if (missing > 0) {
                            widths[std::min(column + span, count) - 1] += missing;
                        }
                    }
                }
                column += span;
            }
        }
    }
    double left = width - spanWidth(widths, 0, count);
    const auto shares = std::ranges::count(flexible, true);
    if (left >= 0) {
        for (size_t column = 0; column < count && !isFlexible(width); ++column) {
            widths[column] += flexible[column] ? left / static_cast<double>(shares) : 0;
        }
        return widths;
    }
    // Lowers the widest columns to one same width.
    auto sorted = widths;
    std::ranges::sort(sorted, std::greater{});
    for (size_t index = 0; index < count; ++index) {
        const double next = index + 1 < count ? sorted[index + 1] : 0;
        const double room = (sorted[index] - next) * static_cast<double>(index + 1);
        if (room + left >= 0 || index + 1 == count) {
            const double limit = std::max(0.0, sorted[index] + left / static_cast<double>(index + 1));
            for (auto &value : widths) {
                value = std::min(value, limit);
            }
            break;
        }
        left += room;
    }
    return widths;
}

double GridView::rowHeight(const Row &row, const std::vector<double> &widths) const {
    double height = 0;
    size_t column = 0;
    for (const auto &cell : row.cells) {
        const size_t span = row.spansAll ? widths.size() : cell.span;
        if (cell.view && !cell.view->isHidden() && !cell.view->isLeaving()) {
            const double wanted =
                std::ceil(cell.view->sizeThatFits({spanWidth(widths, column, span), unlimited}).height);
            height = std::max(height, isFlexible(wanted) ? 0 : wanted);
        }
        column += span;
    }
    return height;
}

lightmorph::Size GridView::sizeThatFits(lightmorph::Size size) const {
    const auto widths = columnWidths(size.width > 0 ? size.width : unlimited);
    double height = rows_.empty() ? 0 : -verticalSpacing_;
    for (const auto &row : rows_) {
        height += rowHeight(row, widths) + verticalSpacing_;
    }
    return {spanWidth(widths, 0, widths.size()), height};
}

void GridView::layoutSubviews() {
    View::layoutSubviews();
    // The view lays itself out during its own animations, so it goes by where they end.
    const auto size = detail::ViewAnimationState::finalBounds(*this).size;
    const bool rtl = effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    const auto widths = columnWidths(size.width);
    double top = 0;
    for (const auto &row : rows_) {
        const double height = rowHeight(row, widths);
        size_t column = 0;
        for (const auto &cell : row.cells) {
            const size_t span = row.spansAll ? widths.size() : cell.span;
            if (cell.view) {
                const double start = column == 0 ? 0 : spanWidth(widths, 0, column) + horizontalSpacing_;
                const double room = spanWidth(widths, column, span);
                const auto fitted = cell.view->sizeThatFits({room, unlimited});
                const double width = std::min(room, std::ceil(fitted.width));
                const double used = std::min(height, std::ceil(fitted.height));
                const auto own = column < columnAlignments_.size() ? columnAlignments_[column] : std::nullopt;
                const auto alignment = own.value_or(horizontal_);
                const double x = start + (alignment == GridHorizontalAlignment::Leading  ? 0
                                          : alignment == GridHorizontalAlignment::Center ? (room - width) / 2
                                                                                         : room - width);
                const double y = top + (vertical_ == GridVerticalAlignment::Top      ? 0
                                        : vertical_ == GridVerticalAlignment::Center ? (height - used) / 2
                                                                                     : height - used);
                cell.view->setFrame({rtl ? size.width - x - width : x, y, width, used});
            }
            column += span;
        }
        top += height + verticalSpacing_;
    }
}

void GridView::subviewIntrinsicContentSizeDidChange(View &) {
    changed();
}
} // namespace morphglass
