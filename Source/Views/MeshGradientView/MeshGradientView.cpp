//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Views/MeshGradientView/MeshGradientView.h"
#include "Source/Images/Internal/PixelImageSource.h"
#include "Morphglass/Animation/ViewAnimation/ViewAnimation.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>

namespace morphglass {
namespace {
// Colors without edges stay smooth when a small image is enlarged.
constexpr int side = 96;
// The parts of each patch along one axis.
constexpr int divisions = 12;

struct Vertex {
    double x = 0;
    double y = 0;
    lightmorph::Color color;
};

lightmorph::Color mix(const lightmorph::Color &from, const lightmorph::Color &to, double fraction) {
    const auto amount = static_cast<float>(fraction);
    return {
        std::lerp(from.red, to.red, amount),
        std::lerp(from.green, to.green, amount),
        std::lerp(from.blue, to.blue, amount),
        std::lerp(from.alpha, to.alpha, amount)
    };
}

// The weights of four values in a row at a fraction between the middle ones (Catmull and Rom's spline).
std::array<double, 4> weights(double t) {
    const double t2 = t * t;
    const double t3 = t2 * t;
    return {(-t3 + 2 * t2 - t) / 2, (3 * t3 - 5 * t2 + 2) / 2, (-3 * t3 + 4 * t2 + t) / 2, (t3 - t2) / 2};
}

struct Canvas {
    std::vector<uint8_t> pixels = std::vector<uint8_t>(side * side * 4);

    void set(int x, int y, const lightmorph::Color &color) {
        const auto channel = [&](float value) {
            return static_cast<uint8_t>(std::lround(std::clamp(value * color.alpha, 0.0f, 1.0f) * 255));
        };
        auto *pixel = pixels.data() + (y * side + x) * 4;
        pixel[0] = channel(color.blue);
        pixel[1] = channel(color.green);
        pixel[2] = channel(color.red);
        pixel[3] = static_cast<uint8_t>(std::lround(std::clamp(color.alpha, 0.0f, 1.0f) * 255));
    }

