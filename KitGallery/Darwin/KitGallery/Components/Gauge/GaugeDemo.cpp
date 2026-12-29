//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/Gauge/GaugeDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Stage/GalleryStage.h"
#include "Morphglass/Views/Gauge/Gauge.h"
#include "Morphglass/Views/Slider/Slider.h"
#include <cmath>

using namespace morphglass;

namespace {
// Gauges side by side, each in the middle of its part.
class GaugeRow final : public View {
    public:
    explicit GaugeRow(std::vector<std::shared_ptr<Gauge>> gauges) : gauges_(std::move(gauges)) {}

    void install() {
        for (const auto &gauge : gauges_) {
            addSubview(gauge);
        }
    }

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        const auto size = bounds().size;
        const double part = size.width / static_cast<double>(gauges_.size());
        for (size_t index = 0; index < gauges_.size(); ++index) {
            const auto fitting = gauges_[index]->sizeThatFits({});
            gauges_[index]->setFrame(
                {part * static_cast<double>(index) + (part - fitting.width) / 2,
                 (size.height - fitting.height) / 2,
                 fitting.width,
                 fitting.height}
            );
        }
    }

    private:
    std::vector<std::shared_ptr<Gauge>> gauges_;
};

std::shared_ptr<Gauge> makeGauge(GaugeStyle style, std::vector<Color> colors = {}) {
    auto view = std::make_shared<Gauge>();
    view->setGaugeStyle(style);
    view->setRange(0, 100);
    view->setTintColors(std::move(colors));
    return view;
}

// The gauges, and the slider that moves them.
GalleryStagePane gauged(
    std::string title, std::vector<GalleryStagePane::Item> items, std::vector<std::shared_ptr<Gauge>> gauges
) {
    const auto show = [gauges = std::move(gauges)](double value) {
        for (const auto &gauge : gauges) {
            gauge->setValue(value);
            gauge->setCurrentValueText(std::to_string(static_cast<int>(std::lround(value))));
        }
    };
    auto slider = std::make_shared<Slider>();
    slider->setMaximumValue(100);
    slider->setValue(64);
    show(64);
    slider->addAction(
        [show](const std::shared_ptr<Control> &sender) {
            show(static_cast<const Slider &>(*sender).value());
        },
        ControlEvent::ValueChanged
    );
    items.push_back({slider, {280, 34}});
    return GalleryStagePane::column(std::move(title), std::move(items));
}
} // namespace

std::shared_ptr<ViewController> makeGaugeDemo() {
    const std::vector heat{
        Color::systemGreen(), Color::systemYellow(), Color::systemOrange(), Color::systemRed()
    };
    const auto open = makeGauge(GaugeStyle::AccessoryCircular, heat);
    open->setMinimumValueText("0");
    open->setMaximumValueText("100");
    const auto closed = makeGauge(GaugeStyle::AccessoryCircularCapacity, {Color::systemPink()});
    auto rings = std::make_shared<GaugeRow>(std::vector{open, closed});
    rings->install();
    const auto capacity = makeGauge(GaugeStyle::LinearCapacity);
    capacity->setTitle("Battery");
    const auto marker = makeGauge(GaugeStyle::AccessoryLinear, heat);
    marker->setMinimumValueText("0");
    marker->setMaximumValueText("100");
    return makeGalleryStage(
        {gauged("Circular", {{rings, {200, 80}}}, {open, closed}),
         gauged("Linear", {{capacity, {280, 64}}, {marker, {280, 36}}}, {capacity, marker})}
    );
}
