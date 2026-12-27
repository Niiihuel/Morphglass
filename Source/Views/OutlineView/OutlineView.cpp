//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Views/OutlineView/OutlineView.h"
#include "Source/Views/CollectionViewList/Internal/ListLayoutSection.h"
#include "Morphglass/Views/CollectionViewCompositionalLayout/CollectionViewCompositionalLayout.h"
#include "Morphglass/Views/CollectionViewDiffableDataSource/CollectionViewDiffableDataSource.h"
#include "Morphglass/Views/CollectionViewListCell/CollectionViewListCell.h"
#include "Morphglass/Views/ListContent/ListContentConfiguration.h"
#include <stdexcept>

namespace morphglass {
namespace {
struct Section {
    std::string header;
    // Its first row is the header.
    bool isGroup = false;
};

using Sections = std::vector<Section>;

// A list whose sections have a header where they are given one.
class OutlineLayout final : public CollectionViewCompositionalLayout {
    public:
    OutlineLayout(const CollectionLayoutListConfiguration &configuration, std::shared_ptr<Sections> sections)
        : CollectionViewCompositionalLayout([configuration, sections = std::move(sections)](
                                                size_t section, const CollectionLayoutEnvironment &environment
                                            ) {
              auto own = configuration;
              const auto shown = section < sections->size() ? (*sections)[section] : Section{};
              const bool titled = !shown.header.empty();
              if (titled) {
                  own.headerMode = CollectionLayoutListHeaderMode::Supplementary;
              } else if (shown.isGroup) {
                  own.headerMode = CollectionLayoutListHeaderMode::FirstItemInSection;
              }
              // Those of the system with headers, such as the fonts, are tables.
              const bool mac = environment.traitCollection.userInterfaceIdiom == UserInterfaceIdiom::Mac;
              return detail::list::ListLayoutSection::make(own, environment, titled && !mac);
          }),
          background_(configuration.backgroundColor.value_or(
              detail::list::defaultBackgroundColor(configuration.appearance)
          )) {}

    std::optional<Color> defaultBackgroundColor() const override {
        return background_;
    }

    private:
    Color background_;
};
} // namespace

class OutlineView::Content final : public CollectionViewDelegate {
    public:
    using DataSource = CollectionViewDiffableDataSource<int, size_t>;

    Content(OutlineView &owner, std::shared_ptr<Sections> sections)
        : shownSections_(std::move(sections)), owner_(owner) {}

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
        CollectionView::SupplementaryRegistration<CollectionViewListCell> headers(
            CollectionElementKindSectionHeader,
            [sections = shownSections_](
                CollectionViewListCell &cell, const std::string &, const IndexPath &indexPath
            ) {
                auto content = cell.defaultContentConfiguration();
                content.text = sections->at(indexPath.section).header;
                cell.setContentConfiguration(std::make_shared<ListContentConfiguration>(std::move(content)));
            }
        );
        dataSource_->setSupplementaryViewProvider(
            [headers](CollectionView &collection, const std::string &, const IndexPath &indexPath) {
                return collection.dequeueConfiguredReusableSupplementary(headers, indexPath);
            }
        );
    }

    void setNodes(std::vector<OutlineNode> nodes) {
        nodes_ = std::move(nodes);
        paths_.clear();
        sections_.clear();
        shownSections_->clear();
        std::vector<DataSource::SectionSnapshot> snapshots;
        for (size_t index = 0; index < nodes_.size(); ++index) {
            const auto &header = nodes_[index].header;
            const bool group = isGroup(index);
            if (snapshots.empty() || !header.empty() || group || shownSections_->back().isGroup) {
                snapshots.emplace_back();
                shownSections_->push_back({header, group});
            }
            sections_.push_back(static_cast<int>(snapshots.size()) - 1);
            append(snapshots.back(), nodes_[index], {index}, std::nullopt);
        }
        DataSource::Snapshot all;
        for (int section = 0; section < static_cast<int>(snapshots.size()); ++section) {
            all.appendSections({section});
        }
        dataSource_->apply(all, false);
        for (int section = 0; section < static_cast<int>(snapshots.size()); ++section) {
            dataSource_->apply(snapshots[section], section, false);
        }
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
        const int section = sections_[path.front()];
        auto snapshot = dataSource_->snapshotForSection(section);
        expanded ? snapshot.expand({index}) : snapshot.collapse({index});
        if (const auto shown = cell(index)) {
            const auto turn = [&] { shown->setExpanded(expanded); };
            if (animated) {
                owner_.animateRows(turn);
            } else {
                turn();
            }
        }
        dataSource_->apply(snapshot, section, animated);
    }

    // Where a node is shown, unless a parent is collapsed.
    std::optional<IndexPath> indexPath(size_t item) const {
        const auto shown = dataSource_->indexPathForItemIdentifier(item);
        return shown && shown->section < owner_.numberOfSections() &&
                       shown->item < owner_.numberOfItemsInSection(shown->section)
                   ? shown
                   : std::nullopt;
    }

    std::optional<Path> path(const IndexPath &indexPath) const {
        const auto index = dataSource_->itemIdentifierForIndexPath(indexPath);
        return index ? std::optional(paths_[*index]) : std::nullopt;
    }

