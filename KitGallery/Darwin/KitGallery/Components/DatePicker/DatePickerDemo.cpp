//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/DatePicker/DatePickerDemo.h"
#include "Morphglass/Views/DatePicker/DatePicker.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/Switch/Switch.h"

using namespace morphglass;
using namespace std::chrono;

namespace {
std::string twoDigits(long value) {
    return (value < 10 ? "0" : "") + std::to_string(value);
}

std::string describe(const DatePicker &picker) {
    if (picker.mode() == DatePickerMode::CountDownTimer) {
        const auto duration = picker.countDownDuration().count();
        return std::to_string(duration / 60) + ":" + twoDigits(duration % 60);
    }
    const auto day = floor<days>(picker.date());
    const year_month_day date(day);
    const hh_mm_ss time(picker.date() - day);
    return std::to_string(static_cast<int>(date.year())) + "-" +
           twoDigits(static_cast<unsigned>(date.month())) + "-" +
           twoDigits(static_cast<unsigned>(date.day())) + " " + twoDigits(time.hours().count()) + ":" +
           twoDigits(time.minutes().count());
}

// Keeps its width while the digits change.
class Readout final : public Label {
    public:
    lightmorph::Size sizeThatFits(lightmorph::Size) const override {
        return {170, 22};
    }
};

struct Example {
    std::shared_ptr<DatePicker> picker = std::make_shared<DatePicker>();
    std::shared_ptr<Label> value = std::make_shared<Readout>();

    Example(DatePickerMode mode, DatePickerStyle style) {
        picker->setMode(mode);
        picker->setPreferredStyle(style);
        value->setTextColor(Color::secondaryLabel());
        value->setTextAlignment(TextAlignment::Right);
        value->setText(describe(*picker));
        picker->addAction(
            [label = value](const std::shared_ptr<Control> &sender) {
                label->setText(describe(static_cast<const DatePicker &>(*sender)));
            },
            ControlEvent::ValueChanged
        );
    }

    std::vector<GalleryRow> rows(double height) const {
        return {GalleryRow::sample(picker, height), GalleryRow::value("Value", value)};
    }
};
} // namespace

std::vector<GallerySection> datePickerDemoSections() {
    const Example both(DatePickerMode::DateAndTime, DatePickerStyle::Wheels);
    const Example date(DatePickerMode::Date, DatePickerStyle::Wheels);
    const Example calendar(DatePickerMode::Date, DatePickerStyle::Inline);
    const Example time(DatePickerMode::Time, DatePickerStyle::Wheels);
    const Example countDown(DatePickerMode::CountDownTimer, DatePickerStyle::Wheels);
    countDown.picker->setCountDownDuration(25min);
    countDown.value->setText(describe(*countDown.picker));

    auto dayClock = std::make_shared<Switch>();
    auto quarters = std::make_shared<Switch>();
    dayClock->addAction(
        [picker = std::weak_ptr(time.picker)](const std::shared_ptr<Control> &sender) {
            if (const auto shown = picker.lock()) {
                auto locale = shown->locale();
                locale.uses24HourClock = static_cast<const Switch &>(*sender).isOn();
                shown->setLocale(locale);
            }
        },
        ControlEvent::ValueChanged
    );
    quarters->addAction(
        [picker = std::weak_ptr(time.picker)](const std::shared_ptr<Control> &sender) {
            if (const auto shown = picker.lock()) {
                shown->setMinuteInterval(static_cast<const Switch &>(*sender).isOn() ? 15 : 1);
            }
        },
        ControlEvent::ValueChanged
    );
    auto timeRows = time.rows(216);
    timeRows.push_back(GalleryRow::value("24-Hour Clock", dayClock));
    timeRows.push_back(GalleryRow::value("Every 15 Minutes", quarters));
    std::vector<GalleryRow> compact;
    for (const auto &[name, mode] :
         {std::pair("Date", DatePickerMode::Date),
          std::pair("Time", DatePickerMode::Time),
          std::pair("Both", DatePickerMode::DateAndTime)}) {
        auto picker = std::make_shared<DatePicker>();
        picker->setMode(mode);
        compact.push_back(GalleryRow::value(name, picker));
    }
    return {
        {"Compact", compact, "Each capsule opens its picker in a popover."},
        {"Date & Time", both.rows(216)},
        {"Date", date.rows(216)},
        {"Time", timeRows},
        {"Count Down", countDown.rows(216)},
        {"Inline Calendar", calendar.rows(340)},
    };
}
