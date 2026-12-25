//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Colors/Internal/GradientDrawing.h"
#include "UiUi/Traits/TraitCollection.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace uiui::detail {
namespace {
constexpr size_t geometryCount = 4;
constexpr size_t stopCount = 5;
} // namespace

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
    ipr::GradientLayer &layer,
    Gradient::Kind kind,
    std::span<const double> data,
    ipr::Rect rect,
    ipr::Rect covered
) {
    struct Stop {
        double location;
        ipr::Color color;
    };

    std::vector<Stop> stops;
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
    const ipr::Point center{
        rect.origin.x + data[0] * rect.size.width, rect.origin.y + data[1] * rect.size.height
    };
    ipr::Rect frame = covered;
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
    const auto unit = [&](ipr::Point point) {
        return ipr::Point{
            (point.x - frame.origin.x) / frame.size.width, (point.y - frame.origin.y) / frame.size.height
        };
    };
    const auto relocate = [&](auto &&location) {
        for (auto &stop : stops) {
            stop.location = std::clamp(location(stop.location), 0.0, 1.0);
        }
    };
    const auto start = unit(center);
    ipr::Point end = start;
    switch (kind) {
        case Gradient::Kind::Linear: {
            // The layer's bands cross its diagonal, not the line itself, unless the end moves to correct it.
            const double x = (data[2] - data[0]) * rect.size.width;
            const double y = (data[3] - data[1]) * rect.size.height;
            const double length = std::max(x * x + y * y, 1e-9);
            const ipr::Point slope{x * frame.size.width / length, y * frame.size.height / length};
            const double squared = std::max(slope.x * slope.x + slope.y * slope.y, 1e-18);
            end = {start.x + slope.x / squared, start.y + slope.y / squared};
            layer.setType(ipr::GradientType::Axial);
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
            layer.setType(ipr::GradientType::Radial);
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
            layer.setType(ipr::GradientType::Conic);
            break;
        }
    }
    if (stops.size() == 1) {
        stops.push_back(stops.front());
    }
    std::vector<ipr::Color> colors;
    std::vector<double> locations;
    for (const auto &stop : stops) {
        colors.push_back(stop.color);
        locations.push_back(stop.location);
    }
    layer.setColors(std::move(colors));
    layer.setLocations(std::move(locations));
    layer.setPremultiplied(true);
    layer.setStartPoint(start);
    layer.setEndPoint(end);
    layer.setBounds({0, 0, frame.size.width, frame.size.height});
    layer.setPosition({frame.origin.x + frame.size.width / 2, frame.origin.y + frame.size.height / 2});
}
} // namespace uiui::detail
