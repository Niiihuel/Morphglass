//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Views/CollectionViewCompositionalLayout/Internal/CompositionalLayoutSolver.h"
#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Animation/ViewAnimation/ViewAnimation.h"
#include "Morphglass/Views/CollectionViewCompositionalLayout/CollectionViewCompositionalLayout.h"
#include "Morphglass/Views/ContentConfiguration/HostingConfiguration.h"
#include "Morphglass/Views/TableView/TableView.h"
#include <iostream>

namespace {
using namespace morphglass;
using namespace morphglass::testing;

class Growing final : public View {
    public:
    void setHeight(double height) {
        height_ = height;
        invalidateIntrinsicContentSize();
    }

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override {
        return {size.width, height_};
    }

    private:
    double height_ = 60;
};

class Rows final : public TableViewDataSource {
    public:
    std::shared_ptr<Growing> view = std::make_shared<Growing>();

    size_t numberOfRowsInSection(TableView &, size_t) override {
        return 4;
    }

    std::shared_ptr<TableViewCell>
    cellForRowAtIndexPath(TableView &table, const IndexPath &indexPath) override {
        const auto cell = table.dequeueReusableCell("row", indexPath);
        HostingConfiguration content(
            indexPath.item == 1 ? std::static_pointer_cast<View>(view) : std::make_shared<Growing>()
        );
        content.verticalMargin = 0;
        cell->setContentConfiguration(std::make_shared<HostingConfiguration>(content));
        return cell;
    }
};

void growing() {
    ComponentScene f;
    auto rows = std::make_shared<Rows>();
    auto table = std::make_shared<TableView>();
    table->registerCell("row", [] { return std::make_shared<TableViewCell>(); });
    table->setDataSource(rows);
    table->setFrame({0, 0, 400, 800});
    f.root->view()->addSubview(table);
    f.advance(0.2);
    const auto height = [&](size_t row) {
        return table->cellForRowAtIndexPath({0, row})->bounds().size.height;
    };
    const auto top = [&](size_t row) {
        return table->cellForRowAtIndexPath({0, row})->center().y - height(row) / 2;
    };
    require(near(height(1), 60, 1), "The row is not as tall as its content");
    const double below = top(2);
    rows->view->setHeight(140);
    f.advance(0.1);
    require(near(height(1), 140, 1) && near(top(2), below + 80, 1), "The row does not grow with its content");

    // In an animation the rows around it move.
    View::animate(0.4, [&] {
        rows->view->setHeight(20);
        table->layoutIfNeeded();
    });
    f.advance(0.2);
    require(top(2) > below - 30 && top(2) < below + 70, "The rows below jump");
    f.advance(0.5);
    require(near(top(2), below - 60 + height(1), 1) && height(1) < 60, "The row does not shrink");

    table->setSelfSizingInvalidation(false);
    const double kept = height(1);
    rows->view->setHeight(200);
    f.advance(0.1);
    require(height(1) == kept, "The row follows its content when it should not");
}

class Squares final : public CollectionViewDataSource {
    public:
    size_t numberOfItemsInSection(CollectionView &, size_t) override {
        return 20;
    }

