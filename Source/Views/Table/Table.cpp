//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Views/Table/Table.h"
#include "Source/Colors/Internal/ControlColors.h"
#include "Source/Animation/ViewAnimation/Internal/ViewAnimationState.h"
#include "Morphglass/Gestures/HoverGestureRecognizer/HoverGestureRecognizer.h"
#include "Morphglass/Gestures/PanGestureRecognizer/PanGestureRecognizer.h"
#include "Morphglass/Gestures/TapGestureRecognizer/TapGestureRecognizer.h"
#include "Morphglass/Views/ContentConfiguration/HostingConfiguration.h"
#include "Morphglass/Views/Control/Control.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/TableView/TableView.h"
#include <algorithm>
#include <cmath>

namespace morphglass {
namespace {
constexpr double headerHeight = 32;
constexpr double rowHeight = 44;
constexpr double columnSpacing = 12;
constexpr double edgeWidth = 16;
constexpr double edgeLineHeight = 16;
const std::string cellIdentifier = "TableRow";

lightmorph::Size finalSize(const View &view) {
    return detail::ViewAnimationState::finalBounds(view).size;
}
} // namespace

class Table::Row final : public View {
    public:
    void show(const Table &table, size_t row) {
        const size_t count =
            table.isCompact() ? std::min<size_t>(1, table.columns_.size()) : table.columns_.size();
        while (labels_.size() > count) {
            labels_.back()->removeFromSuperview();
            labels_.pop_back();
        }
        while (labels_.size() < count) {
            labels_.push_back(std::make_shared<Label>());
            addSubview(labels_.back());
        }
        for (size_t index = 0; index < count; ++index) {
            const auto &column = table.columns_[index];
            labels_[index]->setText(column.value ? column.value(row) : std::string{});
            labels_[index]->setTextAlignment(column.alignment);
            // The text does not stretch while its column changes width.
            const bool reversed =
                table.effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
            labels_[index]->layer()->setContentGravity(
                column.alignment == TextAlignment::Center ? lightmorph::ContentGravity::Center
                : column.alignment == TextAlignment::Right ||
                        (column.alignment == TextAlignment::Natural && reversed)
                    ? lightmorph::ContentGravity::Right
                    : lightmorph::ContentGravity::Left
            );
            // The first column names the row.
            labels_[index]->setTextColor(index == 0 ? Color::label() : Color::secondaryLabel());
        }
        place(table);
    }

    void place(const Table &table) {
        frames_ = table.columnFrames();
        setNeedsLayout();
    }

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override {
        return {size.width, rowHeight};
    }

    double textWidth(size_t column) const {
        return column < labels_.size() ? std::ceil(labels_[column]->sizeThatFits({}).width) : 0;
    }

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        const double height = finalSize(*this).height;
        for (size_t index = 0; index < std::min(labels_.size(), frames_.size()); ++index) {
            labels_[index]->setFrame({frames_[index].origin.x, 0, frames_[index].size.width, height});
        }
    }

    private:
    std::vector<std::shared_ptr<Label>> labels_;
    std::vector<lightmorph::Rect> frames_;
};

class Table::Content final : public TableViewDataSource, public TableViewDelegate {
    public:
    explicit Content(Table &table) : table_(table) {}

    size_t numberOfRowsInSection(TableView &, size_t) override {
        return table_.rowCount_;
    }

    std::shared_ptr<TableViewCell>
    cellForRowAtIndexPath(TableView &tableView, const IndexPath &indexPath) override {
        const auto cell = tableView.dequeueReusableCell(cellIdentifier, indexPath);
        auto row = rowOf(*cell);
        if (!row) {
            row = std::make_shared<Row>();
            auto hosting = std::make_shared<HostingConfiguration>(row);
            hosting->ignoresMargins = true;
            hosting->minimumHeight = rowHeight;
            cell->setContentConfiguration(hosting);
        }
        row->show(table_, indexPath.item);
        return cell;
    }

    void didSelectRowAtIndexPath(TableView &, const IndexPath &) override {
        notify();
    }

    void didDeselectRowAtIndexPath(TableView &, const IndexPath &) override {
        notify();
    }

    static std::shared_ptr<Row> rowOf(const TableViewCell &cell) {
        const auto hosting =
            std::dynamic_pointer_cast<const HostingConfiguration>(cell.contentConfiguration());
        return hosting ? std::static_pointer_cast<Row>(hosting->view()) : nullptr;
    }

    private:
    void notify() {
        if (const auto handler = table_.selectionHandler_) {
            handler();
        }
    }

