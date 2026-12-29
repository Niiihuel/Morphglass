//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/DisclosureGroup/DisclosureGroupDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Stage/GalleryStage.h"
#include "Morphglass/Views/DisclosureGroup/DisclosureGroup.h"
#include "Morphglass/Views/GroupBox/GroupBox.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/StackView/StackView.h"
#include "Morphglass/Views/Switch/Switch.h"

using namespace morphglass;

namespace {
std::shared_ptr<Label> text(const char *text) {
    auto label = std::make_shared<Label>();
    label->setText(text);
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

// A box at its own height, which its groups change.
class Box final : public View {
    public:
    explicit Box(std::shared_ptr<View> content) : content_(std::move(content)) {}

    void install() {
        addSubview(content_);
    }

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        const double width = bounds().size.width;
        content_->setFrame({0, 0, width, content_->sizeThatFits({width, 1e9}).height});
    }

    void subviewIntrinsicContentSizeDidChange(View &) override {
        setNeedsLayout();
    }

    private:
    std::shared_ptr<View> content_;
};
} // namespace

std::shared_ptr<ViewController> makeDisclosureGroupDemo() {
    const auto advanced = DisclosureGroup::create(
        "Advanced", column({option("Low Data Mode", false), option("Private Relay", true)})
    );
    const auto network = DisclosureGroup::create(
        "Network", column({option("Wi-Fi", true), option("Bluetooth", true), advanced})
    );
    network->setExpanded(true);
    auto box = std::make_shared<Box>(GroupBox::create("Settings", network));
    box->install();
    const auto stage = makeGalleryStage({{.content = box, .size = lightmorph::Size{360, 300}}});
    // The box is the color of the page of the others.
    stage->view()->setBackgroundColor(Color::systemBackground());
    return stage;
}
