//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Views/DisclosureGroup/DisclosureGroup.h"
#include "Morphglass/Views/GroupBox/GroupBox.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/StackView/StackView.h"
#include <vector>

namespace {
// Gives its content the height that it asks for, as a list or a page does.
struct Holder final : morphglass::View {
    static std::shared_ptr<Holder> create(std::shared_ptr<morphglass::View> content) {
        auto holder = std::make_shared<Holder>();
        holder->addSubview(std::move(content));
        return holder;
    }

    void layoutSubviews() override {
        const auto content = subviews().front();
        const double width = bounds().size.width;
        content->setFrame({0, 0, width, content->sizeThatFits({width, 1e9}).height});
    }

    void subviewIntrinsicContentSizeDidChange(morphglass::View &) override {
        setNeedsLayout();
    }
};

std::shared_ptr<morphglass::Label> makeLabel(const char *text) {
    auto label = std::make_shared<morphglass::Label>();
    label->setText(text);
    return label;
}

// Opened and closed again and again before it ends, everything keeps its place: what is below never covers
// the content, and what does not change size keeps the one it has.
void keepsUpWithSeveralTaps() {
    using namespace morphglass;
    using namespace morphglass::testing;
    ComponentScene f;
    const auto content = makeLabel("Content");
    const auto group = DisclosureGroup::create("Group", content);
    const auto below = makeLabel("Below");
    const auto column = [](std::vector<std::shared_ptr<View>> views) {
        const auto stack = StackView::create(std::move(views));
        stack->setAxis(Axis::Vertical);
        stack->setAlignment(StackViewAlignment::Fill);
        stack->setSpacing(8);
        return stack;
    };
    const auto box = GroupBox::create("Box", column({group, below}));
    const auto other = GroupBox::create("", makeLabel("Other"));
    const auto page = Holder::create(column({box, other}));
    page->setFrame({20, 100, 300, 500});
    f.root->view()->addSubview(page);
    f.advance(0.1);
    const double height = other->bounds().size.height;
    const auto top = [&](const std::shared_ptr<View> &view) {
        return view->convertPointToView(lightmorph::Point{0, view->bounds().origin.y}, f.window).value().y;
    };
    const auto bottom = [&](const std::shared_ptr<View> &view) {
        return top(view) + view->bounds().size.height;
    };
    const auto clip = content->superview();
    for (int tap = 0; tap < 9; ++tap) {
        f.tap(f.centerOf(group->labelView()));
        for (int frame = 0; frame < (tap == 8 ? 120 : 5 + tap % 3 * 4); ++frame) {
            f.advance(1.0 / 60);
            require(near(other->bounds().size.height, height, 0.5), "What does not change is squeezed");
            require(top(other) >= bottom(box) + 7, "A box covers the one above it");
            require(clip->isHidden() || top(below) >= bottom(clip) - 0.5, "The content is covered");
            require(bottom(below) <= bottom(box) + 0.5, "The box does not hold what is in it");
        }
    }
    require(group->isExpanded() && near(clip->alpha(), 1), "It does not end open");
}
} // namespace

int main() {
    keepsUpWithSeveralTaps();
    using namespace morphglass;
    using namespace morphglass::testing;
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
