//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "UiUi/Views/OutlineView/OutlineView.h"
#include "UiUi/Views/CollectionViewCompositionalLayout/CollectionViewCompositionalLayout.h"
#include "UiUi/Views/CollectionViewDiffableDataSource/CollectionViewDiffableDataSource.h"
#include "UiUi/Views/CollectionViewListCell/CollectionViewListCell.h"
#include "UiUi/Views/ListContent/ListContentConfiguration.h"
#include <stdexcept>

namespace uiui {
class OutlineView::Content final : public CollectionViewDelegate {
    public:
    using DataSource = CollectionViewDiffableDataSource<int, size_t>;

    explicit Content(OutlineView &owner) : owner_(owner) {}

    void install(const std::shared_ptr<OutlineView> &view) {
        CollectionView::CellRegistration<CollectionViewListCell, size_t> cells(
            [this](CollectionViewListCell &cell, const IndexPath &, const size_t &item) {
                configure(cell, item);
            }
        );
        dataSource_ = DataSource::make(
            view,
            [cells](CollectionView &collection, const IndexPath &indexPath, const size_t &item)
                -> std::shared_ptr<CollectionViewCell> {
                return collection.dequeueConfiguredReusableCell(cells, indexPath, item);
            }
        );
    }

    void setNodes(std::vector<OutlineNode> nodes) {
        nodes_ = std::move(nodes);
        paths_.clear();
        DataSource::SectionSnapshot snapshot;
        append(snapshot, nodes_, {}, std::nullopt);
        dataSource_->apply(snapshot, 0, false);
        owner_.reloadData();
    }

    OutlineNode &node(const Path &path) {
        OutlineNode *found = nullptr;
        auto *level = &nodes_;
        for (const auto index : path) {
            found = &level->at(index);
            level = &found->children;
        }
        if (!found) {
            throw std::out_of_range("A path has at least one index");
        }
        return *found;
    }

    size_t item(const Path &path) const {
        return static_cast<size_t>(std::ranges::find(paths_, path) - paths_.begin());
    }

    std::shared_ptr<CollectionViewListCell> cell(size_t item) const {
        const auto indexPath = dataSource_->indexPathForItemIdentifier(item);
        return indexPath ? std::static_pointer_cast<CollectionViewListCell>(
                               owner_.cellForItemAtIndexPath(*indexPath)
                           )
                         : nullptr;
    }

    void setExpanded(const Path &path, bool expanded, bool animated) {
        auto &changed = node(path);
        if (changed.children.empty() || changed.isExpanded == expanded) {
            return;
        }
        changed.isExpanded = expanded;
        const auto index = item(path);
        auto snapshot = dataSource_->snapshotForSection(0);
        expanded ? snapshot.expand({index}) : snapshot.collapse({index});
        if (const auto shown = cell(index)) {
            const auto turn = [&] { shown->setExpanded(expanded); };
            if (animated) {
                owner_.animateRows(turn);
            } else {
                turn();
            }
        }
        dataSource_->apply(snapshot, 0, animated);
    }

    void setSelected(const std::optional<Path> &path) {
        const auto index = path ? item(*path) : paths_.size();
        const auto shown = dataSource_->indexPathForItemIdentifier(index);
        const auto visible = shown && shown->item < static_cast<size_t>(owner_.numberOfItemsInSection(0))
                                 ? shown
                                 : std::nullopt;
        if (owner_.indexPathsForSelectedItems() !=
            (visible ? std::vector{*visible} : std::vector<IndexPath>{})) {
            owner_.selectItemAtIndexPath(std::nullopt, false, CollectionViewScrollPosition::None);
            owner_.selectItemAtIndexPath(visible, false, CollectionViewScrollPosition::None);
        }
    }

    void didSelectItemAtIndexPath(CollectionView &view, const IndexPath &indexPath) override {
        const auto index = dataSource_->itemIdentifierForIndexPath(indexPath);
        if (!index) {
            return;
        }
        const auto path = paths_[*index];
        if (node(path).children.empty()) {
            if (selected) {
                selected(path);
            }
            return;
        }
        view.deselectItemAtIndexPath(indexPath, true);
        toggle(path);
    }

    std::function<void(const Path &)> selected;
    std::function<void(const Path &, bool)> toggled;

