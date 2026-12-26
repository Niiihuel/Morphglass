//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Views/CollectionViewListCell/Internal/AccessoryView.h"
#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Controllers/CollectionViewController/CollectionViewController.h"
#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/TableView/TableView.h"
#include <iostream>
#include <numbers>

namespace {
using namespace morphglass;
using namespace morphglass::testing;

class Rows final : public TableViewDataSource {
    public:
    size_t numberOfRowsInSection(TableView &, size_t) override {
        return 5;
    }

    std::shared_ptr<TableViewCell>
    cellForRowAtIndexPath(TableView &table, const IndexPath &indexPath) override {
        return table.dequeueReusableCell("row", indexPath);
    }
};

// The table is the view of its controller, which a navigation controller insets.
class Page final : public ViewController {
    public:
    std::shared_ptr<TableView> table = std::make_shared<TableView>();
    std::shared_ptr<Rows> rows = std::make_shared<Rows>();

    protected:
    void loadView() override {
        table->registerCell("row", [] { return std::make_shared<TableViewCell>(); });
        table->setRowHeight(44);
        table->setDataSource(rows);
        setView(table);
    }
};

void changingDirection() {
    ComponentScene scene({600, 600});
    const auto page = std::make_shared<Page>();
    const auto navigation = std::make_shared<NavigationController>();
    navigation->pushViewController(page, false);
    // A sidebar on the right.
    navigation->setAdditionalSafeAreaInsets({0, 0, 0, 200});
    scene.window->setRootViewController(navigation);
    scene.advance(0.2);
    const auto cell = page->table->cellForRowAtIndexPath({0, 0});
    require(cell && !cell->isRenderedHorizontallyFlipped(), "The first cell is mirrored");

    TraitCollection traits;
    traits.layoutDirection = TraitEnvironmentLayoutDirection::RightToLeft;
    scene.window->setTraitOverrides(traits);
    scene.advance(0.2);
    require(page->table->flipsHorizontalAxis(), "The list does not mirror its layout");
    require(
        !page->table->cellForRowAtIndexPath({0, 0})->isRenderedHorizontallyFlipped(),
        "A cell shows a mirrored text"
    );
    // In its own space the list begins at the right.
    require(
        page->table->safeAreaInsets().left == 200 && page->table->safeAreaInsets().right == 0,
        "The safe area is not mirrored"
    );

    scene.window->setTraitOverrides({});
    scene.advance(0.2);
    require(
        !page->table->cellForRowAtIndexPath({0, 0})->isRenderedHorizontallyFlipped(), "A cell stays mirrored"
    );
    require(page->table->safeAreaInsets().right == 200, "The safe area stays mirrored");
}

// The arrow of an open row points down in both directions, also when the direction changes while it is open.
void openArrow() {
    ComponentScene scene;
    const auto accessory =
        std::make_shared<detail::list::AccessoryView>(CellAccessory::outlineDisclosure());
    scene.window->addSubview(accessory);
    accessory->configure();
    accessory->setExpanded(true);
    const auto turned = [&] {
        const auto quarter = lightmorph::Transform3D::rotation(std::numbers::pi / 2, 0, 0, 1);
        return accessory->subviews().front()->transform() == quarter;
    };
    require(turned(), "The arrow of an open row does not turn");
    TraitCollection traits;
    traits.layoutDirection = TraitEnvironmentLayoutDirection::RightToLeft;
    scene.window->setTraitOverrides(traits);
    scene.advance(0.2);
    require(!turned(), "The arrow of an open row points up from right to left");
}

// Natural alignment follows the direction of the interface.
void naturalAlignment() {
    ComponentScene scene;
    auto natural = std::make_shared<Label>();
    natural->setText("I");
    natural->setFrame({0, 0, 100, 20});
    scene.window->addSubview(natural);
    const auto inkedAtTheRight = [&] {
        natural->layoutIfNeeded();
        std::vector<uint8_t> pixels;
        std::dynamic_pointer_cast<lightmorph::ImageContent>(natural->layer()->content())
            ->copyPixels(100, 20, pixels);
        double left = 0;
        double right = 0;
        for (size_t index = 0; index < pixels.size() / 4; ++index) {
            (index % 100 < 50 ? left : right) += pixels[index * 4 + 3];
        }
        require((left > 0) != (right > 0), "A letter is drawn on both sides of its label");
        return right > 0;
    };
    require(!inkedAtTheRight(), "Natural text starts at the left");
    natural->setSemanticContentAttribute(SemanticContentAttribute::ForceRightToLeft);
    require(inkedAtTheRight(), "Natural text does not start at the right of a right-to-left label");
    natural->setSemanticContentAttribute(SemanticContentAttribute::Unspecified);
    require(!inkedAtTheRight(), "Natural text stays at the right");
}
} // namespace

int main() {
    try {
        changingDirection();
        naturalAlignment();
        openArrow();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
