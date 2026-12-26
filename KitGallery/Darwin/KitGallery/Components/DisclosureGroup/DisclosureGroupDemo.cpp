//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/DisclosureGroup/DisclosureGroupDemo.h"
#include "Morphglass/Views/DisclosureGroup/DisclosureGroup.h"
#include "Morphglass/Views/GroupBox/GroupBox.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/StackView/StackView.h"
#include "Morphglass/Views/Switch/Switch.h"

using namespace morphglass;

namespace {
std::shared_ptr<Label> text(const char *text, bool secondary = false) {
    auto label = std::make_shared<Label>();
    label->setText(text);
    label->setNumberOfLines(0);
    if (secondary) {
        label->setTextColor(Color::secondaryLabel());
    }
    return label;
}

std::shared_ptr<StackView> column(const std::vector<std::shared_ptr<View>> &views) {
    auto stack = StackView::create(views);
    stack->setAxis(Axis::Vertical);
    stack->setSpacing(12);
    return stack;
}

std::shared_ptr<View> option(const char *title, bool on) {
    auto toggle = std::make_shared<Switch>();
    toggle->setOn(on);
    auto row = StackView::create({text(title), toggle});
    row->setAlignment(StackViewAlignment::Center);
    row->setSpacing(8);
    return row;
}

// Boxes one below the other at their own heights.
class Boxes final : public View {
    public:
    explicit Boxes(std::shared_ptr<View> stack) : stack_(std::move(stack)) {}

    void install() {
        // The boxes stand out from a plain background.
        setBackgroundColor(Color::systemBackground());
        addSubview(stack_);
    }

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        const double width = std::max(0.0, bounds().size.width - 32);
        stack_->setFrame({16, 16, width, stack_->sizeThatFits({width, 1e9}).height});
    }

    void subviewIntrinsicContentSizeDidChange(View &) override {
        setNeedsLayout();
    }

    private:
    std::shared_ptr<View> stack_;
};
} // namespace

std::vector<GallerySection> disclosureGroupDemoSections() {
    const auto advanced = DisclosureGroup::create(
        "Advanced", column({option("Low Data Mode", false), option("Private Relay", true)})
    );
    const auto network = DisclosureGroup::create(
        "Network", column({option("Wi-Fi", true), option("Bluetooth", true), advanced})
    );
    network->setExpanded(true);
    const auto about = DisclosureGroup::create(
        "About This Kit",
        text("A disclosure group hides its content until it is needed, and the views below follow it.", true)
    );
    auto boxes = std::make_shared<Boxes>(column(
        {GroupBox::create("Settings", column({network, about})),
         GroupBox::create("", text("A group box needs no title.", true))}
    ));
    boxes->install();
    return {{"Group Boxes", {GalleryRow::card(boxes, 460)}, "Touch a label to open or close its group."}};
}
