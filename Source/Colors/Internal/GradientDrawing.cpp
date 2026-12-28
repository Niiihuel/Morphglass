//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Colors/Internal/GradientDrawing.h"
#include "Morphglass/Traits/TraitCollection.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace morphglass::detail {
namespace {
constexpr size_t geometryCount = 4;
constexpr size_t stopCount = 5;
// Between two colors, which leaves less than one level of an eight-bit channel to what the layer mixes.
constexpr int mixedCount = 8;

struct Perceived {
    double lightness;
    double a;
    double b;
};

// The Oklab color space: https://bottosson.github.io/posts/oklab
Perceived perceived(const lightmorph::Color &color) {
    const auto linear = [](double value) {
        return value <= 0.04045 ? value / 12.92 : std::pow((value + 0.055) / 1.055, 2.4);
    };
    const double red = linear(color.red);
    const double green = linear(color.green);
    const double blue = linear(color.blue);
    const double l = std::cbrt(0.4122214708 * red + 0.5363325363 * green + 0.0514459929 * blue);
    const double m = std::cbrt(0.2119034982 * red + 0.6806995451 * green + 0.1073969566 * blue);
    const double s = std::cbrt(0.0883024619 * red + 0.2817188376 * green + 0.6299787005 * blue);
    return {
        0.2104542553 * l + 0.7936177850 * m - 0.0040720468 * s,
        1.9779984951 * l - 2.4285922050 * m + 0.4505937099 * s,
        0.0259040371 * l + 0.7827717662 * m - 0.8086757660 * s
    };
}

lightmorph::Color displayed(const Perceived &color, double alpha) {
    const auto cubed = [](double value) { return value * value * value; };
    const double l = cubed(color.lightness + 0.3963377774 * color.a + 0.2158037573 * color.b);
    const double m = cubed(color.lightness - 0.1055613458 * color.a - 0.0638541728 * color.b);
    const double s = cubed(color.lightness - 0.0894841775 * color.a - 1.2914855480 * color.b);
    const auto encoded = [](double value) {
        value = std::clamp(value, 0.0, 1.0);
        return static_cast<float>(
            value <= 0.0031308 ? value * 12.92 : 1.055 * std::pow(value, 1 / 2.4) - 0.055
        );
    };
    return {
        encoded(4.0767416621 * l - 3.3077115913 * m + 0.2309699292 * s),
        encoded(-1.2684380046 * l + 2.6097574011 * m - 0.3413193965 * s),
        encoded(-0.0041960863 * l - 0.7034186147 * m + 1.7076147010 * s),
        static_cast<float>(alpha)
    };
}
} // namespace

lightmorph::Color mixed(const lightmorph::Color &from, const lightmorph::Color &to, double fraction) {
    const auto first = perceived(from);
    const auto second = perceived(to);
    const double alpha = std::lerp(from.alpha, to.alpha, fraction);
    // A color weighs as much as it covers, or a clear one would tint the others.
    const double share = alpha > 0 ? fraction * to.alpha / alpha : fraction;
    return displayed(
        {std::lerp(first.lightness, second.lightness, share),
         std::lerp(first.a, second.a, share),
         std::lerp(first.b, second.b, share)},
        alpha
    );
}

void setColorStops(lightmorph::GradientLayer &layer, const std::vector<ColorStop> &stops) {
    std::vector<lightmorph::Color> colors;
    std::vector<double> locations;
    for (size_t index = 0; index < stops.size(); ++index) {
        const auto &stop = stops[index];
        colors.push_back(stop.color);
        locations.push_back(stop.location);
        if (index + 1 == stops.size()) {
            break;
        }
        const auto &next = stops[index + 1];
        const auto &from = stop.color;
        const auto &to = next.color;
        if (next.location <= stop.location ||
            (from.red == to.red && from.green == to.green && from.blue == to.blue)) {
            continue;
        }
        for (int step = 1; step < mixedCount; ++step) {
            const double fraction = static_cast<double>(step) / mixedCount;
            colors.push_back(mixed(from, to, fraction));
            locations.push_back(std::lerp(stop.location, next.location, fraction));
        }
    }
    layer.setColors(std::move(colors));
    layer.setLocations(std::move(locations));
    layer.setPremultiplied(true);
}

void appendGradientData(std::vector<double> &data, const Gradient &gradient, const TraitCollection &traits) {
    data.insert(data.end(), gradient.geometry().begin(), gradient.geometry().end());
    for (const auto &stop : gradient.stops()) {
        const auto color = stop.color.components(traits);
        data.insert(data.end(), {stop.location, color.red, color.green, color.blue, color.alpha});
    }
}

size_t gradientDataSize(const Gradient &gradient) {
    return geometryCount + gradient.stops().size() * stopCount;
}

