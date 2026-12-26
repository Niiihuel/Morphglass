//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/SplitView/SplitViewDemo.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/SplitView/SplitView.h"

using namespace morphglass;

namespace {
// A color with its name in the middle.
class Pane final : public View {
    public:
    static std::shared_ptr<Pane> create(std::string name, Color color) {
        auto pane = std::make_shared<Pane>();
        pane->setBackgroundColor(color.withAlphaComponent(0.18));
        pane->label_ = std::make_shared<Label>();
        pane->label_->setText(std::move(name));
        pane->label_->setFont(Font::systemFont(15, FontWeight::Medium));
        pane->label_->setTextColor(Color::secondaryLabel());
        pane->addSubview(pane->label_);
        return pane;
    }

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        const auto size = bounds().size;
        const auto label = label_->sizeThatFits({});
        label_->setBounds({0, 0, label.width, label.height});
        label_->setCenter({size.width / 2, size.height / 2});
    }

    private:
    std::shared_ptr<Label> label_;
};
} // namespace

std::vector<GallerySection> splitViewDemoSections() {
    const auto editor = SplitView::create(
        Axis::Vertical,
        {{.view = Pane::create("Editor", Color::systemBlue()), .minimumLength = 80},
         {.view = Pane::create("Console", Color::systemGray()), .length = 90}}
    );
    const auto window = SplitView::create(
        Axis::Horizontal,
        {{.view = Pane::create("Files", Color::systemIndigo()), .minimumLength = 80, .length = 140},
         {.view = editor, .minimumLength = 120},
         {.view = Pane::create("Details", Color::systemTeal()), .maximumLength = 240, .length = 130}}
    );
    return {
        {"Side by Side, and One Above the Other",
         {GalleryRow::card(window, 380)},
         "Drag a line between two of them. Each goes as far as both let it."},
    };
}