    Table &table_;
};

std::shared_ptr<Table> Table::create(std::vector<TableColumn> columns, size_t rowCount) {
    auto table = std::make_shared<Table>();
    table->columns_ = std::move(columns);
    table->rowCount_ = rowCount;
    table->content_ = std::make_shared<Content>(*table);
    table->tableView_ = std::make_shared<TableView>(TableViewStyle::Plain);
    table->tableView_->registerCell(cellIdentifier, [] { return std::make_shared<TableViewCell>(); });
    table->tableView_->setDataSource(table->content_);
    table->tableView_->setDelegate(table->content_);
    table->addSubview(table->tableView_);
    table->header_ = std::make_shared<View>();
    table->header_->setBackgroundColor(detail::surfaceColor());
    table->separator_ = std::make_shared<View>();
    table->separator_->setBackgroundColor(Color::separator());
    table->header_->addSubview(table->separator_);
    table->addSubview(table->header_);
    auto hover = std::make_shared<HoverGestureRecognizer>();
    hover->addTarget(table, &Table::headerHovered);
    table->header_->addGestureRecognizer(hover);
    table->rebuildTitles();
    return table;
}

Table::~Table() = default;

void Table::setColumns(std::vector<TableColumn> columns) {
    columns_ = std::move(columns);
    if (sort_ && sort_->column >= columns_.size()) {
        sort_.reset();
    }
    rebuildTitles();
    reloadData(rowCount_);
}

void Table::reloadData(size_t rowCount) {
    rowCount_ = rowCount;
    tableView_->reloadData();
}

void Table::setSort(std::optional<TableSort> sort) {
    if (sort && sort->column >= columns_.size()) {
        sort.reset();
    }
    sort_ = sort;
    updateTitles();
}

std::vector<size_t> Table::selectedRows() const {
    std::vector<size_t> rows;
    for (const auto &indexPath : tableView_->indexPathsForSelectedRows()) {
        rows.push_back(indexPath.item);
    }
    std::ranges::sort(rows);
    return rows;
}

void Table::setAllowsMultipleSelection(bool allows) {
    tableView_->setAllowsMultipleSelection(allows);
}

bool Table::isCompact() const {
    return traitCollection().horizontalSizeClass == UserInterfaceSizeClass::Compact;
}

void Table::rebuildTitles() {
    for (const auto &title : titles_) {
        title.control->removeFromSuperview();
    }
    titles_.clear();
    for (const auto &edge : edges_) {
        edge.view->removeFromSuperview();
    }
    edges_.clear();
    shares_.assign(columns_.size(), 1);
    for (size_t index = 0; index < columns_.size(); ++index) {
        Title title;
        title.control = std::make_shared<Control>();
        title.control->setEnabled(columns_[index].isSortable);
        title.label = std::make_shared<Label>();
        title.label->setText(columns_[index].title);
        title.label->setFont(Font::systemFont(13, FontWeight::Semibold));
        title.label->setTextAlignment(columns_[index].alignment);
        title.label->setUserInteractionEnabled(false);
        title.chevron = std::make_shared<ImageView>();
        title.control->addSubview(title.label);
        title.control->addSubview(title.chevron);
        title.control->addAction(
            [this, index](const std::shared_ptr<Control> &) {
                const auto lifetime = shared_from_this();
                // Another tap turns the order around.
                setSort(TableSort{index, !(sort_ && sort_->column == index && sort_->isAscending)});
                if (const auto handler = sortHandler_) {
                    handler(*sort_);
                    reloadData(rowCount_);
                }
            },
            ControlEvent::TouchUpInside
        );
        header_->addSubview(title.control);
        titles_.push_back(std::move(title));
    }
    const auto self = std::static_pointer_cast<Table>(shared_from_this());
    for (size_t index = 0; index + 1 < columns_.size(); ++index) {
        Edge edge{std::make_shared<View>(), std::make_shared<View>()};
        edge.line->setBackgroundColor(Color::separator());
        edge.line->setUserInteractionEnabled(false);
        edge.line->setAlpha(0);
        edge.view->addSubview(edge.line);
        auto pan = std::make_shared<PanGestureRecognizer>();
        pan->setHysteresis(2);
        pan->addTarget(self, &Table::edgeDragged);
        edge.view->addGestureRecognizer(pan);
        auto tap = std::make_shared<TapGestureRecognizer>();
        tap->setNumberOfTapsRequired(2);
        tap->addTarget(self, &Table::edgeTapped);
        edge.view->addGestureRecognizer(tap);
        // Above the titles, which take the taps next to it.
        header_->addSubview(edge.view);
        edges_.push_back(std::move(edge));
    }
    updateTitles();
}