void drawGradient(
    lightmorph::GradientLayer &layer,
    Gradient::Kind kind,
    std::span<const double> data,
    lightmorph::Rect rect,
    lightmorph::Rect covered
) {
    std::vector<ColorStop> stops;
    for (size_t index = geometryCount; index + stopCount <= data.size(); index += stopCount) {
        const auto channel = [&](size_t offset) {
            return static_cast<float>(std::clamp(data[index + offset], 0.0, 1.0));
        };
        stops.push_back({data[index], {channel(1), channel(2), channel(3), channel(4)}});
    }
    if (stops.empty() || rect.size.width <= 0 || rect.size.height <= 0) {
        layer.setColors({});
        return;
    }
    const lightmorph::Point center{
        rect.origin.x + data[0] * rect.size.width, rect.origin.y + data[1] * rect.size.height
    };
    lightmorph::Rect frame = covered;
    if (kind == Gradient::Kind::Angular) {
        // The layer measures angles in its own proportions, which a square leaves as they are.
        const double side = 2 * std::max(
                                    {center.x - covered.origin.x,
                                     covered.origin.x + covered.size.width - center.x,
                                     center.y - covered.origin.y,
                                     covered.origin.y + covered.size.height - center.y,
                                     1.0}
                                );
        frame = {center.x - side / 2, center.y - side / 2, side, side};
    }
    const auto unit = [&](lightmorph::Point point) {
        return lightmorph::Point{
            (point.x - frame.origin.x) / frame.size.width, (point.y - frame.origin.y) / frame.size.height
        };
    };
    const auto relocate = [&](auto &&location) {
        for (auto &stop : stops) {
            stop.location = std::clamp(location(stop.location), 0.0, 1.0);
        }
    };
    const auto start = unit(center);
    lightmorph::Point end = start;
    switch (kind) {
        case Gradient::Kind::Linear: {
            // The layer's bands cross its diagonal, not the line itself, unless the end moves to correct it.
            const double x = (data[2] - data[0]) * rect.size.width;
            const double y = (data[3] - data[1]) * rect.size.height;
            const double length = std::max(x * x + y * y, 1e-9);
            const lightmorph::Point slope{x * frame.size.width / length, y * frame.size.height / length};
            const double squared = std::max(slope.x * slope.x + slope.y * slope.y, 1e-18);
            end = {start.x + slope.x / squared, start.y + slope.y / squared};
            layer.setType(lightmorph::GradientType::Axial);
            break;
        }
        case Gradient::Kind::Radial:
        case Gradient::Kind::Elliptical: {
            const bool points = kind == Gradient::Kind::Radial;
            const double inner = std::max(0.0, std::min(data[2], data[3]));
            const double outer = std::max(std::max(data[2], data[3]), 1e-6);
            if (data[2] > data[3]) {
                relocate([](double location) { return 1 - location; });
                std::reverse(stops.begin(), stops.end());
            }
            relocate([&](double location) { return (inner + location * (outer - inner)) / outer; });
            end.x += outer * (points ? 1 : rect.size.width) / frame.size.width;
            end.y += outer * (points ? 1 : rect.size.height) / frame.size.height;
            layer.setType(lightmorph::GradientType::Radial);
            break;
        }
        case Gradient::Kind::Angular: {
            constexpr double turn = 2 * std::numbers::pi;
            double from = data[2];
            double sweep = data[3] - data[2];
            if (sweep < 0) {
                from += sweep;
                sweep = -sweep;
                relocate([](double location) { return 1 - location; });
                std::reverse(stops.begin(), stops.end());
            }
            if (sweep > turn) {
                // Only the last turn is left to see.
                const double hidden = 1 - turn / sweep;
                from += sweep - turn;
                relocate([&](double location) { return (location - hidden) / (1 - hidden); });
            } else {
                const double part = sweep / turn;
                relocate([&](double location) { return location * part; });
                if (part < 1) {
                    const auto first = stops.front().color;
                    stops.push_back({(1 + part) / 2, stops.back().color});
                    stops.push_back({(1 + part) / 2, first});
                }
            }
            end = {start.x + std::cos(from) / 2, start.y + std::sin(from) / 2};
            layer.setType(lightmorph::GradientType::Conic);
            break;
        }
    }
    if (stops.size() == 1) {
        stops.push_back(stops.front());
    }
    setColorStops(layer, stops);
    layer.setStartPoint(start);
    layer.setEndPoint(end);
    layer.setBounds({0, 0, frame.size.width, frame.size.height});
    layer.setPosition({frame.origin.x + frame.size.width / 2, frame.origin.y + frame.size.height / 2});
}
} // namespace morphglass::detail
