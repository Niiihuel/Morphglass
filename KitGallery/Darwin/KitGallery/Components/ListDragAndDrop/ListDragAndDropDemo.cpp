//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/ListDragAndDrop/ListDragAndDropDemo.h"
#include "Morphglass/Controllers/ViewController.h"
#include "Morphglass/Views/CollectionView/CollectionViewCell.h"
#include "Morphglass/Views/CollectionView/CollectionViewDragAndDrop.h"
#include "Morphglass/Views/CollectionViewFlowLayout/CollectionViewFlowLayout.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/ListContent/ListContentConfiguration.h"
#include "Morphglass/Views/TableView/TableView.h"
#include "Morphglass/Views/TableView/TableViewCell.h"
#include <algorithm>

using namespace morphglass;

namespace {
struct Thing {
    std::string name;
    std::string symbol;
    Color color;
    // How many it has inside, if it takes others.
    std::optional<size_t> count = std::nullopt;
};

class TileCell final : public CollectionViewCell {
    public:
    void show(const Thing &thing) {
        if (!picture_) {
            picture_ = std::make_shared<ImageView>();
            picture_->setTintColor(Color::white());
            picture_->setContentGravity(lightmorph::ContentGravity::Center);
            contentView()->addSubview(picture_);
            layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
            layer()->setCornerRadius(18);
        }
        setBackgroundColor(thing.color);
        picture_->setImage(Image::systemNamed(thing.symbol, ImageSymbolConfiguration::withPointSize(26)));
    }

    protected:
    void layoutSubviews() override {
        CollectionViewCell::layoutSubviews();
        if (picture_) {
            picture_->setFrame(bounds());
        }
    }

