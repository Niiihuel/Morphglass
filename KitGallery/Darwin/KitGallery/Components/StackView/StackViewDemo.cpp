//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/StackView/StackViewDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Stage/GalleryStage.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Wallpaper/GalleryWallpaper.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/SegmentedControl/SegmentedControl.h"
#include "Morphglass/Views/StackView/StackView.h"
#include <array>

using namespace morphglass;

namespace {
// The stack over a fill that shows its bounds.
class StackCard final : public View {
    public:
    void install() {
        stack = std::make_shared<StackView>();
        stack->setSpacing(8);
        stack->setBackgroundColor(Color::quaternarySystemFill());
        const std::array<lightmorph::Size, 3> sizes{{{44, 40}, {88, 72}, {60, 28}}};
        for (size_t index = 0; index < sizes.size(); ++index) {
            auto box = std::make_shared<Label>();
            box->setText(std::to_string(index + 1));
            box->setTextAlignment(TextAlignment::Center);
            box->setTextColor(Color::white());
            box->setFont(Font::systemFont(17, FontWeight::Semibold));
            box->layer()->setShadowOpacity(0.5f);
            box->layer()->setShadowRadius(3);
            box->layer()->setShadowOffset({0, 0});
            // An image would give the stack its own size.
            const auto view = std::make_shared<View>();
            view->addSubview(makeGalleryPhotograph(index + 4, 14));
            view->setFrame({0, 0, sizes[index].width, sizes[index].height});
            view->addSubview(box);
            boxes_[index] = box;
            stack->addArrangedSubview(view);
        }
        addSubview(stack);
    }

    std::shared_ptr<StackView> stack;

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        const auto size = bounds().size;
        stack->setFrame({0, 0, size.width, size.height});
        stack->layoutIfNeeded();
        for (const auto &box : boxes_) {
            const auto bounds = box->superview()->bounds();
            box->superview()->subviews().front()->setFrame(bounds);
            box->setFrame({bounds.size.width / 2 - 12, bounds.size.height / 2 - 12, 24, 24});
        }
    }

    private:
    std::array<std::shared_ptr<Label>, 3> boxes_;
};

// A segmented control whose segments each set the card's stack.
template <typename Value>
std::shared_ptr<View> choice(
    const std::shared_ptr<StackCard> &card,
    std::vector<std::pair<std::string, Value>> values,
    void (StackView::*set)(Value)
) {
    auto control = std::make_shared<SegmentedControl>();
    for (size_t index = 0; index < values.size(); ++index) {
        control->insertSegment({values[index].first}, index);
    }
    control->setSelectedSegmentIndex(0);
    control->addAction(
        [weak = std::weak_ptr<SegmentedControl>(control),
         weakCard = std::weak_ptr<StackCard>(card),
         values,
         set](const auto &) {
            const auto control = weak.lock();
            const auto card = weakCard.lock();
            if (control && card && control->selectedSegmentIndex()) {
                View::animateSpring(0.4, 0, 0, 0, {}, [&] {
                    ((*card->stack).*set)(values[*control->selectedSegmentIndex()].second);
                    card->setNeedsLayout();
                    card->layoutIfNeeded();
                });
            }
        },
        ControlEvent::ValueChanged
    );
    return control;
}
} // namespace

std::shared_ptr<ViewController> makeStackViewDemo() {
    auto card = std::make_shared<StackCard>();
    card->install();
    using Distribution = StackViewDistribution;
    return makeGalleryStage({GalleryStagePane::column(
        {},
        {{card, {340, 220}},
         {choice<Axis>(
              card, {{"Horizontal", Axis::Horizontal}, {"Vertical", Axis::Vertical}}, &StackView::setAxis
          ),
          {340, 34}},
         {choice<Distribution>(
              card,
              {{"Fill", Distribution::Fill},
               {"Equally", Distribution::FillEqually},
               {"Spacing", Distribution::EqualSpacing}},
              &StackView::setDistribution
          ),
          {340, 34}}}
    )});
}