    std::shared_ptr<CollectionViewCell>
    cellForItemAtIndexPath(CollectionView &view, const IndexPath &indexPath) override {
        return view.dequeueReusableCell("square", indexPath);
    }
};

// A sidebar pushes a scrolled row: what appears at its start slides in with the rest, over none of it.
void slidingIn() {
    ComponentScene f;
    const auto inset = std::make_shared<double>(0);
    const auto layout = std::make_shared<CollectionViewCompositionalLayout>(
        [inset](size_t, const CollectionLayoutEnvironment &) {
            const CollectionLayoutSize size{
                CollectionLayoutDimension::absolute(100), CollectionLayoutDimension::absolute(100)
            };
            const auto item = CollectionLayoutItem::make(size);
            const auto section =
                CollectionLayoutSection::make(CollectionLayoutGroup::horizontal(size, {item}));
            section->setOrthogonalScrollingBehavior(
                CollectionLayoutSectionOrthogonalScrollingBehavior::Continuous
            );
            section->setContentInsets({0, *inset, 0, 0});
            return section;
        }
    );
    const auto squares = std::make_shared<Squares>();
    const auto view = std::make_shared<CollectionView>(layout);
    view->registerCell("square", [] { return std::make_shared<CollectionViewCell>(); });
    view->setDataSource(squares);
    view->setFrame({0, 0, 400, 200});
    f.root->view()->addSubview(view);
    f.advance(0.2);
    for (const auto &child : view->subviews()) {
        if (const auto row = std::dynamic_pointer_cast<ScrollView>(child)) {
            row->setContentOffset({800, row->contentOffset().y});
        }
    }
    f.advance(0.2);
    require(!view->cellForItemAtIndexPath({0, 7}), "The row is not scrolled");
    View::animate(0.4, [&] {
        *inset = 250;
        layout->invalidateLayout();
        view->layoutIfNeeded();
    });
    const auto appeared = view->cellForItemAtIndexPath({0, 7});
    const auto next = view->cellForItemAtIndexPath({0, 8});
    require(appeared && next, "Nothing appears at the start of the row");
    for (int frame = 0; frame < 6; ++frame) {
        const double gap = next->center().x - appeared->center().x;
        require(near(gap, 100, 1), "A cell that appears lands over its neighbour");
        f.advance(0.05);
    }
}

// Rows that appear in an animation have their size at once: they do not grow to it.
void appearing() {
    ComponentScene f;
    auto rows = std::make_shared<Rows>();
    auto table = std::make_shared<TableView>(TableViewStyle::InsetGrouped);
    table->registerCell("row", [] { return std::make_shared<TableViewCell>(); });
    table->setDataSource(rows);
    table->setFrame({0, 0, 400, 800});
    f.root->view()->addSubview(table);
    f.advance(0.2);
    View::animate(0.4, [&] {
        table->reloadData();
        table->layoutIfNeeded();
    });
    for (int frame = 0; frame < 4; ++frame) {
        double bottom = 0;
        for (size_t row = 0; row < 4; ++row) {
            const auto cell = table->cellForRowAtIndexPath({0, row});
            const double height = cell->bounds().size.height;
            require(near(height, 60, 1), "A row grows to its size as it appears");
            const auto background = cell->backgroundView();
            require(
                background && near(background->bounds().size.height, 60, 1) &&
                    near(background->subviews().front()->bounds().size.height, 60, 1),
                "The background of a row grows as it appears"
            );
            require(
                row == 0 || near(cell->center().y - height / 2, bottom, 1), "There is a gap between two rows"
            );
            bottom = cell->center().y + height / 2;
        }
        f.advance(0.05);
    }
}

// As tall as its text needs in the width it has.
class Wrapping final : public View {
    public:
    lightmorph::Size sizeThatFits(lightmorph::Size size) const override {
        return {size.width, std::ceil(20000 / std::max(1.0, size.width))};
    }
};

class CountingCell final : public TableViewCell {
    public:
    static inline size_t asked = 0;

    std::shared_ptr<CollectionViewLayoutAttributes> preferredLayoutAttributesFittingAttributes(
        const std::shared_ptr<CollectionViewLayoutAttributes> &attributes
    ) override {
        ++asked;
        return TableViewCell::preferredLayoutAttributesFittingAttributes(attributes);
    }
};

class WrappingRows final : public TableViewDataSource {
    public:
    size_t numberOfRowsInSection(TableView &, size_t) override {
        return 40;
    }