    void setSelected(const std::optional<Path> &path) {
        const auto visible = path ? indexPath(item(*path)) : std::nullopt;
        if (owner_.indexPathsForSelectedItems() !=
            (visible ? std::vector{*visible} : std::vector<IndexPath>{})) {
            owner_.selectItemAtIndexPath(std::nullopt, false, CollectionViewScrollPosition::None);
            owner_.selectItemAtIndexPath(visible, false, CollectionViewScrollPosition::None);
        }
    }

    // A node with others inside opens and closes, and leaves the selection as it is.
    bool shouldSelectItemAtIndexPath(CollectionView &, const IndexPath &indexPath) override {
        const auto index = dataSource_->itemIdentifierForIndexPath(indexPath);
        return index && node(paths_[*index]).children.empty();
    }

    void didSelectItemAtIndexPath(CollectionView &, const IndexPath &indexPath) override {
        if (const auto index = dataSource_->itemIdentifierForIndexPath(indexPath); index && selected) {
            selected(Path(paths_[*index]));
        }
    }

    bool implementsPrimaryAction() const override {
        return true;
    }

    std::optional<bool>
    canPerformPrimaryActionForItemAtIndexPath(CollectionView &view, const IndexPath &indexPath) override {
        return !shouldSelectItemAtIndexPath(view, indexPath);
    }

    void performPrimaryActionForItemAtIndexPath(CollectionView &view, const IndexPath &indexPath) override {
        const auto index = dataSource_->itemIdentifierForIndexPath(indexPath);
        if (index && !shouldSelectItemAtIndexPath(view, indexPath)) {
            toggle(Path(paths_[*index]));
        }
    }

    std::function<void(const Path &)> selected;
    std::function<void(const Path &, bool)> toggled;

    private:
    bool isGroup(size_t index) const {
        return nodes_[index].isGroup && !nodes_[index].children.empty();
    }

    size_t indentationLevel(const Path &path) const {
        return path.size() - (path.size() > 1 && isGroup(path.front()) ? 2 : 1);
    }

    void append(
        DataSource::SectionSnapshot &snapshot,
        const OutlineNode &node,
        const Path &path,
        std::optional<size_t> parentItem
    ) {
        const size_t item = paths_.size();
        paths_.push_back(path);
        snapshot.appendItems({item}, parentItem);
        for (size_t index = 0; index < node.children.size(); ++index) {
            auto child = path;
            child.push_back(index);
            append(snapshot, node.children[index], child, item);
        }
        if (node.isExpanded) {
            snapshot.expand({item});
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
            // As tall as that font asks for, and not as a row of the system's.
            ListContentConfiguration own;
            own.directionalLayoutMargins = content.directionalLayoutMargins;
            own.textProperties = content.textProperties;
            own.textProperties.font = *shown.font;
            own.text = std::move(content.text);
            own.image = std::move(content.image);
            content = std::move(own);
        }
        if (!shown.detail.empty()) {
            content.secondaryText = shown.detail;
        }
        cell.setContentConfiguration(std::make_shared<ListContentConfiguration>(std::move(content)));
        cell.setIndentationLevel(indentationLevel(path));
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
            std::ranges::any_of(paths_, [&](const auto &other) { return indentationLevel(other) > 0; })
        ) {
            // Its content is as far as that of those with an arrow.
            accessories.push_back(CellAccessory::outlineDisclosure());
            accessories.back().tintColor = Color::clear();
        }
        cell.setAccessories(std::move(accessories));
    }

    // Shared with the layout.
    std::shared_ptr<Sections> shownSections_;
    OutlineView &owner_;
    std::vector<OutlineNode> nodes_;
    // Of each node of the first level.
    std::vector<int> sections_;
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
    const auto sections = std::make_shared<Sections>();
    auto view = std::make_shared<OutlineView>(std::make_shared<OutlineLayout>(configuration, sections));
    view->unrollsRows_ = true;
    view->outline_ = std::make_shared<Content>(*view, sections);
    view->outline_->install(view);
    view->setDelegate(view->outline_);
    view->setNodes(std::move(nodes));
    return view;
}

OutlineView::~OutlineView() = default;

void OutlineView::traitCollectionDidChange(const TraitCollection &previous) {
    CollectionView::traitCollectionDidChange(previous);
    if (outline_ && previous.userInterfaceIdiom != traitCollection().userInterfaceIdiom) {
        const auto selected = indexPathsForSelectedItems();
        reloadData();
        for (const auto &indexPath : selected) {
            selectItemAtIndexPath(indexPath, false, CollectionViewScrollPosition::None);
        }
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

void OutlineView::scrollToNode(const Path &path, CollectionViewScrollPosition position, bool animated) {
    if (const auto indexPath = outline_->indexPath(outline_->item(path))) {
        scrollToItemAtIndexPath(*indexPath, position, animated);
    }
}

void OutlineView::setSelectionHandler(std::function<void(const Path &)> handler) {
    outline_->selected = std::move(handler);
}

void OutlineView::setExpansionHandler(std::function<void(const Path &, bool)> handler) {
    outline_->toggled = std::move(handler);
}

std::optional<OutlineView::Path> OutlineView::nodeAtIndexPath(const IndexPath &indexPath) const {
    return outline_->path(indexPath);
}

std::shared_ptr<CollectionViewListCell> OutlineView::cellForNode(const Path &path) const {
    return outline_->cell(outline_->item(path));
}
} // namespace morphglass
