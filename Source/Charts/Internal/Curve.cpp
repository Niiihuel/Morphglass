//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Charts/Internal/Curve.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace morphglass::detail {
namespace {
using lightmorph::Point;

struct Piece {
    Point first;
    Point second;
    Point end;
    bool isStraight = false;
};

Point between(Point a, Point b, double part) {
    return {a.x + (b.x - a.x) * part, a.y + (b.y - a.y) * part};
}

double sign(double value) {
    return value < 0 ? -1 : 1;
}

// The slopes of Fritsch and Carlson, which keep a curve within its values.
std::vector<double> monotoneSlopes(std::span<const Point> points) {
    const size_t count = points.size();
    const auto secant = [&](size_t index) {
        const double width = points[index + 1].x - points[index].x;
        return width == 0 ? 0 : (points[index + 1].y - points[index].y) / width;
    };
    std::vector<double> slopes(count);
    for (size_t index = 1; index + 1 < count; ++index) {
        const double before = points[index].x - points[index - 1].x;
        const double after = points[index + 1].x - points[index].x;
        const double first = secant(index - 1);
        const double second = secant(index);
        const double middle = before + after == 0 ? 0 : (first * after + second * before) / (before + after);
        slopes[index] = (sign(first) + sign(second)) *
                        std::min({std::abs(first), std::abs(second), std::abs(middle) / 2});
    }
    slopes[0] = count > 2 ? (3 * secant(0) - slopes[1]) / 2 : secant(0);
    slopes[count - 1] = count > 2 ? (3 * secant(count - 2) - slopes[count - 2]) / 2 : secant(0);
    return slopes;
}

// Barry and Goldman's form with the knots a power of the distances apart.
std::pair<Point, Point> catmullRom(Point before, Point start, Point end, Point after, double alpha) {
    const auto distance = [&](Point a, Point b) { return std::pow(std::hypot(b.x - a.x, b.y - a.y), alpha); };
    const double first = distance(before, start);
    const double middle = distance(start, end);
    const double last = distance(end, after);
    // A point that repeats has no direction of its own.
    constexpr double nothing = 1e-9;
    auto one = start;
    auto two = end;
    if (first > nothing && std::hypot(before.x - start.x, before.y - start.y) > nothing) {
        const double a = 2 * first * first + 3 * first * middle + middle * middle;
        const double n = 3 * first * (first + middle);
        one = {
            (start.x * a - before.x * middle * middle + end.x * first * first) / n,
            (start.y * a - before.y * middle * middle + end.y * first * first) / n
        };
    }
    if (last > nothing && std::hypot(after.x - end.x, after.y - end.y) > nothing) {
        const double b = 2 * last * last + 3 * last * middle + middle * middle;
        const double m = 3 * last * (last + middle);
        two = {
            (end.x * b + start.x * last * last - after.x * middle * middle) / m,
            (end.y * b + start.y * last * last - after.y * middle * middle) / m
        };
    }
    return {one, two};
}

std::vector<Piece> pieces(std::span<const Point> points, InterpolationMethod method) {
    std::vector<Piece> result;
    const auto straight = [&](Point to) { result.push_back({{}, {}, to, true}); };
    const auto slopes =
        method.kind == InterpolationMethod::Kind::Monotone ? monotoneSlopes(points) : std::vector<double>();
    for (size_t index = 0; index + 1 < points.size(); ++index) {
        const auto start = points[index];
        const auto end = points[index + 1];
        const auto before = index > 0 ? points[index - 1] : start;
        const auto after = index + 2 < points.size() ? points[index + 2] : end;
        switch (method.kind) {
            case InterpolationMethod::Kind::Linear:
                straight(end);
                break;
            case InterpolationMethod::Kind::Monotone: {
                const double third = (end.x - start.x) / 3;
                result.push_back(
                    {{start.x + third, start.y + third * slopes[index]},
                     {end.x - third, end.y - third * slopes[index + 1]},
                     end}
                );
                break;
            }
            case InterpolationMethod::Kind::CatmullRom: {
                const auto [one, two] = catmullRom(before, start, end, after, method.parameter);
                result.push_back({one, two, end});
                break;
            }
            case InterpolationMethod::Kind::Cardinal: {
                const double part = (1 - method.parameter) / 6;
                result.push_back(
                    {{start.x + (end.x - before.x) * part, start.y + (end.y - before.y) * part},
                     {end.x - (after.x - start.x) * part, end.y - (after.y - start.y) * part},
                     end}
                );
                break;
            }
            case InterpolationMethod::Kind::StepStart:
                straight({start.x, end.y});
                straight(end);
                break;
            case InterpolationMethod::Kind::StepCenter: {
                const double middle = between(start, end, 0.5).x;
                straight({middle, start.y});
                straight({middle, end.y});
                straight(end);
                break;
            }
            case InterpolationMethod::Kind::StepEnd:
                straight({end.x, start.y});
                straight(end);
                break;
        }
    }
    return result;
}
} // namespace

void addCurve(
    lightmorph::Path &path,
    std::span<const Point> points,
    InterpolationMethod method,
    bool continues,
    bool backwards
) {
    if (points.empty()) {
        return;
    }
    const auto line = pieces(points, method);
    const auto start = [&](Point point) {
        if (continues) {
            path.addLineToPoint({point.x, point.y});
        } else {
            path.moveToPoint({point.x, point.y});
        }
    };
    const auto add = [&](const Piece &piece, Point first, Point second, Point end) {
        if (piece.isStraight) {
            path.addLineToPoint({end.x, end.y});
        } else {
            path.addCurveToPoint({end.x, end.y}, {first.x, first.y}, {second.x, second.y});
        }
    };
    if (!backwards) {
        start(points.front());
        for (const auto &piece : line) {
            add(piece, piece.first, piece.second, piece.end);
        }
        return;
    }
    start(points.back());
    for (size_t index = line.size(); index-- > 0;) {
        add(line[index],
            line[index].second,
            line[index].first,
            index > 0 ? line[index - 1].end : points.front());
    }
}
} // namespace morphglass::detail