bool Table::resizes(size_t column) const {
    return !isCompact() && column + 1 < columns_.size() && columns_[column].isResizable &&
           columns_[column + 1].isResizable;
}

size_t Table::columnOf(const std::shared_ptr<View> &edge) const {
    const auto found = std::ranges::find(edges_, edge, &Edge::view);
    return static_cast<size_t>(found - edges_.begin());
}

void Table::setWidth(size_t column, double width) {
    const auto frames = columnFrames();
    if (!resizes(column) || column + 1 >= frames.size()) {
        return;
    }
    const auto &first = columns_[column];
    const auto &second = columns_[column + 1];
    const double both = frames[column].size.width + frames[column + 1].size.width;
    const double least = std::max(first.minimumWidth, second.maximumWidth ? both - *second.maximumWidth : 0);
    const double most = std::min(both - second.minimumWidth, first.maximumWidth.value_or(both));
    if (least > most) {
        return;
    }
    width = std::clamp(width, least, most);
    // The widths they have now are the shares of the ones without a width of their own.
    for (size_t index = 0; index < frames.size(); ++index) {
        shares_[index] = frames[index].size.width;
    }
    for (const auto &[index, value] : {std::pair{column, width}, std::pair{column + 1, both - width}}) {
        shares_[index] = std::max(value, 1.0);
        if (columns_[index].width) {
            columns_[index].width = value;
        }
    }
    setNeedsLayout();
    if (resizeHandler_) {
        const auto handler = resizeHandler_;
        handler();
    }
}

void Table::sizeColumnToFit(size_t column) {
    if (column >= titles_.size()) {
        return;
    }
    double width = std::ceil(titles_[column].label->sizeThatFits({}).width);
    if (const auto image = titles_[column].chevron->image()) {
        width += image->size().width + 4;
    }
    for (const auto &indexPath : tableView_->indexPathsForVisibleRows()) {
        const auto cell = tableView_->cellForRowAtIndexPath(indexPath);
        if (const auto row = cell ? Content::rowOf(*cell) : nullptr) {
            width = std::max(width, row->textWidth(column));
        }
    }
    setWidth(column, width);
}

void Table::edgeDragged(PanGestureRecognizer &pan) {
    const size_t column = columnOf(pan.view());
    if (!resizes(column)) {
        return;
    }
    if (pan.state() == GestureState::Began) {
        draggedWidth_ = columnFrames()[column].size.width;
    }
    if (pan.state() != GestureState::Began && pan.state() != GestureState::Changed) {
        return;
    }
    const double way = pan.translationInView(shared_from_this()).value_or(lightmorph::Point{}).x;
    const bool reversed =
        effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    setWidth(column, draggedWidth_ + (reversed ? -way : way));
}

void Table::edgeTapped(TapGestureRecognizer &tap) {
    sizeColumnToFit(columnOf(tap.view()));
}

void Table::headerHovered(HoverGestureRecognizer &hover) {
    const bool shown = hover.state() == GestureState::Began || hover.state() == GestureState::Changed;
    View::animate(0.15, [&] {
        for (size_t index = 0; index < edges_.size(); ++index) {
            edges_[index].line->setAlpha(shown && resizes(index) ? 1 : 0);
        }
    });
}

void Table::updateTitles() {
    for (size_t index = 0; index < titles_.size(); ++index) {
        const bool sorted = sort_ && sort_->column == index;
        const auto &title = titles_[index];
        title.label->setTextColor(sorted ? Color::label() : Color::secondaryLabel());
        title.chevron->setImage(
            sorted ? Image::systemNamed(
                         sort_->isAscending ? "chevron.up" : "chevron.down",
                         ImageSymbolConfiguration::withPointSize(11, ImageSymbolWeight::Semibold)
                     )
                   : nullptr
        );
        title.chevron->setTintColor(Color::secondaryLabel());
    }
    setNeedsLayout();
}

