//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "UiUi/Views/DisclosureGroup/DisclosureGroup.h"
#include "UiUi/Views/GroupBox/GroupBox.h"
#include "UiUi/Views/Label/Label.h"
#include "UiUi/Views/StackView/StackView.h"
#include <vector>

namespace {
std::shared_ptr<uiui::Label> makeLabel(const char *text) {
    auto label = std::make_shared<uiui::Label>();
    label->setText(text);
    return label;
}
} // namespace

int main() {
    using namespace uiui;
    using namespace uiui::testing;
    ComponentScene f;
    const auto inner = DisclosureGroup::create("Inner", makeLabel("Deep"));
    const auto group = DisclosureGroup::create("Outer", inner);
    const auto below = makeLabel("Below");
    const auto stack = StackView::create({group, below});
    stack->setAxis(Axis::Vertical);
    stack->setAlignment(StackViewAlignment::Fill);
    const auto box = GroupBox::create("Box", stack);
    f.root->view()->addSubview(box);
    const auto lay = [&] {
        box->setFrame({20, 100, 300, box->sizeThatFits({300, 0}).height});
        f.advance(0.02);
    };
    lay();
    const double closed = box->bounds().size.height;
    const double start = below->center().y;
    std::vector<bool> told;
    group->setExpansionHandler([&](bool expanded) { told.push_back(expanded); });

    f.tap(f.centerOf(group->labelView()));
    require(group->isExpanded() && told == std::vector{true}, "A tap on the label opens the group");
    lay();
    f.advance(1);
    const double opened = below->center().y;
    require(opened > start + 15, "What is below makes room for the content");
    require(box->sizeThatFits({300, 0}).height > closed + 15, "The box around it grows with it");

    inner->setExpanded(true);
    lay();
    f.advance(1);
    require(told.size() == 1, "The app's own changes are not told");
    require(below->center().y > opened + 15, "A group within grows the one around it");

    // Halfway through, the content is cut rather than drawn over what is below.
    f.tap(f.centerOf(group->labelView()));
    f.advance(0.1);
    require(!inner->isHidden() && inner->superview()->clipsToBounds(), "The content closes behind an edge");
    f.advance(1.5);
    require(inner->superview()->isHidden() && told.back() == false, "A closed group hides its content");
    lay();
    require(near(below->center().y, start, 0.5), "What is below comes back");
    require(!f.scene->hasPendingUpdates(), "The group rests once closed");
}