    void fill(const Vertex &a, const Vertex &b, const Vertex &c) {
        const double area = (b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y);
        if (std::abs(area) < 1e-9) {
            return;
        }
        const auto [left, right] = std::minmax({a.x, b.x, c.x});
        const auto [top, bottom] = std::minmax({a.y, b.y, c.y});
        const auto first = [](double value) { return std::max(0, static_cast<int>(std::floor(value))); };
        const auto last = [](double value) { return std::min(side - 1, static_cast<int>(std::ceil(value))); };
        constexpr double edge = -1e-6;
        for (int y = first(top); y <= last(bottom); ++y) {
            for (int x = first(left); x <= last(right); ++x) {
                const double px = x + 0.5;
                const double py = y + 0.5;
                const double v = ((px - a.x) * (c.y - a.y) - (c.x - a.x) * (py - a.y)) / area;
                const double w = ((b.x - a.x) * (py - a.y) - (px - a.x) * (b.y - a.y)) / area;
                if (v >= edge && w >= edge && v + w <= 1 - edge) {
                    const double sum = v + w;
                    set(x, y, mix(a.color, sum > 0 ? mix(b.color, c.color, w / sum) : a.color, sum));
                }
            }
        }
    }
};
} // namespace

std::shared_ptr<MeshGradientView> MeshGradientView::create(
    size_t width, size_t height, std::vector<lightmorph::Point> points, std::vector<Color> colors
) {
    if (width < 2 || height < 2 || points.size() != width * height || colors.size() != points.size()) {
        throw std::invalid_argument("A mesh has a point and a color at each of its crossings");
    }
    auto view = std::make_shared<MeshGradientView>();
    view->width_ = width;
    view->height_ = height;
    view->points_ = std::move(points);
    view->colors_ = std::move(colors);
    view->change(false);
    return view;
}

MeshGradientView::~MeshGradientView() = default;

void MeshGradientView::setPoints(std::vector<lightmorph::Point> points, bool animated) {
    if (points.size() != points_.size()) {
        throw std::invalid_argument("A mesh keeps its number of points");
    }
    points_ = std::move(points);
    change(animated);
}

void MeshGradientView::setColors(std::vector<Color> colors, bool animated) {
    if (colors.size() != colors_.size()) {
        throw std::invalid_argument("A mesh keeps its number of points");
    }
    colors_ = std::move(colors);
    change(animated);
}

void MeshGradientView::setAnimationDuration(double duration) {
    duration_ = std::max(0.0, duration);
}

void MeshGradientView::setMeshBackgroundColor(Color color) {
    background_ = std::move(color);
    draw();
}

void MeshGradientView::setSmoothsColors(bool smooths) {
    smooths_ = smooths;
    draw();
}

void MeshGradientView::change(bool animated) {
    startPoints_ = shownPoints_;
    startColors_ = shownColors_;
    timestamp_.reset();
    progress_ = animated && window() && duration_ > 0 && !startPoints_.empty() ? 0 : 1;
    if (progress_ < 1) {
        setNeedsAnimationUpdate();
        return;
    }
    draw();
}

bool MeshGradientView::advanceAnimations(double timestamp) {
    if (progress_ >= 1) {
        return false;
    }
    if (timestamp_) {
        progress_ = std::min(1.0, progress_ + std::max(0.0, timestamp - *timestamp_) / duration_);
    }
    timestamp_ = timestamp;
    draw();
    return progress_ < 1;
}

void MeshGradientView::traitCollectionDidChange(const TraitCollection &previous) {
    View::traitCollectionDidChange(previous);
    if (previous.hasDifferentColorAppearance(traitCollection())) {
        draw();
    }
}

void MeshGradientView::draw() {
    const auto traits = traitCollection();
    shownPoints_ = points_;
    shownColors_.clear();
    for (const auto &color : colors_) {
        shownColors_.push_back(color.components(traits));
    }
    if (progress_ < 1) {
        const double fraction = ViewAnimation::progress(AnimationCurve::EaseInOut, progress_);
        for (size_t index = 0; index < shownPoints_.size(); ++index) {
            const auto &from = startPoints_[index];
            auto &point = shownPoints_[index];
            point = {std::lerp(from.x, point.x, fraction), std::lerp(from.y, point.y, fraction)};
            shownColors_[index] = mix(startColors_[index], shownColors_[index], fraction);
        }
    }
    Canvas canvas;
    const auto background = background_.components(traits);
    for (int y = 0; y < side; ++y) {
        for (int x = 0; x < side; ++x) {
            canvas.set(x, y, background);
        }
    }
    const auto columns = static_cast<int>(width_);
    const auto rows = static_cast<int>(height_);
    // Past the edges the mesh goes on as it was, so that the edges stay straight between their points.
    const auto point = [&](int column, int row) {
        const auto at = [&](int c, int r) { return shownPoints_[static_cast<size_t>(r * columns + c)]; };
        const int c = std::clamp(column, 0, columns - 1);
        const int r = std::clamp(row, 0, rows - 1);
        auto result = at(c, r);
        if (c != column) {
            const auto inner = at(c == 0 ? 1 : columns - 2, r);
            result = {2 * result.x - inner.x, 2 * result.y - inner.y};
        }
        if (r != row) {
            const auto edge = at(c, r);
            const auto inner = at(c, r == 0 ? 1 : rows - 2);
            result = {result.x + edge.x - inner.x, result.y + edge.y - inner.y};
        }
        return result;
    };
    const auto color = [&](int column, int row) {
        return shownColors_[static_cast<size_t>(row * columns + column)];
    };
    std::array<Vertex, (divisions + 1) * (divisions + 1)> vertices;
    for (int row = 0; row + 1 < rows; ++row) {
        for (int column = 0; column + 1 < columns; ++column) {
            for (int j = 0; j <= divisions; ++j) {
                const double v = static_cast<double>(j) / divisions;
                const auto vertical = weights(v);
                for (int i = 0; i <= divisions; ++i) {
                    const double u = static_cast<double>(i) / divisions;
                    const auto horizontal = weights(u);
                    Vertex vertex;
                    for (int y = 0; y < 4; ++y) {
                        for (int x = 0; x < 4; ++x) {
                            const auto value = point(column + x - 1, row + y - 1);
                            const double weight =
                                horizontal[static_cast<size_t>(x)] * vertical[static_cast<size_t>(y)] * side;
                            vertex.x += value.x * weight;
                            vertex.y += value.y * weight;
                        }
                    }
                    const double s = smooths_ ? u * u * (3 - 2 * u) : u;
                    const double t = smooths_ ? v * v * (3 - 2 * v) : v;
                    vertex.color =
                        mix(mix(color(column, row), color(column + 1, row), s),
                            mix(color(column, row + 1), color(column + 1, row + 1), s),
                            t);
                    vertices[static_cast<size_t>(j * (divisions + 1) + i)] = vertex;
                }
            }
            for (int j = 0; j < divisions; ++j) {
                for (int i = 0; i < divisions; ++i) {
                    const auto *corner = vertices.data() + j * (divisions + 1) + i;
                    canvas.fill(corner[0], corner[1], corner[divisions + 1]);
                    canvas.fill(corner[1], corner[divisions + 2], corner[divisions + 1]);
                }
            }
        }
    }
    layer()->setContent(
        std::make_shared<lightmorph::ImageContent>(
            std::make_shared<detail::PixelImageSource>(lightmorph::Size{side, side}, std::move(canvas.pixels))
        )
    );
}
} // namespace morphglass
