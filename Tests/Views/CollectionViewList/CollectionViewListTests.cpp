//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Views/CollectionViewList/Internal/ListBackgroundView.h"
#include "Source/Views/CollectionViewList/Internal/ListSeparatorView.h"
#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Views/CollectionView/CollectionView.h"
#include "Morphglass/Views/CollectionViewCompositionalLayout/CollectionViewCompositionalLayout.h"
#include "Morphglass/Views/CollectionViewListCell/CollectionViewListCell.h"
#include "Morphglass/Views/Label/Label.h"
#include <iostream>

using namespace morphglass;
using namespace morphglass::testing;

namespace {
using Appearance = CollectionLayoutListAppearance;

struct Rows final : CollectionViewDataSource {
    size_t numberOfItemsInSection(CollectionView &, size_t) override {
        return 3;
    }

    std::shared_ptr<CollectionViewCell>
    cellForItemAtIndexPath(CollectionView &view, const IndexPath &indexPath) override {
        const auto cell =
            std::static_pointer_cast<CollectionViewListCell>(view.dequeueReusableCell("cell", indexPath));
        auto content = ListContentConfiguration::cell();
        content.text = "Row " + std::to_string(indexPath.item);
        cell->setContentConfiguration(std::make_shared<ListContentConfiguration>(content));
        cell->setAccessories({CellAccessory::deletion(), CellAccessory::reorder()});
        return cell;
    }
};

struct Stage : ComponentScene {
    std::shared_ptr<Rows> rows = std::make_shared<Rows>();
    std::shared_ptr<CollectionView> list;

    explicit Stage(Appearance appearance) : ComponentScene({400, 800}) {
        list = std::make_shared<CollectionView>(std::make_shared<CollectionViewCompositionalLayout>(
            [appearance](size_t, const CollectionLayoutEnvironment &environment) {
                return CollectionLayoutSection::list(
                    CollectionLayoutListConfiguration(appearance), environment
                );
            }
        ));
        list->registerCellClass<CollectionViewListCell>("cell");
        list->setDataSource(rows);
        root->view()->addSubview(list);
        list->setFrame({0, 0, 400, 800});
        advance(0.1);
    }

    double leading(const std::shared_ptr<View> &view) const {
        return view->superview()->convertPointToView(view->center(), window)->x -
               view->bounds().size.width / 2;
    }

    std::shared_ptr<View> find(const std::function<bool(const View &)> &matches) const {
        std::vector<std::shared_ptr<View>> pending{list};
        for (size_t index = 0; index < pending.size(); ++index) {
            if (matches(*pending[index])) {
                return pending[index];
            }
            for (const auto &child : pending[index]->subviews()) {
                pending.push_back(child);
            }
        }
        require(false, "The view is in the list");
        return nullptr;
    }

    double text() const {
        return leading(find([](const View &view) {
            const auto *label = dynamic_cast<const Label *>(&view);
            return label && label->text() == "Row 0";
        }));
    }

    // Of the line below the first row.
    double separator() const {
        return leading(find([](const View &view) {
            return dynamic_cast<const detail::list::ListSeparatorView *>(&view) && view.alpha() > 0 &&
                   !view.isHidden();
        }));
    }
};

void separatorsFollowTheText() {
    Stage stage(Appearance::InsetGrouped);
    const double rest = stage.text();
    require(near(stage.separator(), rest, 0.5), "They start at the text");
    View::animate(0.3, [&] { stage.list->setEditing(true); });
    stage.advance(1);
    require(stage.text() > rest + 30, "The minus takes its room");
    require(near(stage.separator(), stage.text(), 0.5), "The separators too");
    stage.list->setEditing(false);
    stage.advance(1);
    require(near(stage.text(), rest) && near(stage.separator(), rest, 0.5), "And back");
}

// However far the rows are inset, so that nothing of it changes with the safe area.
void backgroundsSpanTheList() {
    Stage stage(Appearance::InsetGrouped);
    stage.list->setContentInset({0, 120, 0, 0});
    stage.advance(0.1);
    const auto background = stage.find([](const View &view) {
        return dynamic_cast<const detail::list::ListBackgroundView *>(&view) != nullptr;
    });
    require(near(stage.leading(background), 0), "The background leaves the list");
}

// The size of a view that only has the one it was given, when the accessories change in an animation.
void accessoriesKeepTheirSize() {
    ComponentScene f;
    const auto cell = std::make_shared<CollectionViewListCell>();
    cell->setFrame({0, 0, 300, 44});
    f.root->view()->addSubview(cell);
    const auto badge = [](double width) {
        auto view = std::make_shared<View>();
        view->setBounds({0, 0, width, 20});
        return view;
    };
    const auto set = [&](const std::shared_ptr<View> &view) {
        cell->setAccessories({CellAccessory::customView(view, CellAccessoryPlacement::Trailing)});
    };
    const auto first = badge(20);
    set(first);
    f.advance(0.1);
    const auto second = badge(60);
    View::animate(0.3, [&] {
        set(second);
        cell->layoutIfNeeded();
    });
    f.advance(0.1);
    cell->setNeedsLayout();
    f.advance(1);
    require(near(second->bounds().size.width, 60), "An accessory takes a size on the way of an animation");
    View::animate(0.3, [&] {
        set(second);
        second->setBounds({0, 0, 90, 20});
        cell->setNeedsLayout();
        cell->layoutIfNeeded();
    });
    f.advance(0.1);
    cell->setNeedsLayout();
    f.advance(1);
    require(near(second->bounds().size.width, 90), "An accessory that grows stops on the way");
    const auto room = second->superview();
    cell->setAccessories(
        {CellAccessory::checkmark(), CellAccessory::customView(second, CellAccessoryPlacement::Trailing)}
    );
    require(second->superview() == room, "An accessory that stays is taken away");
}

// The button of a row does what it is for, and the row is not chosen with it.
void accessoriesKeepTheirPress() {
    Stage stage(Appearance::InsetGrouped);
    const auto cell =
        std::static_pointer_cast<CollectionViewListCell>(stage.list->cellForItemAtIndexPath({0, 1}));
    int presses = 0;
    cell->setAccessories({CellAccessory::detail([&] { ++presses; })});
    stage.advance(0.1);
    const auto size = cell->bounds().size;
    const auto press = [&](double x) {
        stage.tap(*cell->convertPointToView({x, size.height / 2}, stage.window));
        stage.advance(0.5);
        return stage.list->indexPathsForSelectedItems().size();
    };
    require(press(size.width - 28) == 0 && presses == 1, "The button of a row chooses it");
    require(press(size.width / 3) == 1 && presses == 1, "A row with a button is not chosen");
}
} // namespace

int main() {
    try {
        separatorsFollowTheText();
        backgroundsSpanTheList();
        accessoriesKeepTheirSize();
        accessoriesKeepTheirPress();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