    private:
    void append(
        DataSource::SectionSnapshot &snapshot,
        const std::vector<OutlineNode> &nodes,
        const Path &parent,
        std::optional<size_t> parentItem
    ) {
        for (size_t index = 0; index < nodes.size(); ++index) {
            auto path = parent;
            path.push_back(index);
            const size_t item = paths_.size();
            paths_.push_back(path);
            snapshot.appendItems({item}, parentItem);
            append(snapshot, nodes[index].children, path, item);
            if (nodes[index].isExpanded) {
                snapshot.expand({item});
            }
        }
    }

    void toggle(const Path &path) {
        const auto lifetime = owner_.shared_from_this();
        const bool expanded = !node(path).isExpanded;
        setExpanded(path, expanded, true);
        if (toggled) {
            toggled(path, expanded);
        }
    }

    void configure(CollectionViewListCell &cell, size_t item) {
        const auto &path = paths_[item];
        const auto &shown = node(path);
        auto content = cell.defaultContentConfiguration();
        content.text = shown.title;
        content.image = shown.image;
        if (shown.font) {
            content.textProperties.font = *shown.font;
        }
        if (!shown.detail.empty()) {
            content.secondaryText = shown.detail;
        }
        cell.setContentConfiguration(std::make_shared<ListContentConfiguration>(std::move(content)));
        cell.setIndentationLevel(path.size() - 1);
        cell.setExpanded(shown.isExpanded);
        std::vector<CellAccessory> accessories;
        if (!shown.badge.empty()) {
            accessories.push_back(CellAccessory::label(shown.badge));
        }
        if (shown.isChecked) {
            accessories.push_back(CellAccessory::checkmark());
        }
        if (!shown.children.empty()) {
            accessories.push_back(CellAccessory::outlineDisclosure([this, path] { toggle(path); }));
        } else if (
            owner_.traitCollection().userInterfaceIdiom == UserInterfaceIdiom::Mac &&
            std::ranges::any_of(paths_, [](const auto &other) { return other.size() > 1; })
        ) {
            // Its content is as far as that of those with an arrow.
            accessories.push_back(CellAccessory::outlineDisclosure());
            accessories.back().tintColor = Color::clear();
        }
        cell.setAccessories(std::move(accessories));
    }

    OutlineView &owner_;
    std::vector<OutlineNode> nodes_;
    // Of every item, in the order in which they are seen when all are expanded.
    std::vector<Path> paths_;
    std::shared_ptr<DataSource> dataSource_;
};

std::shared_ptr<OutlineView> OutlineView::create(
    std::vector<OutlineNode> nodes,
    CollectionLayoutListAppearance appearance,
    std::optional<Color> backgroundColor
) {
    CollectionLayoutListConfiguration configuration(appearance);
    configuration.backgroundColor = std::move(backgroundColor);
    auto view = std::make_shared<OutlineView>(CollectionViewCompositionalLayout::list(configuration));
    view->unrollsRows_ = true;
    view->outline_ = std::make_shared<Content>(*view);
    view->outline_->install(view);
    view->setDelegate(view->outline_);
    view->setNodes(std::move(nodes));
    return view;
}

OutlineView::~OutlineView() = default;

void OutlineView::traitCollectionDidChange(const TraitCollection &previous) {
    CollectionView::traitCollectionDidChange(previous);
    if (outline_ && previous.userInterfaceIdiom != traitCollection().userInterfaceIdiom) {
        reloadData();
    }
}

void OutlineView::setNodes(std::vector<OutlineNode> nodes) {
    outline_->setNodes(std::move(nodes));
}

const OutlineNode &OutlineView::node(const Path &path) const {
    return outline_->node(path);
}

void OutlineView::setExpanded(const Path &path, bool expanded, bool animated) {
    outline_->setExpanded(path, expanded, animated);
}

void OutlineView::setSelectedNode(const std::optional<Path> &path) {
    outline_->setSelected(path);
}

void OutlineView::setSelectionHandler(std::function<void(const Path &)> handler) {
    outline_->selected = std::move(handler);
}

void OutlineView::setExpansionHandler(std::function<void(const Path &, bool)> handler) {
    outline_->toggled = std::move(handler);
}

std::shared_ptr<CollectionViewListCell> OutlineView::cellForNode(const Path &path) const {
    return outline_->cell(outline_->item(path));
}
} // namespace uiui
