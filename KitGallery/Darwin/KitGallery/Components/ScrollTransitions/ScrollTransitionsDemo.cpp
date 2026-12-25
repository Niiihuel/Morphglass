//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/ScrollTransitions/ScrollTransitionsDemo.h"
#include "UiUi/Interactions/ScrollTransition/ScrollTransitionInteraction.h"
#include "UiUi/Views/ScrollView/ScrollView.h"
#include <cmath>

using namespace uiui;

namespace {
// Cards in a line that scrolls.
class Cards final : public ScrollView {
    public:
    using Transition = std::function<std::shared_ptr<ScrollTransitionInteraction>()>;

    void create(bool vertical, double length, const Transition &transition) {
        vertical_ = vertical;
        length_ = length;
        setContentInsetAdjustmentBehavior(ScrollViewContentInsetAdjustmentBehavior::Never);
        const Color colors[] = {
            Color::systemRed(),
            Color::systemOrange(),
            Color::systemYellow(),
            Color::systemGreen(),
            Color::systemTeal(),
            Color::systemBlue(),
            Color::systemIndigo(),
            Color::systemPurple(),
            Color::systemPink()
        };
        for (const auto &color : colors) {
            auto card = std::make_shared<View>();
            card->setBackgroundColor(color);
            card->layer()->setCornerRadii({18, 18, 18, 18});
            card->addInteraction(transition());
            addSubview(card);
            cards_.push_back(card);
        }
    }

    protected:
    void layoutSubviews() override {
        const auto size = bounds().size;
        double place = margin;
        for (const auto &card : cards_) {
            const ipr::Rect frame = vertical_ ? ipr::Rect{margin, place, size.width - 2 * margin, length_}
                                              : ipr::Rect{place, margin, length_, size.height - 2 * margin};
            card->setBounds({0, 0, frame.size.width, frame.size.height});
            card->setCenter({frame.origin.x + frame.size.width / 2, frame.origin.y + frame.size.height / 2});
            place += length_ + margin;
        }
        setContentSize(vertical_ ? ipr::Size{size.width, place} : ipr::Size{place, size.height});
        ScrollView::layoutSubviews();
    }

    private:
    static constexpr double margin = 12;

    std::vector<std::shared_ptr<View>> cards_;
    double length_ = 0;
    bool vertical_ = false;
};

std::shared_ptr<View> cards(bool vertical, double length, const Cards::Transition &transition) {
    auto view = std::make_shared<Cards>();
    view->create(vertical, length, transition);
    return view;
}
} // namespace

std::vector<GallerySection> scrollTransitionsDemoSections() {
    using Transition = ScrollTransitionInteraction;
    return {
        {"Interactive",
         {GalleryRow::card(
             cards(
                 false,
                 150,
                 [] {
                     return Transition::interactive(
                         [](View &view, double phase) {
                             const double scale = 1 - 0.3 * std::abs(phase);
                             view.setTransform(
                                 ipr::Transform3D::scale(scale, scale)
                                     .concatenated(ipr::Transform3D::rotation(phase * 0.25, 0, 0, 1))
                             );
                             view.setAlpha(1 - 0.6 * std::abs(phase));
                         },
                         Transition::Axis::Horizontal
                     );
                 }
             ),
             190
         )},
         "The cards follow the scrolling as they come in and go."},
        {"Animated",
         {GalleryRow::card(
             cards(
                 true,
                 64,
                 [] {
                     return Transition::animated(
                         [](View &view, double phase) {
                             view.setTransform(ipr::Transform3D::translation(phase == 0 ? 0 : 60, 0));
                             view.setAlpha(phase == 0 ? 1 : 0);
                         },
                         Transition::Axis::Vertical,
                         Animation::bouncy(0.45)
                     );
                 }
             ),
             300
         )},
         "Each one comes in at once when half of it is seen."}
    };
}
