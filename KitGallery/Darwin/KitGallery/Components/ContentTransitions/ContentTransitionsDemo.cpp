//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/ContentTransitions/ContentTransitionsDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Stage/GalleryStage.h"
#include "Morphglass/Views/Label/Label.h"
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

} // namespace

std::shared_ptr<ViewController> makeContentTransitionsDemo() {
    const auto price = number(money(1249.99), ContentTransition::numericText());
    const auto fading = number("Good morning", ContentTransition::opacity());
    fading->setFont(Font::systemFont(34, FontWeight::Semibold));
    return makeGalleryStage(
        {GalleryStagePane::column(
             "Numbers",
             {{price, {360, 80}},
              {makeStageButton(
                   "Change",
                   [price, index = 0](const auto &) mutable {
                       constexpr double prices[] = {1250.49, 999.5, 87.25, 1249.99};
                       change(price, money(prices[index++ % 4]));
                   }
               ),
               galleryStageButtonSize}}
         ),
         GalleryStagePane::column(
             "Opacity",
             {{fading, {360, 80}},
              {makeStageButton(
                   "Change",
                   [fading, evening = false](const auto &) mutable {
                       evening = !evening;
                       change(fading, evening ? "Good evening" : "Good morning");
                   }
               ),
               galleryStageButtonSize}}
         )}
    );
}
