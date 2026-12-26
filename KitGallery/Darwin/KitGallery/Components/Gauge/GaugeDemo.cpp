//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/Gauge/GaugeDemo.h"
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
} // namespace

std::vector<GallerySection> gaugeDemoSections() {
    std::vector<std::shared_ptr<Gauge>> gauges;
    const auto gauge = [&](GaugeStyle style, std::vector<Color> colors = {}) {
        auto view = std::make_shared<Gauge>();
        view->setGaugeStyle(style);
        view->setRange(0, 100);
        view->setTintColors(std::move(colors));
        gauges.push_back(view);
        return view;
    };
    const std::vector heat{
        Color::systemGreen(), Color::systemYellow(), Color::systemOrange(), Color::systemRed()
    };
    const auto linear = gauge(GaugeStyle::LinearCapacity);
    linear->setTitle("Battery");
    linear->setMinimumValueText("0");
    linear->setMaximumValueText("100");
    const auto marker = gauge(GaugeStyle::AccessoryLinear, heat);
    marker->setMinimumValueText("0");
    marker->setMaximumValueText("100");
    const auto bar = gauge(GaugeStyle::AccessoryLinearCapacity, {Color::systemGreen()});
    bar->setTitle("Storage");
    const auto open = gauge(GaugeStyle::AccessoryCircular, heat);
    open->setMinimumValueText("0");
    open->setMaximumValueText("100");
    const auto named = gauge(GaugeStyle::AccessoryCircular);
    named->setTitle("AQI");
    const auto closed = gauge(GaugeStyle::AccessoryCircularCapacity, {Color::systemPink()});

    auto rings = std::make_shared<GaugeRow>(std::vector{open, named, closed});
    rings->install();
    auto slider = std::make_shared<Slider>();
    slider->setMaximumValue(100);
    const auto show = [gauges](double value, bool animated) {
        for (const auto &gauge : gauges) {
            gauge->setValue(value, animated);
            const auto number = std::to_string(static_cast<int>(std::lround(value)));
            const bool circular = gauge->gaugeStyle() == GaugeStyle::AccessoryCircular ||
                                  gauge->gaugeStyle() == GaugeStyle::AccessoryCircularCapacity;
            gauge->setCurrentValueText(circular ? number : number + " %");
        }
    };
    slider->setValue(64);
    show(64, false);
    slider->addAction(
        [show](const std::shared_ptr<Control> &sender) {
            show(static_cast<const Slider &>(*sender).value(), false);
        },
        ControlEvent::ValueChanged
    );
    const auto to = [show, weak = std::weak_ptr(slider)](float value) {
        return [show, weak, value] {
            show(value, true);
            if (const auto slider = weak.lock()) {
                slider->setValue(value, true);
            }
        };
    };
    return {
        {"Value",
         {GalleryRow::sample(slider),
          GalleryRow::action("Animate to 15 %", to(15)),
          GalleryRow::action("Animate to 90 %", to(90))},
         ""},
        {"Circular", {GalleryRow::sample(rings, 90)}, ""},
        {"Linear",
         {GalleryRow::sample(linear, 84), GalleryRow::sample(marker, 52), GalleryRow::sample(bar, 64)},
         "The gauge shows a value within a range. It writes none of its texts: the app does."}
    };
}
