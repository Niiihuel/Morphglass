//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/StackView/StackViewDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Wallpaper/GalleryWallpaper.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/SegmentedControl/SegmentedControl.h"
#include "Morphglass/Views/Slider/Slider.h"
#include "Morphglass/Views/StackView/StackView.h"
#include "Morphglass/Views/Switch/Switch.h"
#include <array>

using namespace morphglass;

namespace {
constexpr double inset = 16;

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
        stack->setFrame({inset, inset, size.width - 2 * inset, size.height - 2 * inset});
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
GalleryRow choice(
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
    return GalleryRow::sample(std::move(control), 32);
}
} // namespace

std::vector<GallerySection> stackViewDemoSections() {
    auto card = std::make_shared<StackCard>();
    card->install();
    const std::weak_ptr<StackCard> weakCard = card;

    auto spacing = std::make_shared<Slider>();
    spacing->setMaximumValue(40);
    spacing->setValue(8);
    spacing->addAction(
        [weakCard, weak = std::weak_ptr<Slider>(spacing)](const auto &) {
            const auto slider = weak.lock();
            if (const auto card = weakCard.lock(); card && slider) {
                card->stack->setSpacing(slider->value());
                card->setNeedsLayout();
            }
        },
        ControlEvent::ValueChanged
    );

    auto hidden = std::make_shared<Switch>();
    hidden->setOn(true);
    hidden->addAction(
        [weakCard, weak = std::weak_ptr<Switch>(hidden)](const auto &) {
            const auto toggle = weak.lock();
            if (const auto card = weakCard.lock(); card && toggle) {
                View::animateSpring(0.4, 0, 0, 0, {}, [&] {
                    card->stack->arrangedSubviews()[1]->setHidden(!toggle->isOn());
                    card->setNeedsLayout();
                    card->layoutIfNeeded();
                });
            }
        },
        ControlEvent::ValueChanged
    );

    using Distribution = StackViewDistribution;
    using Alignment = StackViewAlignment;
    return {
        {"Stack", {GalleryRow::card(card, 240)}},
        {"Axis",
         {choice<Axis>(
             card, {{"Horizontal", Axis::Horizontal}, {"Vertical", Axis::Vertical}}, &StackView::setAxis
         )}},
        {"Distribution",
         {choice<Distribution>(
             card,
             {{"Fill", Distribution::Fill},
              {"Equally", Distribution::FillEqually},
              {"In Ratio", Distribution::FillProportionally},
              {"Spacing", Distribution::EqualSpacing},
              {"Centers", Distribution::EqualCentering}},
             &StackView::setDistribution
         )}},
        {"Alignment",
         {choice<Alignment>(
             card,
             {{"Fill", Alignment::Fill},
              {"Leading", Alignment::Leading},
              {"Center", Alignment::Center},
              {"Trailing", Alignment::Trailing}},
             &StackView::setAlignment
         )}},
        {"Spacing", {GalleryRow::sample(spacing)}},
        {"Arranged Subviews",
         {GalleryRow::value("Second View", hidden)},
         "A hidden view takes no room, nor the gap beside it."},
    };
}