    std::shared_ptr<TableViewCell>
    cellForRowAtIndexPath(TableView &table, const IndexPath &indexPath) override {
        const auto cell = table.dequeueReusableCell("row", indexPath);
        HostingConfiguration content(std::make_shared<Wrapping>());
        content.verticalMargin = 0;
        cell->setContentConfiguration(std::make_shared<HostingConfiguration>(content));
        return cell;
    }
};

// A list that is laid out in the animation of its width goes to that width once: it is not laid out again for
// each one it is seen with, and nothing of those stays.
void resizing() {
    ComponentScene f({1000, 700});
    const auto rows = std::make_shared<WrappingRows>();
    const auto table = std::make_shared<TableView>();
    table->registerCell("row", [] { return std::make_shared<CountingCell>(); });
    table->setDataSource(rows);
    table->setFrame({0, 0, 1000, 700});
    f.root->view()->addSubview(table);
    f.advance(0.2);
    for (const double width : {500.0, 1000.0, 400.0}) {
        View::animateSpring(0.35, 0, 0, 0, {}, [&] {
            table->setFrame({1000 - width, 0, width, 700});
            table->layoutIfNeeded();
        });
        f.advance();
        const size_t asked = CountingCell::asked;
        for (int frame = 0; frame < 10; ++frame) {
            f.advance();
        }
        require(CountingCell::asked == asked, "The rows are measured again in every frame of an animation");
        f.advance(2);
        double bottom = 0;
        for (size_t row = 0; row < 40; ++row) {
            const auto cell = table->cellForRowAtIndexPath({0, row});
            if (!cell) {
                require(bottom >= 700, "Rows are missing at the end of the list");
                break;
            }
            const auto size = cell->bounds().size;
            require(near(size.width, width, 1), "A row keeps the width of before");
            require(near(cell->center().y - size.height / 2, bottom, 1), "There is a gap between two rows");
            bottom = cell->center().y + size.height / 2;
        }
        for (const auto &view : table->subviews()) {
            const auto cell = std::dynamic_pointer_cast<TableViewCell>(view);
            require(!cell || cell->isHidden() || near(cell->bounds().size.width, width, 1), "A row stays");
        }
    }
}

} // namespace

// Sizes that change are solved into the same places as if everything were solved again.
void solvingWhatChanged() {
    using namespace morphglass::detail::compositionalLayout;
    using Dimension = CollectionLayoutDimension;
    const auto section = [](bool wraps) {
        const CollectionLayoutSize size{
            wraps ? Dimension::estimated(90) : Dimension::fractionalWidth(1), Dimension::estimated(40)
        };
        const auto item = CollectionLayoutItem::make(size);
        const CollectionLayoutSize whole{Dimension::fractionalWidth(1), Dimension::estimated(40)};
        const auto section = CollectionLayoutSection::make(
            wraps ? CollectionLayoutGroup::horizontal(whole, {item})
                  : CollectionLayoutGroup::vertical(whole, {item})
        );
        section->setInterGroupSpacing(3);
        section->setBoundarySupplementaryItems({CollectionLayoutBoundarySupplementaryItem::make(
            {Dimension::fractionalWidth(1), Dimension::estimated(30)}, "header", RectAlignment::Top
        )});
        return section;
    };
    std::map<IndexPath, lightmorph::Size> items;
    std::map<size_t, lightmorph::Size> headers;
    LayoutSolveInput input;
    input.containerSize = {400, 800};
    input.sections = {section(false), section(true), section(false)};
    input.itemCounts = {40, 60, 5};
    input.preferredItemSize = [&](const IndexPath &indexPath) {
        const auto found = items.find(indexPath);
        return found == items.end() ? std::nullopt : std::optional(found->second);
    };
    input.preferredSupplementarySize = [&](const std::string &, const IndexPath &indexPath) {
        const auto found = headers.find(indexPath.section);
        return found == headers.end() ? std::nullopt : std::optional(found->second);
    };
    CompositionalLayoutSolver solver;
    solver.solve(input);
    unsigned random = 7;
    const auto next = [&](unsigned count) {
        random = random * 1103515245 + 12345;
        return (random >> 16) % count;
    };
    bool rowsChangedLength = false;
    for (int round = 0; round < 60; ++round) {
        CompositionalLayoutSolver::ResizedItems resized;
        for (unsigned change = next(4) + 1; change > 0; --change) {
            const size_t index = next(3);
            if (next(5) == 0) {
                headers[index] = {400, 20.0 + next(40)};
                resized.try_emplace(index);
                continue;
            }
            const IndexPath item{index, next(static_cast<unsigned>(input.itemCounts[index]))};
            items[item] = {index == 1 ? 30.0 + next(250) : 400.0, 20.0 + next(60)};
            resized[index].insert(item.item);
        }
        const auto before = solver.item({1, 59})->frame;
        solver.solveAgain(resized);
        rowsChangedLength = rowsChangedLength || solver.item({1, 59})->frame.origin.x != before.origin.x;
        CompositionalLayoutSolver whole;
        whole.solve(input);
        // Rows measured at their estimated size solve one by one what the unmeasured ones share.
        auto apart = input;
        apart.preferredItemSize = [&](const IndexPath &indexPath) {
            const auto found = items.find(indexPath);
            return std::optional(found == items.end() ? lightmorph::Size{90, 40} : found->second);
        };
        CompositionalLayoutSolver separate;
        separate.solve(apart);
        require(solver.contentSize() == whole.contentSize(), "The content has another size");
        require(separate.contentSize() == whole.contentSize(), "The shared rows have another size");
        for (size_t index = 0; index < 3; ++index) {
            require(
                solver.supplementary("header", {index, 0})->frame ==
                    whole.supplementary("header", {index, 0})->frame,
                "A header is elsewhere"
            );
            for (size_t item = 0; item < input.itemCounts[index]; ++item) {
                require(
                    solver.item({index, item})->frame == whole.item({index, item})->frame,
                    "An item is elsewhere"
                );
                require(
                    separate.item({index, item})->frame == whole.item({index, item})->frame,
                    "A shared row is elsewhere"
                );
            }
        }
    }
    require(rowsChangedLength, "No item went to another row");
}