    private:
    std::shared_ptr<ImageView> picture_;
};

// A list and a grid whose items go from one to the other, change places and enter a folder.
class ListDragAndDropDemo final : public ViewController,
                                  public TableViewDataSource,
                                  public CollectionViewDataSource,
                                  public CollectionViewDragDelegate,
                                  public CollectionViewDropDelegate {
    public:
    size_t numberOfRowsInSection(TableView &, size_t) override {
        return rows_.size();
    }

    std::shared_ptr<TableViewCell>
    cellForRowAtIndexPath(TableView &table, const IndexPath &indexPath) override {
        auto cell = table.dequeueReusableCell("row", indexPath);
        cell->setContentConfiguration(
            std::make_shared<ListContentConfiguration>(contentOf(rows_[indexPath.item]))
        );
        return cell;
    }

    size_t numberOfItemsInSection(CollectionView &, size_t) override {
        return tiles_.size();
    }

    std::shared_ptr<CollectionViewCell>
    cellForItemAtIndexPath(CollectionView &grid, const IndexPath &indexPath) override {
        const auto cell = grid.dequeueReusableCell("tile", indexPath);
        std::static_pointer_cast<TileCell>(cell)->show(tiles_[indexPath.item]);
        return cell;
    }

    std::vector<DragItem> itemsForBeginningDrag(CollectionView &view, const IndexPath &indexPath) override {
        const auto &thing = thingsOf(view)[indexPath.item];
        if (thing.count) {
            return {};
        }
        return {{.item = {.text = thing.name}, .localObject = thing}};
    }

    void dragSessionWillBegin(CollectionView &view, DragSession &) override {
        source_ = &view;
    }

    CollectionViewDropProposal dropSessionDidUpdate(
        CollectionView &view, const DragSession &session, const std::optional<IndexPath> &destination
    ) override {
        if (!session.isLocal()) {
            return {DropOperation::Forbidden};
        }
        const auto &things = thingsOf(view);
        const bool folder =
            destination && destination->item < things.size() && things[destination->item].count;
        return {
            DropOperation::Move,
            folder ? CollectionViewDropIntent::InsertIntoDestinationIndexPath
                   : CollectionViewDropIntent::InsertAtDestinationIndexPath
        };
    }

    // On the desktop, a row turns into a tile over the grid, and a tile into a row over the list.
    std::shared_ptr<View> viewForDraggedItem(CollectionView &view, const DragItem &item) override {
        const auto *thing = std::any_cast<Thing>(&item.localObject);
        if (!thing || source_ == &view) {
            return nullptr;
        }
        if (&view == grid_.get()) {
            const auto tile = std::make_shared<TileCell>();
            tile->setBounds({0, 0, tileSize, tileSize});
            tile->show(*thing);
            return tile;
        }
        const auto row = contentOf(*thing).makeContentView();
        const double width = view.bounds().size.width - 40;
        row->setBounds({0, 0, width, row->sizeThatFits({width, 0}).height});
        return row;
    }

    void performDrop(CollectionView &view, CollectionViewDropCoordinator &coordinator) override {
        const auto destination = coordinator.destinationIndexPath();
        const auto *dragged = std::any_cast<Thing>(&coordinator.items().front().item.localObject);
        if (!destination || !dragged) {
            return;
        }
        const auto thing = *dragged;
        const bool folder =
            coordinator.proposal().intent == CollectionViewDropIntent::InsertIntoDestinationIndexPath;
        const auto from = coordinator.items().front().sourceIndexPath;
        if (folder) {
            coordinator.dropItemIntoItemAtIndexPath(0, *destination, {20, 14, 24, 24});
            ++*rows_[destination->item].count;
            view.reconfigureItemsAtIndexPaths({*destination});
        }
        view.performBatchUpdates([&] {
            if (from) {
                remove(view, thing);
            }
            if (!folder) {
                auto &things = thingsOf(view);
                things.insert(things.begin() + static_cast<long>(destination->item), thing);
                view.insertItemsAtIndexPaths({*destination});
                coordinator.dropItemToItemAtIndexPath(0, *destination);
            }
        });
        if (!from && source_) {
            source_->performBatchUpdates([&] { remove(*source_, thing); });
        }
    }

    protected:
    void viewDidLoad() override {
        ViewController::viewDidLoad();
        view()->setBackgroundColor(Color::systemGroupedBackground());
        const auto self = std::static_pointer_cast<ListDragAndDropDemo>(shared_from_this());
        table_ = std::make_shared<TableView>(TableViewStyle::InsetGrouped);
        table_->registerCell("row", [] { return std::make_shared<TableViewCell>(); });
        table_->setDataSource(self);
        auto layout = std::make_shared<CollectionViewFlowLayout>();
        layout->setItemSize({tileSize, tileSize});
        layout->setMinimumLineSpacing(12);
        layout->setMinimumInteritemSpacing(12);
        layout->setSectionInset({20, 20, 20, 20});
        grid_ = std::make_shared<CollectionView>(layout);
        grid_->registerCell("tile", [] { return std::make_shared<TileCell>(); });
        grid_->setDataSource(self);
        grid_->setBackgroundColor(Color::clear());
        for (const std::shared_ptr<CollectionView> &list :
             {std::static_pointer_cast<CollectionView>(table_), grid_}) {
            list->setDragDelegate(self);
            list->setDropDelegate(self);
            view()->addSubview(list);
        }
    }

    void viewDidLayoutSubviews() override {
        const auto safe = view()->safeAreaInsets();
        const auto size = view()->bounds().size;
        const double width = size.width - safe.left - safe.right;
        const double height = size.height - safe.top;
        // Side by side where they fit.
        const bool wide = width > 560;
        const lightmorph::Size part{wide ? width / 2 : width, wide ? height : height / 2};
        table_->setFrame({safe.left, safe.top, part.width, part.height});
        grid_->setFrame(
            {safe.left + (wide ? part.width : 0),
             safe.top + (wide ? 0 : part.height),
             part.width,
             part.height}
        );
    }

    private:
    static constexpr double tileSize = 72;

    static ListContentConfiguration contentOf(const Thing &thing) {
        auto content =
            thing.count ? ListContentConfiguration::subtitleCell() : ListContentConfiguration::cell();
        content.text = thing.name;
        content.image = Image::systemNamed(thing.symbol, ImageSymbolConfiguration::withPointSize(18));
        content.imageProperties.tintColor = thing.color;
        if (thing.count) {
            content.secondaryText = std::to_string(*thing.count) + (*thing.count == 1 ? " item" : " items");
        }
        return content;
    }

    std::vector<Thing> &thingsOf(const CollectionView &view) {
        return &view == grid_.get() ? tiles_ : rows_;
    }

    void remove(CollectionView &view, const Thing &thing) {
        auto &things = thingsOf(view);
        const auto found = std::ranges::find(things, thing.name, &Thing::name);
        if (found != things.end()) {
            view.deleteItemsAtIndexPaths({{0, static_cast<size_t>(found - things.begin())}});
            things.erase(found);
        }
    }

    std::vector<Thing> rows_{
        {"Archive", "archivebox", Color::systemGray(), 0},
        {"Hearts", "heart.fill", Color::systemRed()},
        {"Stars", "star.fill", Color::systemOrange()},
        {"Bookmarks", "bookmark", Color::systemBlue()},
        {"Flags", "flag", Color::systemGreen()},
        {"People", "person.2.fill", Color::systemPurple()},
        {"Ideas", "lightbulb.fill", Color::systemYellow()},
    };
    std::vector<Thing> tiles_{
        {"Photos", "photo", Color::systemPink()},
        {"Notes", "doc", Color::systemTeal()},
        {"Clock", "clock", Color::systemIndigo()},
        {"Calendar", "calendar", Color::systemRed()},
        {"Wi-Fi", "wifi", Color::systemBlue()},
    };
    std::shared_ptr<TableView> table_;
    std::shared_ptr<CollectionView> grid_;
    CollectionView *source_ = nullptr;
};
} // namespace

std::shared_ptr<ViewController> makeListDragAndDropDemo() {
    return std::make_shared<ListDragAndDropDemo>();
}
