//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/CalendarView/CalendarViewDemo.h"
#include "Morphglass/Views/CalendarView/CalendarView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/SegmentedControl/SegmentedControl.h"
#include "Morphglass/Views/Switch/Switch.h"

using namespace morphglass;

namespace {
// The calendar with the label that names its selection, which it keeps up to date.
class DecoratedCalendar final : public CalendarView, public CalendarViewDelegate {
    public:
    static std::shared_ptr<DecoratedCalendar> create(std::shared_ptr<Label> summary) {
        auto calendar = std::make_shared<DecoratedCalendar>();
        calendar->summary_ = std::move(summary);
        calendar->setDelegate(std::shared_ptr<CalendarViewDelegate>(calendar, calendar.get()));
        calendar->setSelectionMode(CalendarSelectionMode::SingleDay);
        calendar->summarize();
        return calendar;
    }

    std::optional<CalendarDecoration> decorationForDay(CalendarView &, CalendarDay day) override {
        switch (static_cast<unsigned>(day.day())) {
            case 4:
            case 19:
                return CalendarDecoration{};
            case 11:
                return CalendarDecoration{Color::systemRed(), CalendarDecorationSize::Large};
            case 23:
                return CalendarDecoration{
                    Color::systemOrange(), CalendarDecorationSize::Medium, Image::systemNamed("star.fill")
                };
            default:
                return std::nullopt;
        }
    }

    void didSelectDay(CalendarView &, CalendarDay) override {
        summarize();
    }

    void didDeselectDay(CalendarView &, CalendarDay) override {
        summarize();
    }

    void summarize() {
        const auto &days = selectedDays();
        summary_->setText(
            days.empty()       ? "No day selected"
            : days.size() == 1 ? locale().mediumDate(days.front())
                               : std::to_string(days.size()) + " days selected"
        );
    }

    private:
    std::shared_ptr<Label> summary_;
};
} // namespace

std::vector<GallerySection> calendarViewDemoSections() {
    auto summary = std::make_shared<Label>();
    const auto calendar = DecoratedCalendar::create(summary);
    auto mode = std::make_shared<SegmentedControl>();
    mode->insertSegment({"One Day"}, 0);
    mode->insertSegment({"Several Days"}, 1);
    mode->setSelectedSegmentIndex(0);
    mode->addAction(
        [calendar](const std::shared_ptr<Control> &sender) {
            const auto index = std::static_pointer_cast<SegmentedControl>(sender)->selectedSegmentIndex();
            calendar->setSelectionMode(
                index == 0 ? CalendarSelectionMode::SingleDay : CalendarSelectionMode::MultipleDays
            );
            calendar->summarize();
        },
        ControlEvent::ValueChanged
    );
    const auto toggle = [&](void (*change)(CalendarView &, bool)) {
        auto control = std::make_shared<Switch>();
        control->addAction(
            [calendar, change](const std::shared_ptr<Control> &sender) {
                change(*calendar, std::static_pointer_cast<Switch>(sender)->isOn());
            },
            ControlEvent::ValueChanged
        );
        return control;
    };
    return {
        {"Calendar",
         {GalleryRow::sample(calendar, 350)},
         "Swipe between months, or tap the month to choose one."},
        {"Selection", {GalleryRow::sample(mode, 32), GalleryRow::sample(summary, 24)}},
        {"Options",
         {GalleryRow::value("Weeks Begin on Monday", toggle([](CalendarView &view, bool on) {
                                auto locale = view.locale();
                                locale.firstWeekday = on ? std::chrono::Monday : std::chrono::Sunday;
                                view.setLocale(std::move(locale));
                            })),
          GalleryRow::value("Only the Next 30 Days", toggle([](CalendarView &view, bool on) {
                                const auto today = std::chrono::sys_days(currentCalendarDay());
                                view.setAvailableDays(
                                    on ? std::optional<CalendarDay>(today) : std::nullopt,
                                    on ? std::optional<CalendarDay>(today + std::chrono::days(30))
                                       : std::nullopt
                                );
                            }))}},
    };
}