std::vector<lightmorph::Rect> Table::columnFrames() const {
    const auto size = finalSize(*this);
    const size_t count = isCompact() ? std::min<size_t>(1, columns_.size()) : columns_.size();
    if (count == 0) {
        return {};
    }
    const auto margins = layoutMargins();
    const double available =
        std::max(0.0, size.width - margins.left - margins.right - columnSpacing * (count - 1));
    std::vector<double> widths(count);
    double left = available;
    std::vector<size_t> flexible;
    for (size_t index = 0; index < count; ++index) {
        if (columns_[index].width && count > 1) {
            widths[index] = *columns_[index].width;
            left -= widths[index];
        } else {
            flexible.push_back(index);
        }
    }
    // Those that need more than their share take it first.
    std::ranges::sort(flexible, std::ranges::greater{}, [&](size_t index) {
        return columns_[index].minimumWidth / shares_[index];
    });
    double rest = 0;
    for (const auto index : flexible) {
        rest += shares_[index];
    }
    for (const auto index : flexible) {
        widths[index] = std::max(columns_[index].minimumWidth, left * shares_[index] / rest);
        rest -= shares_[index];
        left -= widths[index];
    }
    const bool reversed =
        effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    std::vector<lightmorph::Rect> frames;
    double x = reversed ? margins.right : margins.left;
    for (const double width : widths) {
        frames.push_back({reversed ? size.width - x - width : x, 0, width, headerHeight});
        x += width + columnSpacing;
    }
    return frames;
}

void Table::layoutSubviews() {
    View::layoutSubviews();
    const auto size = finalSize(*this);
    const double top = safeAreaInsets().top;
    const double hairline = 1 / std::max(1.0, traitCollection().displayScale);
    const double titles = isCompact() ? 0 : headerHeight;
    header_->setHidden(titles == 0);
    header_->setFrame({0, 0, size.width, top + titles});
    separator_->setFrame({0, top + titles - hairline, size.width, hairline});
    tableView_->setFrame({0, 0, size.width, size.height});
    // The rows go below the titles as they scroll.
    if (tableView_->contentInset().top_ != titles) {
        const double offset = tableView_->contentOffset().y + tableView_->adjustedContentInset().top_;
        tableView_->setContentInset({titles, 0, 0, 0});
        tableView_->setContentOffset({0, offset - tableView_->adjustedContentInset().top_});
    }
    const auto frames = columnFrames();
    for (size_t index = 0; index < titles_.size(); ++index) {
        const auto &title = titles_[index];
        title.control->setHidden(index >= frames.size());
        if (index >= frames.size()) {
            continue;
        }
        const auto frame = frames[index];
        title.control->setFrame({frame.origin.x, top, frame.size.width, titles});
        const auto chevron = title.chevron->image() ? title.chevron->image()->size() : lightmorph::Size{};
        const double room = chevron.width > 0 ? chevron.width + 4 : 0;
        const auto text = title.label->sizeThatFits({});
        const double width = std::min(std::ceil(text.width), std::max(0.0, frame.size.width - room));
        const bool reversed =
            effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
        const auto alignment = columns_[index].alignment;
        const bool right =
            alignment == TextAlignment::Right || (alignment == TextAlignment::Natural && reversed);
        const double x = alignment == TextAlignment::Center ? (frame.size.width - width - room) / 2
                         : right                            ? frame.size.width - width - room
                                                            : 0;
        title.label->setFrame({reversed ? x + room : x, 0, width, titles});
        title.chevron->setFrame(
            {reversed ? x : x + width + 4, (titles - chevron.height) / 2, chevron.width, chevron.height}
        );
    }
    for (size_t index = 0; index < edges_.size(); ++index) {
        const auto &edge = edges_[index];
        edge.view->setHidden(!resizes(index));
        if (index + 1 >= frames.size()) {
            continue;
        }
        // In the middle of the room between both.
        const auto &a = frames[index];
        const auto &b = frames[index + 1];
        const double middle = (std::max(a.origin.x, b.origin.x) +
                               std::min(a.origin.x + a.size.width, b.origin.x + b.size.width)) /
                              2;
        edge.view->setFrame({middle - edgeWidth / 2, top, edgeWidth, titles});
        edge.line->setFrame(
            {(edgeWidth - hairline) / 2, (titles - edgeLineHeight) / 2, hairline, edgeLineHeight}
        );
    }
    for (const auto &indexPath : tableView_->indexPathsForVisibleRows()) {
        const auto cell = tableView_->cellForRowAtIndexPath(indexPath);
        if (const auto row = cell ? Content::rowOf(*cell) : nullptr) {
            row->place(*this);
        }
    }
}

void Table::traitCollectionDidChange(const TraitCollection &previous) {
    View::traitCollectionDidChange(previous);
    if (tableView_ && previous.horizontalSizeClass != traitCollection().horizontalSizeClass) {
        reloadData(rowCount_);
        setNeedsLayout();
    }
}
} // namespace morphglass
