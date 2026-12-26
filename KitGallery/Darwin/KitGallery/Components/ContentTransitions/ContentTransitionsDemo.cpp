//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/ContentTransitions/ContentTransitionsDemo.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/Stepper/Stepper.h"
#include <cmath>
#include <cstdio>

using namespace morphglass;

namespace {
std::shared_ptr<Label> number(const std::string &text, ContentTransition transition) {
    auto label = std::make_shared<Label>();
    label->setText(text);
    label->setFont(Font::systemFont(56, FontWeight::Bold));
    label->setTextAlignment(TextAlignment::Center);
    label->setContentTransition(transition);
    return label;
}

void change(const std::shared_ptr<Label> &label, const std::string &text) {
    View::animateSpring(0.5, 0.15, 0, 0, {}, [&] { label->setText(text); }, {});
}

std::string money(double value) {
    char text[32];
    std::snprintf(text, sizeof(text), "$%.2f", value);
    return text;
}

// Counts seconds down while it is seen.
class Countdown final : public View {
    public:
    void create() {
        label_ = number("10", ContentTransition::numericText(true));
        addSubview(label_);
        setNeedsAnimationUpdate();
    }

    protected:
    void layoutSubviews() override {
        label_->setFrame(bounds());
    }

    void didMoveToWindow() override {
        View::didMoveToWindow();
        last_.reset();
        setNeedsAnimationUpdate();
    }

    bool advanceAnimations(double timestamp) override {
        if (!window()) {
            return false;
        }
        if (!last_) {
            last_ = timestamp;
        }
        if (timestamp - *last_ >= 1) {
            last_ = timestamp;
            seconds_ = seconds_ == 0 ? 10 : seconds_ - 1;
            change(label_, std::to_string(seconds_));
        }
        return true;
    }

    private:
    std::shared_ptr<Label> label_;
    std::optional<double> last_;
    int seconds_ = 10;
};
} // namespace

std::vector<GallerySection> contentTransitionsDemoSections() {
    const auto count = number("8", ContentTransition::numericText());
    auto stepper = std::make_shared<Stepper>();
    stepper->setMinimumValue(-10000);
    stepper->setMaximumValue(10000);
    stepper->setValue(8);
    stepper->addAction(
        [count](const std::shared_ptr<Control> &sender) {
            change(count, std::to_string(std::lround(std::static_pointer_cast<Stepper>(sender)->value())));
        },
        ControlEvent::ValueChanged
    );
    const auto price = number(money(1249.99), ContentTransition::numericText());
    const auto fading = number("Good morning", ContentTransition::opacity());
    fading->setFont(Font::systemFont(34, FontWeight::Semibold));
    const auto countdown = std::make_shared<Countdown>();
    countdown->create();
    return {
        {"Numeric Text",
         {GalleryRow::card(count, 110), GalleryRow::value("Value", stepper)},
         "Only the digits that change roll: upwards when the number grows and downwards when it shrinks."},
        {"Price",
         {GalleryRow::card(price, 110),
          GalleryRow::action(
              "Another Price",
              [price, index = 0]() mutable {
                  constexpr double prices[] = {1250.49, 999.5, 87.25, 1249.99};
                  change(price, money(prices[index++ % 4]));
              }
          )},
         "The others move to their new place."},
        {"Countdown", {GalleryRow::card(countdown, 110)}, ""},
        {"Opacity",
         {GalleryRow::card(fading, 90),
          GalleryRow::action(
              "Change",
              [fading, evening = false]() mutable {
                  evening = !evening;
                  change(fading, evening ? "Good evening" : "Good morning");
              }
          )},
         "One text fades into the other."}
    };
}
