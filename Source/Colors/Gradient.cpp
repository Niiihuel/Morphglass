//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Colors/Gradient.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace morphglass {
Gradient::Gradient(Kind kind, Stops stops, std::vector<double> geometry)
    : kind_(kind), stops_(std::move(stops)), geometry_(std::move(geometry)) {
    const auto finite = [](double value) { return std::isfinite(value); };
    if (stops_.empty() || !std::all_of(geometry_.begin(), geometry_.end(), finite) ||
        !std::all_of(stops_.begin(), stops_.end(), [](const auto &stop) {
            return stop.location >= 0 && stop.location <= 1;
        })) {
        throw std::invalid_argument("A gradient has stops between 0 and 1 and a finite geometry");
    }
    std::stable_sort(stops_.begin(), stops_.end(), [](const auto &a, const auto &b) {
        return a.location < b.location;
    });
}

Gradient::Stops Gradient::evenly(const std::vector<Color> &colors) {
    Stops stops;
    for (const auto &color : colors) {
        const auto index = static_cast<double>(stops.size());
        stops.push_back({color, colors.size() < 2 ? 0 : index / static_cast<double>(colors.size() - 1)});
    }
    return stops;
}

Gradient Gradient::linear(Stops stops, lightmorph::Point start, lightmorph::Point end) {
    return {Kind::Linear, std::move(stops), {start.x, start.y, end.x, end.y}};
}

Gradient Gradient::radial(Stops stops, double startRadius, double endRadius, lightmorph::Point center) {
    return {Kind::Radial, std::move(stops), {center.x, center.y, startRadius, endRadius}};
}

Gradient Gradient::elliptical(Stops stops, double startRadius, double endRadius, lightmorph::Point center) {
    return {Kind::Elliptical, std::move(stops), {center.x, center.y, startRadius, endRadius}};
}

Gradient Gradient::angular(Stops stops, double startAngle, double endAngle, lightmorph::Point center) {
    return {Kind::Angular, std::move(stops), {center.x, center.y, startAngle, endAngle}};
}
} // namespace morphglass
