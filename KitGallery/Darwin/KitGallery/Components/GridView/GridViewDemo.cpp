//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/GridView/GridViewDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Stage/GalleryStage.h"
#include "Morphglass/Views/GridView/GridView.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/LabeledContent/LabeledContent.h"
#include "Morphglass/Views/ProgressView/ProgressView.h"
#include "Morphglass/Views/Slider/Slider.h"
#include "Morphglass/Views/ViewThatFits/ViewThatFits.h"

using namespace morphglass;

namespace {
std::shared_ptr<Label> label(std::string text, FontWeight weight = FontWeight::Regular) {
    auto view = std::make_shared<Label>();
    view->setText(std::move(text));
    view->setFont(Font::systemFont(17, weight));
    return view;
}

std::shared_ptr<View> forecast() {
    auto grid = GridView::create();
    grid->addRow(
        {label("Day", FontWeight::Semibold),
         nullptr,
         label("Rain", FontWeight::Semibold),
         label("High", FontWeight::Semibold)}
    );

    struct Day {
        const char *name;
        const char *symbol;
        float rain;
        const char *high;
    };

    for (const auto &day : {
             Day{"Monday", "sun.max.fill", 0.1f, "31°"},
             Day{"Tuesday", "drop.halffull", 0.8f, "24°"},
             Day{"Wednesday", "sun.min", 0.35f, "27°"},
         }) {
        auto symbol = std::make_shared<ImageView>(Image::systemNamed(day.symbol));
        auto rain = std::make_shared<ProgressView>();
        rain->setProgress(day.rain);
        grid->addRow({label(day.name), symbol, rain, label(day.high)});
    }
    grid->setSpacing(14, 12);
    grid->setColumnAlignment(0, GridHorizontalAlignment::Leading);
    grid->setColumnAlignment(3, GridHorizontalAlignment::Trailing);
    return grid;
}

// The same buttons in a line, or one below the other where they do not fit.
std::shared_ptr<View> buttons() {
    const auto button = [](const char *title) { return makeStageButton(title, [](const auto &) {}); };
    const auto line = GridView::create({{button("Not Now"), button("Later"), button("Continue")}});
    const auto column = GridView::create({{button("Continue")}, {button("Later")}, {button("Not Now")}});
    return ViewThatFits::create({line, column}, ViewThatFits::Axes::Horizontal);
}
} // namespace

std::shared_ptr<ViewController> makeGridViewDemo() {
    auto account = LabeledContent::create("Ana Torres", "Signed In");
    account->setSubtitle("Two devices");
    account->setIconView(
        std::make_shared<ImageView>(Image::systemNamed(
            "person.crop.circle.fill", ImageSymbolConfiguration::withPointSize(40, ImageSymbolWeight::Regular)
        ))
    );
    auto slider = std::make_shared<Slider>();
    slider->setValue(0.6f);
    auto grid = forecast();
    const double height = grid->sizeThatFits({360, 1000}).height;
    auto fits = GalleryStagePane::column("What Fits", {{buttons(), {320, 40}}, {buttons(), {140, 140}}});
    auto labeled = GalleryStagePane::column(
        "Labeled",
        {{account, {340, 48}},
         {LabeledContent::create("Version", "26.2"), {340, 24}},
         {LabeledContent::create("Brightness", std::shared_ptr<View>(slider)), {340, 34}}}
    );
    return makeGalleryStage(
        {{.title = "Grid", .content = grid, .size = lightmorph::Size{360, height}},
         std::move(fits),
         std::move(labeled)}
    );
}
