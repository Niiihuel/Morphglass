//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/CalendarView/CalendarViewDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Stage/GalleryStage.h"
#include "Morphglass/Views/CalendarView/CalendarView.h"
#include "Morphglass/Views/Label/Label.h"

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

std::shared_ptr<ViewController> makeCalendarViewDemo() {
    const auto pane = [](std::string title, CalendarSelectionMode mode) {
        auto summary = makeStageCaption({});
        const auto calendar = DecoratedCalendar::create(summary);
        calendar->setSelectionMode(mode);
        return GalleryStagePane{
            .title = std::move(title),
            .content = calendar,
            .size = lightmorph::Size{360, 350},
            .caption = summary
        };
    };
    return makeGalleryStage(
        {pane("One Day", CalendarSelectionMode::SingleDay),
         pane("Several Days", CalendarSelectionMode::MultipleDays)}
    );
}
