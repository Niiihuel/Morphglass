//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/Canvas/CanvasDemo.h"
#include "Morphglass/Text/CalendarLocale/CalendarLocale.h"
#include "Morphglass/Views/Canvas/Canvas.h"
#include "Morphglass/Views/TimelineView/TimelineView.h"
#include <cmath>
#include <numbers>

using namespace morphglass;

namespace {
constexpr double pi = std::numbers::pi;

lightmorph::Path line(lightmorph::path::Vec2 from, lightmorph::path::Vec2 to) {
    lightmorph::Path path;
    path.moveToPoint(from);
    path.addLineToPoint(to);
    return path;
}

lightmorph::Path circle(double x, double y, double radius) {
    return lightmorph::Path::ellipse({x - radius, y - radius, 2 * radius, 2 * radius});
}

AttributedString
text(const std::string &string, double size, FontWeight weight, Color color = Color::label()) {
    TextAttributes attributes;
    attributes.font = Font::systemFont(size, weight);
    attributes.foregroundColor = std::move(color);
    return AttributedString(string, attributes);
}

void drawClock(GraphicsContext &context, lightmorph::Size size, double seconds) {
    const double radius = std::min(size.width, size.height) / 2 - 8;
    context.translateBy(size.width / 2, size.height / 2);
    context.fill(circle(0, 0, radius), Color::tertiarySystemFill());
    for (int hour = 1; hour <= 12; ++hour) {
        const double angle = hour * pi / 6;
        context.draw(
            text(std::to_string(hour), radius * 0.17, FontWeight::Medium),
            lightmorph::Point{std::sin(angle) * radius * 0.82, -std::cos(angle) * radius * 0.82}
        );
    }
    const auto hand = [&](double turn, double length, double width, Color color, double tail) {
        auto turned = context;
        turned.rotateBy(turn * 2 * pi);
        turned.stroke(
            line({0, tail * radius}, {0, -length * radius}),
            color,
            {.lineWidth = width, .lineCap = lightmorph::path::LineCap::Round}
        );
    };
    hand(seconds / 43200, 0.45, 5, Color::label(), 0);
    hand(std::fmod(seconds, 3600) / 3600, 0.68, 4, Color::label(), 0);
    hand(std::fmod(seconds, 60) / 60, 0.75, 1.5, Color::systemOrange(), 0.15);
    context.fill(circle(0, 0, 4), Color::systemOrange());
}

// The local time of day. The calendar has no seconds, which are the same everywhere.
double secondsOfDay(TimelineSchedule::Date date) {
    const auto minutes = currentCalendarDate().time_since_epoch().count() / 60 % 1440;
    const double seconds = std::fmod(std::chrono::duration<double>(date.time_since_epoch()).count(), 60);
    return static_cast<double>(minutes) * 60 + seconds;
}

void drawWaves(GraphicsContext &context, lightmorph::Size size, double time) {
    const Color colors[] = {Color::systemPurple(), Color::systemBlue(), Color::systemTeal()};
    for (int wave = 0; wave < 3; ++wave) {
        lightmorph::Path path;
        const auto height = [&](double x) {
            const double phase = x / size.width * 2 * pi * (1 + wave * 0.35) + time * (1.2 + wave * 0.5);
            const double envelope = std::sin(x / size.width * pi);
            return size.height / 2 + std::sin(phase) * envelope * size.height * (0.36 - wave * 0.08);
        };
        constexpr int curves = 16;
        const double step = size.width / curves;
        path.moveToPoint({0, height(0)});
        for (int curve = 0; curve < curves; ++curve) {
            // The curve leaves and arrives with the slope of the wave.
            const double from = curve * step;
            const double to = from + step;
            const auto slope = [&](double x) { return (height(x + 0.5) - height(x - 0.5)) * step / 3; };
            path.addCurveToPoint(
                {to, height(to)},
                {from + step / 3, height(from) + slope(from)},
                {to - step / 3, height(to) - slope(to)}
            );
        }
        context.stroke(
            path,
            colors[wave],
            {.lineWidth = 3,
             .lineCap = lightmorph::path::LineCap::Round,
             .lineJoin = lightmorph::path::LineJoin::Round}
        );
    }
}

void drawEverything(GraphicsContext &context, lightmorph::Size size) {
    const double column = size.width / 4;
    const double y = size.height / 2 - 10;
    const auto caption = [&](int index, const char *string) {
        context.draw(
            text(string, 12, FontWeight::Regular, Color::secondaryLabel()),
            lightmorph::Point{column * (index + 0.5), size.height - 16}
        );
    };
    // What is drawn in a clip.
    auto clipped = context;
    clipped.clip(circle(column / 2, y, 30));
    clipped.fill(
        lightmorph::Path::rectangle({0, 0, column, size.height}),
        Gradient::linear(Gradient::evenly({Color::systemYellow(), Color::systemPink()}))
    );
    for (int stripe = 0; stripe < 7; ++stripe) {
        const double x = column / 2 - 45 + stripe * 14;
        clipped.stroke(
            line({x, y + 40}, {x + 30, y - 40}), Color::white().withAlphaComponent(0.5), {.lineWidth = 4}
        );
    }
    caption(0, "Clip");
    // Two shapes that are transparent as one.
    context.stroke(
        line({column * 1.1, y}, {column * 1.9, y}), Color::label(), {.lineWidth = 2, .dash = {4, 4}}
    );
    auto group = context;
    group.setOpacity(0.6);
    group.drawLayer([&](GraphicsContext &layer) {
        layer.fill(circle(column * 1.5 - 12, y, 22), Color::systemGreen());
        layer.fill(circle(column * 1.5 + 12, y, 22), Color::systemBlue());
    });
    caption(1, "Layer");
    // A hole in a layer, and its shadow.
    auto shaded = context;
    shaded.setShadow(GraphicsContext::Shadow{Color::systemIndigo(), 8, {0, 4}});
    shaded.drawLayer([&](GraphicsContext &layer) {
        layer.fill(circle(column * 2.5, y, 28), Color::systemIndigo());
        layer.setBlendMode(GraphicsContext::BlendMode::DestinationOut);
        layer.fill(circle(column * 2.5, y, 13), Color::black());
    });
    caption(2, "Hole");
    auto blurred = context;
    blurred.setBlur(5);
    blurred.fill(circle(column * 3.5, y, 24), Color::systemOrange());
    context.draw(
        Image::systemNamed("sun.max.fill", ImageSymbolConfiguration::withPointSize(26)),
        lightmorph::Point{column * 3.5, y}
    );
    caption(3, "Blur");
}

std::shared_ptr<View> animated(
    double interval, std::function<void(GraphicsContext &, lightmorph::Size, TimelineSchedule::Date)> draw
) {
    const auto date = std::make_shared<TimelineSchedule::Date>();
    const auto canvas =
        Canvas::create([date, draw = std::move(draw)](GraphicsContext &context, lightmorph::Size size) {
            draw(context, size, *date);
        });
    return TimelineView::create(
        interval > 0 ? TimelineSchedule::periodic({}, interval) : TimelineSchedule::animation(),
        canvas,
        [canvas = canvas.get(), date](TimelineSchedule::Date next) {
            *date = next;
            canvas->setNeedsDisplay();
        }
    );
}
} // namespace

std::vector<GallerySection> canvasDemoSections() {
    return {
        {"Every Second",
         {GalleryRow::card(
             animated(
                 1,
                 [](GraphicsContext &context, lightmorph::Size size, TimelineSchedule::Date date) {
                     drawClock(context, size, std::floor(secondsOfDay(date) + 0.01));
                 }
             ),
             220
         )},
         "A canvas in a timeline: nothing is drawn between one second and the next."},
        {"Every Frame",
         {GalleryRow::card(
             animated(
                 0,
                 [](GraphicsContext &context, lightmorph::Size size, TimelineSchedule::Date date) {
                     drawWaves(
                         context,
                         size,
                         std::fmod(std::chrono::duration<double>(date.time_since_epoch()).count(), 1000)
                     );
                 }
             ),
             110
         )},
         ""},
        {"Graphics Context", {GalleryRow::card(Canvas::create(drawEverything), 130)}, ""}
    };
}
