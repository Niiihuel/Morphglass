//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Source/Charts/Internal/AxisValues.h"
#include "Source/Charts/Internal/ChartData.h"
#include "Source/Charts/Internal/ChartPlot.h"
#include "Source/Charts/Internal/Curve.h"
#include "Source/Charts/Internal/Moments.h"
#include "Source/Charts/Internal/PositionScale.h"
#include <algorithm>
#include <cmath>
#include <numbers>

using namespace morphglass;
using namespace morphglass::detail;
using morphglass::testing::require;

namespace {
bool near(double a, double b, double by = 1e-6) {
    return std::abs(a - b) <= by;
}

ChartMark bar(const char *month, double amount, MarkStackingMethod stacking = MarkStackingMethod::Standard) {
    return {.x = {"Month", month}, .y = {"Amount", amount}, .stacking = stacking};
}

void stacks() {
    const std::vector marks{bar("Jan", 10), bar("Feb", 5), bar("Jan", 30), bar("Jan", -4)};
    const auto pieces = chartPieces(marks);
    require(pieces[0].isVertical && pieces[0].x.category == "Jan", "A number goes up over its category");
    require(pieces[2].y.amounts == std::pair(10.0, 40.0), "A bar goes on the one of its place");
    require(pieces[1].y.amounts == std::pair(0.0, 5.0), "And not on those of others");
    require(pieces[3].y.amounts == std::pair(0.0, -4.0), "What is below zero goes down from it");

    require(!pieces[0].roundsEnd && pieces[2].roundsEnd, "Only the outer end of a stack is round");
    require(pieces[3].roundsEnd && pieces[1].roundsEnd, "That of each side, and of each place");
    require(!pieces[2].roundsStart, "Where the values start it is flat");

    std::vector parts{bar("Jan", 10), bar("Jan", 30)};
    for (auto &mark : parts) {
        mark.stacking = MarkStackingMethod::Normalized;
    }
    require(chartPieces(parts)[1].y.amounts == std::pair(25.0, 100.0), "As parts of a hundred");
    for (auto &mark : parts) {
        mark.stacking = MarkStackingMethod::Center;
    }
    require(chartPieces(parts)[0].y.amounts == std::pair(-20.0, -10.0), "Around the middle");

    std::vector sides{bar("Jan", 10), bar("Jan", 30)};
    sides[0].positionBy = {"Kind", "A"};
    sides[1].positionBy = {"Kind", "B"};
    const auto beside = chartPieces(sides);
    require(
        beside[1].y.amounts == std::pair(0.0, 30.0) && beside[1].position == 1 && beside[1].positions == 2,
        "Side by side they do not stack"
    );
    const std::vector rows{
        ChartMark{.x = {"Amount", 3}, .y = {"Month", "Jan"}}, ChartMark{.x = {"Amount", 2}}
    };
    const auto across = chartPieces(rows);
    require(!across[0].isVertical && !across[1].isVertical, "A number over a category goes to a side");
    require(across[1].y.empty(), "Without a place it takes all of it");
}

void placesValues() {
    auto scale = PositionScale::categories({"a", "b", "c", "d"});
    scale.setRange(0, 200);
    require(near(*scale.position(Plottable("b")), 75), "A category is in the middle of its part");
    require(scale.range(Plottable("d")) == std::pair(150.0, 200.0), "Which goes from here to there");
    require(!scale.position(Plottable("e")), "One that is not there has no place");
    require(scale.value(149) == Plottable("c"), "A place is of a category");
    auto up = PositionScale::continuous(0, 50, ChartScale::Type::Linear, 1, false);
    up.setRange(100, 0);
    require(near(up.position(10.0), 80) && near(*up.value(80).number(), 10), "Up from the bottom and back");
    for (const auto type :
         {ChartScale::Type::Logarithmic,
          ChartScale::Type::SquareRoot,
          ChartScale::Type::Power,
          ChartScale::Type::SymmetricLogarithmic}) {
        auto curved = PositionScale::continuous(1, 1000, type, 2, false);
        curved.setRange(0, 300);
        require(near(curved.position(1.0), 0) && near(curved.position(1000.0), 300), "The ends are the same");
        require(near(*curved.value(curved.position(42.0)).number(), 42), "What is between them comes back");
    }
    auto decades = PositionScale::continuous(1, 1000, ChartScale::Type::Logarithmic, 1, false);
    decades.setRange(0, 300);
    require(near(decades.position(10.0), 100), "Each decade takes the same");
}

void countsTime() {
    using namespace std::chrono;
    const auto day = [](int year, unsigned month, unsigned date) {
        return CalendarMoment(local_days(std::chrono::year(year) / month / date));
    };
    const auto when = day(2028, 2, 29) + hours(13) + minutes(45);
    require(startOf(when, CalendarUnit::Hour, Sunday) == day(2028, 2, 29) + hours(13), "The hour");
    require(startOf(when, CalendarUnit::Week, Monday) == day(2028, 2, 28), "A week that starts on Monday");
    require(startOf(when, CalendarUnit::Week, Sunday) == day(2028, 2, 27), "And on Sunday");
    require(startOf(when, CalendarUnit::Quarter, Sunday) == day(2028, 1, 1), "The quarter");
    require(adding(when, CalendarUnit::Year, 1) == day(2029, 2, 28) + hours(13) + minutes(45), "A leap day");
    require(
        adding(day(2026, 11, 30), CalendarUnit::Month, 3) == day(2027, 2, 28), "Over the end of the year"
    );
    require(adding(day(2026, 3, 1), CalendarUnit::Month, -1) == day(2026, 2, 1), "And back");

    const std::vector marks{
        ChartMark{.x = {"Day", day(2026, 2, 14), CalendarUnit::Month}, .y = {"Amount", 1}}
    };
    const auto x = chartPieces(marks)[0].x;
    require(
        x.isUnit && x.amounts == std::pair(secondsOf(day(2026, 2, 1)), secondsOf(day(2026, 3, 1))),
        "A bar of a month takes all of it"
    );
}

void curves() {
    const std::vector<lightmorph::Point> points{{0, 0}, {10, 10}, {20, 10}, {30, 0}};
    for (const auto method :
         {InterpolationMethod::linear(),
          InterpolationMethod::monotone(),
          InterpolationMethod::catmullRom(),
          InterpolationMethod::cardinal(),
          InterpolationMethod::stepStart(),
          InterpolationMethod::stepCenter(),
          InterpolationMethod::stepEnd()}) {
        lightmorph::Path line;
        addCurve(line, points, method);
        lightmorph::Path back;
        addCurve(back, points, method, false, true);
        const auto &forwards = line.data().points;
        auto backwards = back.data().points;
        std::ranges::reverse(backwards);
        require(forwards.size() == backwards.size(), "The way back has the same corners");
        for (size_t index = 0; index < forwards.size(); ++index) {
            require(
                near(forwards[index].x, backwards[index].x) && near(forwards[index].y, backwards[index].y),
                "In the same places"
            );
        }
        for (const auto &point : forwards) {
            require(std::isfinite(point.x) && std::isfinite(point.y), "They are all finite");
        }
    }
    lightmorph::Path monotone;
    addCurve(monotone, points, InterpolationMethod::monotone());
    const auto box = *monotone.boundingBox();
    require(box.origin.y >= -1e-6 && box.size.height <= 10 + 1e-6, "It stays within the values");
    // Two values at the same place, and one alone.
    lightmorph::Path same;
    addCurve(same, std::vector<lightmorph::Point>{{0, 0}, {0, 0}, {5, 5}}, InterpolationMethod::catmullRom());
    for (const auto &point : same.data().points) {
        require(std::isfinite(point.x), "A repeated point is no trouble");
    }
}

void sectors() {
    const double turn = 2 * std::numbers::pi;
    const auto right = *sectorPath({0, 0}, 0, 10, 0, turn / 4, 0, 0).boundingBox();
    require(
        near(right.origin.x, 0, 1e-3) && near(right.origin.y, -10, 1e-3) &&
            near(right.size.width, 10, 1e-3) && near(right.size.height, 10, 1e-3),
        "The first quarter is up and to the right"
    );
    const auto inset = *sectorPath({0, 0}, 5, 10, 0, turn / 4, 1, 2).boundingBox();
    require(
        near(inset.origin.x, 1, 1e-3) && inset.origin.y > -10,
        "Its sides leave room and its corners are round"
    );
    require(sectorPath({0, 0}, 5, 10, 1, 1, 0, 0).empty(), "Nothing takes no place");
    require(sectorPath({0, 0}, 5, 10, 0, 0.01, 3, 2).empty(), "Nor one thinner than its inset");
    require(!sectorPath({0, 0}, 5, 10, 0, turn, 0, 2).empty(), "One alone is the whole ring");
    for (double sweep = 0.02; sweep < turn; sweep += 0.13) {
        const auto path = sectorPath({0, 0}, 6, 10, 0.4, 0.4 + sweep, 0.5, 3);
        for (const auto &point : path.data().points) {
            const double distance = std::hypot(point.x, point.y);
            // The handles of an arc go out of it, up to a seventh of its radius.
            require(std::isfinite(distance) && distance < 11.5 && distance > 5, "It stays in its ring");
        }
    }
}

// The lowest and the highest value of a chart, and what Swift Charts makes of them on iOS 27 and macOS 26:
// where the axis starts, where it ends and its step.
constexpr double numbers[][5] = {
    {0, 0.03, 0, 0.03, 0.01},
    {0, 0.7, 0, 0.8, 0.2},
    {0, 1, 0, 1, 0.5},
    {0, 1.5, 0, 1.5, 0.5},
    {0, 2, 0, 2, 0.5},
    {0, 3, 0, 3, 1},
    {0, 4, 0, 4, 1},
    {0, 5, 0, 6, 2},
    {0, 6, 0, 6, 2},
    {0, 7, 0, 8, 2},
    {0, 8, 0, 8, 2},
    {0, 9, 0, 10, 5},
    {0, 10, 0, 10, 5},
    {0, 11, 0, 15, 5},
    {0, 12, 0, 15, 5},
    {0, 14, 0, 15, 5},
    {0, 15, 0, 15, 5},
    {0, 16, 0, 20, 5},
    {0, 18, 0, 20, 5},
    {0, 20, 0, 20, 5},
    {0, 21, 0, 30, 10},
    {0, 24, 0, 30, 10},
    {0, 25, 0, 30, 10},
    {0, 26, 0, 30, 10},
    {0, 30, 0, 30, 10},
    {0, 31, 0, 40, 10},
    {0, 35, 0, 40, 10},
    {0, 40, 0, 40, 10},
    {0, 41, 0, 60, 20},
    {0, 45, 0, 60, 20},
    {0, 50, 0, 60, 20},
    {0, 51, 0, 60, 20},
    {0, 60, 0, 60, 20},
    {0, 61, 0, 75, 25},
    {0, 70, 0, 75, 25},
    {0, 75, 0, 75, 25},
    {0, 80, 0, 80, 20},
    {0, 81, 0, 100, 25},
    {0, 90, 0, 100, 25},
    {0, 93, 0, 100, 25},
    {0, 99, 0, 100, 25},
    {0, 100, 0, 100, 25},
    {0, 101, 0, 150, 50},
    {0, 110, 0, 150, 50},
    {0, 120, 0, 150, 50},
    {0, 150, 0, 150, 50},
    {0, 199, 0, 200, 50},
    {0, 200, 0, 200, 50},
    {0, 201, 0, 300, 100},
    {0, 250, 0, 300, 100},
    {0, 320, 0, 400, 100},
    {0, 400, 0, 400, 100},
    {0, 499, 0, 600, 200},
    {0, 510, 0, 600, 200},
    {0, 640, 0, 750, 250},
    {0, 800, 0, 800, 200},
    {0, 999, 0, 1000, 250},
    {0, 1000, 0, 1000, 250},
    {0, 1234, 0, 1500, 500},
    {0, 5678, 0, 6000, 2000},
    {0, 12345, 0, 15000, 5000},
    {0, 999999, 0, 1000000, 250000},
    {0, 3200000, 0, 4000000, 1000000},
    {1, 12, 0, 15, 5},
    {3, 7, 0, 8, 2},
    {20, 80, 0, 80, 20},
    {34, 93, 0, 100, 25},
    {50, 60, 0, 60, 20},
    {90, 100, 0, 100, 25},
    {95, 100, 0, 100, 25},
    {99, 101, 0, 150, 50},
    {100, 110, 0, 150, 50},
    {100, 200, 0, 200, 50},
    {-5, 5, -5, 5, 5},
    {-30, 80, -50, 100, 50},
    {-93, 0, -100, 0, 25},
    {-93, -40, -100, 0, 25},
    {1000, 1100, 0, 1500, 500},
    {1500, 9000, 0, 10000, 2500},
    {0.1, 0.35, 0, 0.4, 0.1},
    {1000000, 4000000, 0, 4000000, 1000000},
    {12, 48, 0, 60, 20},
    {7, 63, 0, 75, 25},
    {2000, 2026, 0, 3000, 1000},
    {65, 72, 0, 75, 25},
    {40, 90, 0, 100, 25},
    {45, 90, 0, 100, 25},
    {-1, 1, -1, 1, 0.5},
};

// Where the days of a chart start, how many seconds they last, and what Swift Charts marks: how many, and how
// far from the start the first and the last one are.
struct Span {
    int start;
    long long length;
    size_t count;
    long long first;
    long long last;
};

constexpr long long starts[] = {1772496000, 1767225600, 1779009600};

constexpr Span spans[] = {
    {0, 900, 4, 0, 900},
    {0, 3600, 5, 0, 3600},
    {0, 10800, 4, 0, 10800},
    {0, 21600, 3, 0, 21600},
    {0, 43200, 5, 0, 43200},
    {0, 86400, 5, 0, 86400},
    {0, 172800, 5, 0, 172800},
    {0, 259200, 4, 0, 259200},
    {0, 432000, 3, 0, 345600},
    {0, 604800, 4, 0, 518400},
    {0, 864000, 6, 0, 864000},
    {0, 1209600, 2, 432000, 1036800},
    {0, 1814400, 3, 432000, 1641600},
    {0, 2678400, 4, 432000, 2246400},
    {0, 3888000, 3, 1036800, 3456000},
    {0, 5270400, 4, 1036800, 4665600},
    {0, 7948800, 3, 2505600, 7776000},
    {0, 12960000, 4, 2505600, 10368000},
    {0, 15638400, 5, 2505600, 13046400},
    {0, 23328000, 4, 5097600, 20995200},
    {0, 31449600, 4, 7776000, 31363200},
    {0, 43200000, 2, 15724800, 31363200},
    {0, 63158400, 4, 15724800, 62985600},
    {0, 103680000, 3, 26265600, 89424000},
    {0, 172800000, 5, 26265600, 152496000},
    {0, 345600000, 5, 57801600, 310262400},
    {0, 777600000, 4, 152496000, 625881600},
    {0, 1123200000, 3, 310262400, 941414400},
    {1, 900, 4, 0, 900},
    {1, 3600, 5, 0, 3600},
    {1, 10800, 4, 0, 10800},
    {1, 21600, 3, 0, 21600},
    {1, 43200, 5, 0, 43200},
    {1, 86400, 5, 0, 86400},
    {1, 172800, 5, 0, 172800},
    {1, 259200, 4, 0, 259200},
    {1, 432000, 3, 0, 345600},
    {1, 604800, 4, 0, 518400},
    {1, 864000, 6, 0, 864000},
    {1, 1209600, 2, 259200, 864000},
    {1, 1814400, 3, 259200, 1468800},
    {1, 2678400, 5, 259200, 2678400},
    {1, 3888000, 3, 864000, 3283200},
    {1, 5270400, 4, 864000, 4492800},
    {1, 7948800, 4, 0, 7776000},
    {1, 12960000, 5, 0, 10368000},
    {1, 15638400, 4, 0, 15638400},
    {1, 23328000, 5, 0, 20995200},
    {1, 31449600, 4, 0, 23587200},
    {1, 43200000, 3, 0, 31536000},
    {1, 63158400, 5, 0, 63072000},
    {1, 103680000, 4, 0, 94694400},
    {1, 172800000, 3, 0, 126230400},
    {1, 345600000, 3, 0, 315532800},
    {1, 777600000, 5, 0, 631152000},
    {1, 1123200000, 4, 0, 946684800},
    {2, 900, 4, 0, 900},
    {2, 3600, 5, 0, 3600},
    {2, 10800, 3, 2400, 9600},
    {2, 21600, 6, 2400, 20400},
    {2, 43200, 4, 9600, 42000},
    {2, 86400, 4, 20400, 85200},
    {2, 172800, 4, 42000, 171600},
    {2, 259200, 3, 52800, 225600},
    {2, 432000, 5, 52800, 398400},
    {2, 604800, 3, 139200, 484800},
    {2, 864000, 5, 139200, 830400},
    {2, 1209600, 2, 571200, 1176000},
    {2, 1814400, 3, 571200, 1780800},
    {2, 2678400, 4, 571200, 2385600},
    {2, 3888000, 3, 1176000, 3595200},
    {2, 5270400, 4, 1176000, 4804800},
    {2, 7948800, 3, 1262400, 6532800},
    {2, 12960000, 5, 1262400, 11803200},
    {2, 15638400, 3, 3854400, 14481600},
    {2, 23328000, 4, 3854400, 19752000},
    {2, 31449600, 4, 6532800, 30120000},
    {2, 43200000, 5, 6532800, 38068800},
    {2, 63158400, 4, 14481600, 61742400},
    {2, 103680000, 3, 19752000, 82910400},
    {2, 172800000, 5, 19752000, 145982400},
    {2, 345600000, 5, 51288000, 303748800},
    {2, 777600000, 5, 145982400, 777134400},
    {2, 1123200000, 3, 303748800, 934900800},
};

void marksAsApple() {
    for (const auto &[low, high, lower, upper, step] : numbers) {
        const double from = std::min(low, 0.0);
        const double to = std::max(high, 0.0);
        const auto stride = roundStride(from, to);
        const double room = step * 1e-6;
        require(
            near(stride.number, step, room) && near(multipleBelow(from, stride), lower, room) &&
                near(multipleAbove(to, stride), upper, room),
            "An axis of numbers goes as Apple's"
        );
    }
    for (const auto &span : spans) {
        const auto start = static_cast<double>(starts[span.start]);
        const auto end = start + static_cast<double>(span.length);
        const auto values = multiples(start, end, momentStride(start, end));
        require(
            values.size() == span.count && near(values.front() - start, static_cast<double>(span.first), 1) &&
                near(values.back() - start, static_cast<double>(span.last), 1),
            "An axis of dates goes as Apple's"
        );
    }
}

void writesValues() {
    require(numberText(0, 0.5) == "0" && numberText(0.5, 0.5) == "0.5", "Zero has no decimals");
    require(decades(1, 1000, false) == std::vector<double>{1, 10, 100, 1000}, "Every power of ten");
    require(decades(-100, 10, true) == std::vector<double>{-100, -10, 0, 10}, "At both sides of zero");
    require(
        near(decadeBeyond(34, true, false), 100) && near(decadeBeyond(34, false, false), 10) &&
            near(decadeBeyond(-930, false, true), -1000),
        "A logarithmic scale ends at a power of ten"
    );
    const auto month = CalendarMoment(std::chrono::local_days(std::chrono::year(2025) / 3 / 1));
    const AxisStride months{.unit = CalendarUnit::Month};
    const CalendarLocale locale;
    require(momentText(month, months, locale) == "Mar", "A month in one year has only its name");
    require(momentText(month, months, locale, true) == "Mar 2025", "And its year among others");
}

void drawsSymbols() {
    using enum ChartSymbol::Shape;
    for (const auto shape : {Circle, Square, Triangle, Diamond, Pentagon, Plus, Cross, Asterisk}) {
        const auto box = symbolPath(shape, {50, 20}, 100).boundingBox().value();
        // As tall as wide or almost, and in the middle.
        require(
            near(box.origin.x + box.size.width / 2, 50, 0.01) &&
                near(box.origin.y + box.size.height / 2, 20, 0.2) && box.size.width > 9 &&
                box.size.width < 14,
            "A symbol goes around its place, as large as the others"
        );
    }
    const auto circle = symbolPath(Circle, {}, 16 * std::numbers::pi).boundingBox().value();
    require(near(circle.size.width, 8, 0.01), "The size of a symbol is the area of its circle");
}
} // namespace

int main() {
    marksAsApple();
    writesValues();
    drawsSymbols();
    stacks();
    placesValues();
    countsTime();
    curves();
    sectors();
}
