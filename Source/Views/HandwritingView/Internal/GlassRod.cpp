//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Views/HandwritingView/Internal/GlassRod.h"
#include "Path/PathGeometry.h"
#include <algorithm>
#include <cmath>

namespace morphglass::detail::handwriting {
namespace {
// How far each part goes back over the one before it, in pixels.
constexpr double overlap = 3;

// How far the shadow goes, in radii.
constexpr double shadowReach = 0.45;

uint8_t byte(float value) {
    return static_cast<uint8_t>(std::clamp(value, 0.0f, 1.0f) * 255 + 0.5f);
}

// The columns of a row where from <= slope * x + offset <= to.
void narrow(double slope, double offset, double from, double to, double &left, double &right) {
    if (std::abs(slope) < 1e-9) {
        if (offset < from || offset > to) {
            right = left - 1;
        }
        return;
    }
    const auto [first, last] = std::minmax({(from - offset) / slope, (to - offset) / slope});
    left = std::max(left, first);
    right = std::min(right, last);
}
} // namespace

std::vector<PenPoint> penPoints(const lightmorph::Path &path, double step) {
    std::vector<PenPoint> points;
    double along = 0;
    for (const auto &subpath : lightmorph::path::subpathsOf(path.data())) {
        bool isStart = true;
        for (const auto &curve : subpath.segments) {
            const double length = (curve.p[1] - curve.p[0]).length() + (curve.p[2] - curve.p[1]).length() +
                                  (curve.p[3] - curve.p[2]).length();
            const int parts = std::max(1, static_cast<int>(std::ceil(length / step)));
            for (int part = 0; part <= parts; ++part) {
                const auto place = curve.at(static_cast<double>(part) / parts);
                // The direction from a little before to a little after.
                const auto before = curve.at(std::max(0.0, (part - 0.5) / parts));
                const auto after = curve.at(std::min(1.0, (part + 0.5) / parts));
                const double size = std::max(1e-12, (after - before).length());
                if (!isStart) {
                    along += std::hypot(place.x - points.back().x, place.y - points.back().y);
                }
                PenPoint point{
                    place.x, place.y, (after.x - before.x) / size, (after.y - before.y) / size, along, isStart
                };
                point.isCorner =
                    part == 0 && !isStart &&
                    point.headingX * points.back().headingX + point.headingY * points.back().headingY < 0.8;
                points.push_back(point);
                isStart = false;
            }
        }
    }
    return points;
}

GlassRod::GlassRod(size_t width, size_t height, double radius, bool isClear)
    : width_(width), height_(height), radius_(radius), isClear_(isClear), samples_(width * height),
      under_(width * height), map_(width * height * 4), light_(width * height * 4),
      written_{width, height, 0, 0} {
    for (size_t index = 0; index < map_.size(); index += 4) {
        // Nothing covered, and no bend.
        map_[index + 1] = map_[index + 2] = 128;
        map_[index + 3] = 255;
    }
}

double GlassRod::reach(double radius) {
    return radius * (1 + shadowReach) + 1;
}

void GlassRod::draw(const std::vector<PenPoint> &points, double distance) {
    changed_ = {width_, height_, 0, 0};
    for (; next_ < points.size(); ++next_) {
        const auto &point = points[next_];
        if (point.isStart) {
            if (point.along > distance) {
                break;
            }
            drawEnd(point);
            continue;
        }
        const auto &previous = points[next_ - 1];
        const bool continues = !previous.isStart && !previous.isCorner;
        if (point.along > distance) {
            const double fraction =
                std::clamp((distance - previous.along) / (point.along - previous.along), 0.0, 1.0);
            auto tip = point;
            tip.x = std::lerp(previous.x, point.x, fraction);
            tip.y = std::lerp(previous.y, point.y, fraction);
            tip.along = distance;
            drawPart(previous, tip, continues);
            if (!goesOver(tip)) {
                drawEnd(tip);
            }
            break;
        }
        drawPart(previous, point, continues);
        // The rod is round where the pen stops, or turns so much that its parts leave gaps.
        const double turn = std::abs(point.headingX * previous.headingY - point.headingY * previous.headingX);
        const bool isEnd = next_ + 1 == points.size() || points[next_ + 1].isStart;
        if (turn * reach(radius_) > overlap || ((point.isCorner || isEnd) && !goesOver(previous))) {
            drawEnd(point);
        }
    }
    refresh();
}

void GlassRod::finish() {
    samples_ = {};
    under_ = {};
}

bool GlassRod::goesOver(const PenPoint &point) const {
    const double x = point.x + point.headingX * radius_;
    const double y = point.y + point.headingY * radius_;
    if (x < 0 || y < 0 || x >= static_cast<double>(width_) || y >= static_cast<double>(height_)) {
        return false;
    }
    const auto &ahead = samples_[static_cast<size_t>(y) * width_ + static_cast<size_t>(x)];
    return ahead.distance >= 0 && ahead.distance < 0.3 * radius_ + 1 &&
           ahead.along < point.along - 4 * radius_ &&
           std::abs(ahead.normalX * point.headingX + ahead.normalY * point.headingY) < 0.35;
}

void GlassRod::take(size_t x, size_t y, const Sample &sample) {
    auto &shown = samples_[y * width_ + x];
    const bool isNear = shown.distance >= 0 && sample.along - shown.along < 4 * radius_;
    // It goes back over its own line, as at the foot of an m.
    const bool isSame = shown.distance >= 0 && std::abs(sample.distance - shown.distance) < 0.75f &&
                        sample.normalX * shown.normalX + sample.normalY * shown.normalY > 0.9f;
    if (isNear || isSame) {
        if (sample.distance >= shown.distance) {
            if (isSame) {
                shown.along = std::max(shown.along, sample.along);
            }
            return;
        }
    } else if (shown.distance >= 0) {
        under_[y * width_ + x] = shade(shown, under_[y * width_ + x]);
    }
    shown = sample;
    changed_ = {
        std::min(changed_[0], x),
        std::min(changed_[1], y),
        std::max(changed_[2], x + 1),
        std::max(changed_[3], y + 1)
    };
}

void GlassRod::drawPart(const PenPoint &from, const PenPoint &to, bool continues) {
    const double x = to.x - from.x;
    const double y = to.y - from.y;
    const double length = std::hypot(x, y);
    if (length < 1e-6) {
        return;
    }
    const double directionX = x / length;
    const double directionY = y / length;
    const double limit = reach(radius_);
    const double back = continues ? overlap : 0;
    const double top = std::min(from.y, to.y) - limit - back;
    const double bottom = std::max(from.y, to.y) + limit + back;
    for (auto row = static_cast<int>(std::max(0.0, std::floor(top)));
         row < static_cast<int>(height_) && row < bottom;
         ++row) {
        const double dy = row + 0.5 - from.y;
        double left = 0;
        double right = static_cast<double>(width_) - 1;
        const double origin = 0.5 - from.x;
        narrow(directionX, origin * directionX + dy * directionY, -back, length, left, right);
        narrow(-directionY, -origin * directionY + dy * directionX, -limit, limit, left, right);
        for (auto column = static_cast<int>(std::ceil(left)); column <= right; ++column) {
            const double dx = column + origin;
            const double fraction = std::clamp((dx * directionX + dy * directionY) / length, 0.0, 1.0);
            const double side = dy * directionX - dx * directionY;
            // Across the line, as it turns from one end to the other.
            const double acrossX = -std::lerp(from.headingY, to.headingY, fraction);
            const double acrossY = std::lerp(from.headingX, to.headingX, fraction);
            const double size = std::copysign(std::max(1e-6, std::hypot(acrossX, acrossY)), side);
            take(
                static_cast<size_t>(column),
                static_cast<size_t>(row),
                {static_cast<float>(std::abs(side)),
                 static_cast<float>(acrossX / size),
                 static_cast<float>(acrossY / size),
                 static_cast<float>(std::lerp(from.along, to.along, fraction))}
            );
        }
    }
}

void GlassRod::drawEnd(const PenPoint &point) {
    const double limit = reach(radius_);
    const auto first = [&](double value) {
        return static_cast<int>(std::max(0.0, std::floor(value - limit)));
    };
    for (int row = first(point.y); row < static_cast<int>(height_) && row < point.y + limit; ++row) {
        for (int column = first(point.x); column < static_cast<int>(width_) && column < point.x + limit;
             ++column) {
            const double dx = column + 0.5 - point.x;
            const double dy = row + 0.5 - point.y;
            const double distance = std::hypot(dx, dy);
            if (distance <= limit) {
                const double size = std::max(1e-6, distance);
                take(
                    static_cast<size_t>(column),
                    static_cast<size_t>(row),
                    {static_cast<float>(distance),
                     static_cast<float>(dx / size),
                     static_cast<float>(dy / size),
                     static_cast<float>(point.along)}
                );
            }
        }
    }
}

GlassRod::Shade GlassRod::shade(const Sample &sample, const Shade &under) const {
    if (sample.distance < 0) {
        return under;
    }
    const auto radius = static_cast<float>(radius_);
    const float covered = std::clamp(radius - sample.distance + 0.5f, 0.0f, 1.0f);
    // From the middle of the rod to its edge, and how much its surface faces who looks.
    const float across = std::min(1.0f, sample.distance / radius);
    const float facing = std::sqrt(1 - across * across);
    Shade result;
    // A thick rod turns over what is behind it, and more so towards its edges.
    const float look =
        isClear_ ? across * (0.25f + 0.75f * across * across) : across * (0.2f + 0.25f * across * across);
    const float mapX = 0.5f - 0.5f * sample.normalX * look;
    const float mapY = 0.5f - 0.5f * sample.normalY * look;
    // The edge between a rod and the one under it is smooth too.
    const float over = under.map[2] > 0 ? covered : 1.0f;
    result.map = {
        std::lerp(under.map[0], mapX, over),
        std::lerp(under.map[1], mapY, over),
        covered + under.map[2] * (1 - covered)
    };
    // The light comes from above, a little from the left.
    const float x = sample.normalX * across;
    const float y = sample.normalY * across;
    const float above = -0.47f * x - 0.88f * y;
    const float edge = across * across * across * across;
    float bright = 0;
    float dark = 0;
    if (isClear_) {
        // A sharp reflection, and the light that comes out on the other side after crossing the glass.
        const float glint = std::pow(std::max(0.0f, 0.78f * above + 0.63f * facing), 18.0f);
        const float through = std::pow(std::max(0.0f, -0.92f * above + 0.39f * facing), 20.0f);
        // What crosses it spreads towards the far side.
        const float spread = std::clamp(0.35f - above, 0.0f, 1.0f) * across;
        bright = std::min(1.0f, 0.95f * glint + 0.6f * through + 0.24f * spread);
        dark = 0.6f * edge * edge + 0.16f * std::max(0.0f, above) * across;
    } else {
        // Wax lets the light in: only its edges shine, on both sides.
        const float glint = std::pow(std::max(0.0f, 0.66f * above + 0.75f * facing), 9.0f);
        bright = 0.16f * glint + 0.3f * edge * std::abs(above);
        dark = 0.07f * across * across * std::clamp(0.1f - above, 0.0f, 1.0f);
    }
    const float alpha = (bright + dark * (1 - bright)) * covered;
    // Its shadow, on what is behind it and on the rods it goes over.
    const float outside =
        std::clamp((sample.distance - radius) / (radius * static_cast<float>(shadowReach)), 0.0f, 1.0f);
    const float shadow = (isClear_ ? 0.05f : 0.13f) * (1 - outside) * (1 - outside) * (1 - covered);
    // What the rod under it reflects does not show through.
    const float rest = (1 - covered) * (1 - shadow);
    // Glass is violet at its edges.
    const std::array<float, 3> shade =
        isClear_ ? std::array{0.25f, 0.12f, 0.6f} : std::array{0.12f, 0.1f, 0.16f};
    for (size_t channel = 0; channel < shade.size(); ++channel) {
        const float own = bright + dark * (1 - bright) * shade[channel];
        result.color[channel] = own * covered + under.color[channel] * rest;
    }
    result.alpha = std::min(1.0f, alpha + shadow + under.alpha * rest);
    return result;
}

void GlassRod::refresh() {
    written_ = {
        std::min(written_[0], changed_[0]),
        std::min(written_[1], changed_[1]),
        std::max(written_[2], changed_[2]),
        std::max(written_[3], changed_[3])
    };
    for (size_t y = changed_[1]; y < changed_[3]; ++y) {
        for (size_t x = changed_[0]; x < changed_[2]; ++x) {
            const size_t index = y * width_ + x;
            if (samples_[index].distance < 0) {
                continue;
            }
            const auto result = shade(samples_[index], under_[index]);
            map_[index * 4] = byte(result.map[2]);
            map_[index * 4 + 1] = byte(result.map[1]);
            map_[index * 4 + 2] = byte(result.map[0]);
            for (size_t channel = 0; channel < result.color.size(); ++channel) {
                light_[index * 4 + 2 - channel] = byte(result.color[channel]);
            }
            light_[index * 4 + 3] = byte(result.alpha);
        }
    }
}
} // namespace morphglass::detail::handwriting
