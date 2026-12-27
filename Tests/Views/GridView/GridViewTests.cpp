//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Views/GridView/GridView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/LabeledContent/LabeledContent.h"
#include "Morphglass/Views/ViewThatFits/ViewThatFits.h"

namespace {
using namespace morphglass;

// As big as it is told, or as the room it is offered.
class Block final : public View {
    public:
    explicit Block(lightmorph::Size size) : size_(size) {}

    lightmorph::Size sizeThatFits(lightmorph::Size offered) const override {
        return {size_.width > 0 ? size_.width : offered.width, size_.height};
    }

    private:
    lightmorph::Size size_;
};

std::shared_ptr<View> block(double width, double height) {
    return std::make_shared<Block>(lightmorph::Size{width, height});
}

double leading(const std::shared_ptr<View> &view) {
    return view->center().x - view->bounds().size.width / 2;
}

double top(const std::shared_ptr<View> &view) {
    return view->center().y - view->bounds().size.height / 2;
}
} // namespace

int main() {
    using namespace morphglass::testing;
    ComponentScene f;
    const auto small = block(20, 10);
    const auto wide = block(60, 30);
    const auto flexible = block(0, 20);
    const auto third = block(40, 20);
    const auto grid = GridView::create({{small, flexible}, {wide, third}});
    require(grid->numberOfRows() == 2 && grid->numberOfColumns() == 2, "Two by two");
    const auto fitted = grid->sizeThatFits({0, 0});
    require(near(fitted.width, 108) && near(fitted.height, 58), "As wide as the widest cell of each column");
    grid->setFrame({0, 0, 208, 58});
    f.root->view()->addSubview(grid);
    f.advance();
    require(near(leading(small), 20) && near(top(small), 5), "Cells are centered in their column and row");
    require(
        near(leading(flexible), 68) && near(flexible->bounds().size.width, 140),
        "The rest is for the flexible"
    );
    grid->setAlignment(GridHorizontalAlignment::Leading, GridVerticalAlignment::Bottom);
    grid->setColumnAlignment(1, GridHorizontalAlignment::Trailing);
    f.advance();
    require(near(leading(small), 0) && near(top(small), 10), "Or where they are told");
    require(near(leading(third), 168), "Each column may have its own place");
    grid->setSemanticContentAttribute(SemanticContentAttribute::ForceRightToLeft);
    f.advance();
    require(near(leading(wide), 148) && near(leading(third), 0), "Right to left, columns start at the right");
    grid->setSemanticContentAttribute(SemanticContentAttribute::Unspecified);
    const auto line = block(0, 1);
    grid->addRow(line);
    f.advance();
    require(near(line->bounds().size.width, 208), "A lone view goes across the columns");

    const auto narrow = GridView::create({{block(100, 10), block(40, 10), block(200, 10)}});
    narrow->setSpacing(0, 0);
    narrow->setFrame({0, 100, 200, 10});
    f.root->view()->addSubview(narrow);
    f.advance();
    const auto &cells = narrow->subviews();
    require(
        near(cells[0]->bounds().size.width, 80) && near(cells[1]->bounds().size.width, 40) &&
            near(cells[2]->bounds().size.width, 80),
        "The widest columns give way first"
    );

    const auto large = block(200, 20);
    const auto compact = block(80, 20);
    const auto fits = ViewThatFits::create({large, compact});
    fits->setFrame({0, 200, 250, 20});
    f.root->view()->addSubview(fits);
    f.advance();
    require(fits->visibleView() == large && compact->isHidden(), "The first that fits shows");
    require(near(fits->sizeThatFits({100, 0}).width, 80), "It measures as the one that would show");
    fits->setFrame({0, 200, 120, 20});
    f.advance();
    require(fits->visibleView() == compact && large->isHidden(), "With less room, the next one");
    fits->setFrame({0, 200, 40, 20});
    f.advance();
    require(fits->visibleView() == compact, "And the last one when none does");

    const auto labeled = LabeledContent::create("Volume", "80 %");
    labeled->setFrame({0, 300, 300, 24});
    f.root->view()->addSubview(labeled);
    f.advance();
    const auto &value = labeled->contentView();
    require(near(leading(value) + value->bounds().size.width, 300), "The value is at the trailing edge");
    const auto title = labeled->titleLabel();
    require(near(leading(title), 0) && near(title->center().y, value->center().y), "In line with the title");
    const auto line1 = labeled->sizeThatFits({300, 0}).height;
    const auto lines = labeled->sizeThatFits({60, 0}).height;
    require(lines > line1 * 1.5, "Without room for both it goes below");

    const auto picture = block(44, 44);
    labeled->setSubtitle("Of the whole house");
    labeled->setIconView(picture);
    labeled->setFrame({0, 300, 300, 60});
    f.advance();
    require(labeled->sizeThatFits({300, 0}).height == 44, "Its icon is not as large as it says");
    require(
        near(leading(picture), 0) && near(picture->center().y, 30) && leading(title) > 44 &&
            near(leading(value) + value->bounds().size.width, 300),
        "The icon goes before the title, which leaves the value where it was"
    );
    labeled->setIconView(nullptr);
    f.advance();
    require(!picture->superview() && near(leading(title), 0), "It does not leave its room");
}
