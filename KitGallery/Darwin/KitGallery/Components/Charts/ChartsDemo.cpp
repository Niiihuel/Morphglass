//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/Charts/ChartsDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Stage/GalleryStage.h"
#include "Morphglass/Animation/ViewAnimation/ViewAnimation.h"
#include "Morphglass/Charts/Chart.h"
#include "Morphglass/Views/Label/Label.h"
#include <array>

using namespace morphglass;

namespace {
constexpr std::array amounts{34, 52, 41, 78, 66, 93, 87, 71, 58, 62, 45, 80};
constexpr std::array kinds{"Cakes", "Cookies", "Pies"};

double amount(int month, int kind, int turn = 0) {
    return amounts[static_cast<size_t>(month * (kind + 1) + kind * 4 + turn * 5) % amounts.size()];
}

CalendarMoment day(int month, int day = 1) {
    return CalendarMoment(
        std::chrono::local_days(std::chrono::year(2026) / month / 1) + std::chrono::days(day - 1)
    );
}

// A mark for each month and each kind.
template <typename Make> std::vector<ChartMark> marks(int series, int months, Make make) {
    std::vector<ChartMark> result;
    for (int kind = 0; kind < series; ++kind) {
        for (int month = 0; month < months; ++month) {
            result.push_back(make(month, kind));
        }
    }
    return result;
}

PlottableValue monthOf(int month) {
    return {"Month", day(month + 1), CalendarUnit::Month};
}

std::vector<ChartMark> stacks(int turn) {
    return marks(3, 6, [&](int month, int kind) {
        return ChartMark{
            .x = monthOf(month),
            .y = {"Amount", amount(month, kind, turn)},
            .foregroundStyleBy = {"Kind", kinds[static_cast<size_t>(kind)]}
        };
    });
}

std::vector<ChartMark> lines(int turn) {
    return marks(3, 6, [&](int month, int kind) {
        return ChartMark{
            .kind = ChartMarkKind::Line,
            .x = {"Month", day(month + 1)},
            .y = {"Amount", amount(month, kind, turn)},
            .interpolation = InterpolationMethod::monotone(),
            .foregroundStyleBy = {"Kind", kinds[static_cast<size_t>(kind)]},
            .symbolBy = {"Kind", kinds[static_cast<size_t>(kind)]}
        };
    });
}

std::vector<ChartMark> parts(std::optional<double> selected = {}) {
    std::vector<ChartMark> result;
    double from = 0;
    for (int month = 0; month < 5; ++month) {
        const double value = amount(month, 0);
        const bool isSelected = !selected || (*selected >= from && *selected < from + value);
        from += value;
        result.push_back(
            {.kind = ChartMarkKind::Sector,
             .angle = {"Amount", value},
             .innerRadius = MarkDimension::ratio(0.618),
             .angularInset = 1.5,
             .foregroundStyleBy = {"Part", "Part " + std::to_string(month + 1)},
             .cornerRadius = 5,
             .opacity = isSelected ? 1.0 : 0.3}
        );
    }
    return result;
}

std::vector<ChartMark> visits(const Plottable &selected, const std::shared_ptr<Label> &callout) {
    std::vector<ChartMark> result;
    for (int index = 0; index < 90; ++index) {
        result.push_back(
            {.x = {"Day", day(1, index + 1), CalendarUnit::Day},
             .y = {"Visits", amounts[static_cast<size_t>(index) % amounts.size()] + index % 5}}
        );
    }
    if (const auto *moment = selected.moment()) {
        callout->setText(
            CalendarLocale::current().mediumDate(CalendarDay(std::chrono::floor<std::chrono::days>(*moment)))
        );
        result.push_back(
            {.kind = ChartMarkKind::Rule,
             .x = {"Day", *moment, CalendarUnit::Day},
             .foregroundStyle = Color::systemGray(),
             .zIndex = -1,
             .annotations =
                 {{.content = callout,
                   .position = AnnotationPosition::Top,
                   .spacing = 0,
                   .overflowX = AnnotationOverflow::FitToChart,
                   .overflowY = AnnotationOverflow::FitToChart}},
             .identifier = "selection"}
        );
    }
    return result;
}

// Two groups of values around different centers.
std::vector<ChartMark> crowd() {
    return marks(3, 12, [](int month, int kind) {
        return ChartMark{
            .kind = ChartMarkKind::Point,
            .x = {"Width", 10 * kind + amount(month, kind) / 6},
            .y = {"Length", 20 * kind + amount(month, kind + 1, 1) / 3},
            .foregroundStyleBy = {"Kind", kinds[static_cast<size_t>(kind)]},
            .symbolBy = {"Kind", kinds[static_cast<size_t>(kind)]}
        };
    });
}

// Changes a chart's marks to the next ones in an animation.
std::shared_ptr<Button>
change(const std::shared_ptr<Chart> &chart, std::function<std::vector<ChartMark>(int)> marks) {
    const auto turn = std::make_shared<int>(0);
    return makeStageButton("Change", [chart, marks = std::move(marks), turn](const auto &) {
        ++*turn;
        View::animate(0.6, [&] { chart->setMarks(marks(*turn)); });
    });
}
} // namespace

std::shared_ptr<ViewController> makeChartsDemo() {
    const auto bars = Chart::create(stacks(0));
    const auto series = Chart::create(lines(0));
    // As the page it is on, which its symbols have inside.
    series->setBackgroundColor(Color::systemGroupedBackground());
    const auto pie = Chart::create(parts());
    pie->setAngleSelectionHandler([chart = std::weak_ptr(pie)](std::optional<double> value) {
        if (const auto pie = chart.lock()) {
            View::animate(0.25, [&] { pie->setMarks(parts(value)); });
        }
    });
    const auto callout = std::make_shared<Label>();
    callout->setFont(Font::systemFont(13, FontWeight::Semibold));
    const auto days = Chart::create(visits({}, callout));
    days->setXVisibleDomain(21 * 86400.0);
    days->setXScrollAlignment(CalendarUnit::Week);
    days->setXSelectionHandler([chart = std::weak_ptr(days), callout](const Plottable &value) {
        if (const auto days = chart.lock()) {
            days->setMarks(visits(value, callout));
        }
    });
    constexpr lightmorph::Size size{560, 260};
    return makeGalleryStage(
        {GalleryStagePane::column("Bars", {{bars, size}, {change(bars, stacks), galleryStageButtonSize}}),
         GalleryStagePane::column("Lines", {{series, size}, {change(series, lines), galleryStageButtonSize}}),
         {.title = "Points", .content = Chart::create(crowd()), .size = size},
         {.title = "Parts", .content = pie, .size = size},
         {.title = "Scroll", .content = days, .size = size}}
    );
}
