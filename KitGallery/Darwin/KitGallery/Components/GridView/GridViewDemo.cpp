//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/GridView/GridViewDemo.h"
#include "Morphglass/Views/Button/Button.h"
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

// The same buttons in a line or one below the other.
std::shared_ptr<View> buttons(const std::shared_ptr<Label> &said) {
    const auto button = [&](const char *title) {
        auto view = std::make_shared<Button>(ButtonType::System);
        ButtonConfiguration configuration;
        configuration.style = ButtonConfiguration::Style::Gray;
        configuration.title = title;
        configuration.cornerRadius = 12;
        view->setConfiguration(std::move(configuration));
        view->setAction([title, said](const auto &) { said->setText(title); });
        return view;
    };
    const auto line = GridView::create({{button("Not Now"), button("Remind Me Later"), button("Continue")}});
    const auto column =
        GridView::create({{button("Continue")}, {button("Remind Me Later")}, {button("Not Now")}});
    return ViewThatFits::create({line, column}, ViewThatFits::Axes::Horizontal);
}

// Gives its content less than the whole width.
class Narrow final : public View {
    public:
    explicit Narrow(std::shared_ptr<View> content) : content_(std::move(content)) {}

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override {
        return {size.width, content_->sizeThatFits({width, 0}).height};
    }

    protected:
    void layoutSubviews() override {
        if (!content_->superview()) {
            addSubview(content_);
        }
        content_->setFrame({(bounds().size.width - width) / 2, 0, width, bounds().size.height});
    }

    private:
    static constexpr double width = 180;
    std::shared_ptr<View> content_;
};
} // namespace

std::vector<GallerySection> gridViewDemoSections() {
    auto said = label("Nothing tapped yet");
    said->setTextColor(Color::secondaryLabel());
    said->setTextAlignment(TextAlignment::Center);
    auto update = LabeledContent::create("iOS 26.2", "Installed");
    update->setSubtitle("Released in December");
    auto account = LabeledContent::create("Ana Torres", "Signed In");
    account->setSubtitle("Two devices");
    account->setIconView(
        std::make_shared<ImageView>(Image::systemNamed(
            "person.crop.circle.fill", ImageSymbolConfiguration::withPointSize(40, ImageSymbolWeight::Regular)
        ))
    );
    auto slider = std::make_shared<Slider>();
    slider->setValue(0.6f);
    return {
        {"Grid",
         {GalleryRow::sample(forecast())},
         "The cells line up, and the bars take the room that is left."},
        {"The First That Fits",
         {GalleryRow::sample(buttons(said)),
          GalleryRow::sample(std::make_shared<Narrow>(buttons(said))),
          GalleryRow::sample(said)},
         "Without room for a line, the same buttons go one below the other."},
        {"Labeled Content",
         {GalleryRow::sample(LabeledContent::create("Name", "Aconcagua")),
          GalleryRow::sample(update),
          GalleryRow::sample(account),
          GalleryRow::sample(LabeledContent::create("Brightness", std::shared_ptr<View>(slider))),
          GalleryRow::sample(
              LabeledContent::create(
                  "Notes",
                  "Text that does not fit beside its label goes below it, and takes as many lines as it "
                  "needs to "
                  "be read in full."
              )
          )},
         ""}
    };
}