class Cards final : public CollectionViewDataSource {
    public:
    size_t numberOfItemsInSection(CollectionView &, size_t) override {
        return 5;
    }

    std::shared_ptr<CollectionViewCell>
    cellForItemAtIndexPath(CollectionView &view, const IndexPath &indexPath) override {
        return view.dequeueReusableCell("card", indexPath);
    }
};

// The cards shrink as they leave the center, and the first one stays there when the width changes.
void centering() {
    using Dimension = CollectionLayoutDimension;
    ComponentScene f({1000, 700});
    const auto item =
        CollectionLayoutItem::make({Dimension::fractionalWidth(1), Dimension::fractionalHeight(1)});
    const auto section = CollectionLayoutSection::make(
        CollectionLayoutGroup::horizontal({Dimension::fractionalWidth(0.8), Dimension::absolute(150)}, {item})
    );
    section->setOrthogonalScrollingBehavior(
        CollectionLayoutSectionOrthogonalScrollingBehavior::GroupPagingCentered
    );
    section->setVisibleItemsInvalidationHandler([](std::vector<CollectionLayoutVisibleItem> &items,
                                                   lightmorph::Point offset,
                                                   const auto &environment) {
        const double width = environment.container.contentSize.width;
        for (auto &item : items) {
            const double scale = 1 - std::abs(item.center().x - offset.x - width / 2) / width / 4;
            item.setTransform3D(lightmorph::Transform3D::scale(scale, scale));
        }
    });
    const auto cards = std::make_shared<Cards>();
    const auto view =
        std::make_shared<CollectionView>(std::make_shared<CollectionViewCompositionalLayout>(section));
    view->registerCell("card", [] { return std::make_shared<CollectionViewCell>(); });
    view->setDataSource(cards);
    f.root->view()->addSubview(view);
    for (const double width : {1000.0, 720.0, 1000.0}) {
        view->setFrame({0, 0, width, 700});
        f.advance(0.1);
        const double scale = view->cellForItemAtIndexPath({0, 0})->layer()->transform().m11;
        require(near(scale, 1, 0.001), "The first card is not whole: " + std::to_string(scale));
    }
}

int main() {
    try {
        solvingWhatChanged();
        growing();
        appearing();
        slidingIn();
        resizing();
        centering();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
