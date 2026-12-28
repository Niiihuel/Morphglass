//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Charts/Internal/ChartPlot.h"
#include "Source/Animation/ViewAnimation/Internal/ViewAnimationState.h"
#include "Source/Charts/Internal/Curve.h"
#include "Source/Views/ShapeView/PathArc.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <unordered_map>

namespace morphglass::detail {
namespace {
constexpr double turn = 2 * std::numbers::pi;
// Half of a label at the end of an axis goes out of the chart, and so does a symbol at the edge of the plot.
constexpr double margin = 40;

// The numbers of each corner.
size_t stride(ChartItem::Kind kind) {
    return kind == ChartItem::Kind::Area ? 4 : 2;
}

bool isLine(const ChartItem &item) {
    return item.kind == ChartItem::Kind::Line || item.kind == ChartItem::Kind::Area;
}

std::vector<lightmorph::Point> places(std::span<const double> numbers, size_t stride, size_t offset) {
    std::vector<lightmorph::Point> result;
    result.reserve(numbers.size() / stride);
    for (size_t index = 0; index + stride <= numbers.size(); index += stride) {
        result.push_back({numbers[index + offset], numbers[index + offset + 1]});
    }
    return result;
}

} // namespace

lightmorph::Path roundedPolygon(const std::vector<lightmorph::Point> &corners, double radius) {
    lightmorph::Path path;
    const size_t count = corners.size();
    for (size_t index = 0; index < count; ++index) {
        const auto &corner = corners[index];
        const auto side = [&](const lightmorph::Point &other) {
            const double x = other.x - corner.x;
            const double y = other.y - corner.y;
            const double length = std::hypot(x, y);
            return lightmorph::Point{x / length, y / length};
        };
        const auto back = side(corners[(index + count - 1) % count]);
        const auto ahead = side(corners[(index + 1) % count]);
        const auto along = [&](const lightmorph::Point &side, double distance) {
            return lightmorph::path::Vec2{corner.x + side.x * distance, corner.y + side.y * distance};
        };
        // Those that point inwards stay sharp.
        const bool isRound = radius > 0 && back.x * ahead.y - back.y * ahead.x < 0;
        const double turned =
            std::numbers::pi - std::acos(std::clamp(back.x * ahead.x + back.y * ahead.y, -1.0, 1.0));
        const double start = isRound ? radius * std::tan(turned / 2) : 0;
        if (index == 0) {
            path.moveToPoint(along(back, start));
        } else {
            path.addLineToPoint(along(back, start));
        }
        if (isRound) {
            const double handle = start - radius * std::tan(turned / 4) * 4 / 3;
            path.addCurveToPoint(along(ahead, start), along(back, handle), along(ahead, handle));
        }
    }
    path.closeSubpath();
    return path;
}

// The shapes of Swift Charts, measured in iOS 27 for an area of one: that of a circle, and the rest look as
// large as it.
static double circleRadius(double area, double inset) {
    return std::max(0.0, std::sqrt(std::max(0.0, area) / std::numbers::pi) - inset);
}

lightmorph::Path symbolPath(ChartSymbol::Shape shape, lightmorph::Point center, double area, double inset) {
    const double scale = std::sqrt(std::max(0.0, area));
    const double corner = 0.1445 * scale;
    // As many corners at the same distance, the first one on top.
    const auto polygon = [&](int count, double radius, double down = 0, double first = 0) {
        radius = std::max(0.0, radius * scale - inset / std::cos(std::numbers::pi / count));
        std::vector<lightmorph::Point> corners;
        for (int index = 0; index < count; ++index) {
            const double angle = turn * (index + first) / count;
            corners.push_back(
                {center.x + std::sin(angle) * radius, center.y - std::cos(angle) * radius + down * scale}
            );
        }
        return roundedPolygon(corners, std::max(0.0, corner - inset));
    };
    // Bars that cross in the middle.
    const auto star = [&](int count, double length, double thickness, double first, double corner) {
        std::vector<lightmorph::Point> corners;
        const double half = turn / count / 2;
        const double inner = thickness / 2 / std::sin(half);
        const auto add = [&](double angle, double along, double across) {
            corners.push_back(
                {center.x + (std::sin(angle) * along + std::cos(angle) * across) * scale,
                 center.y + (std::sin(angle) * across - std::cos(angle) * along) * scale}
            );
        };
        for (int index = 0; index < count; ++index) {
            const double angle = turn * (index + first) / count;
            add(angle, length, -thickness / 2);
            add(angle, length, thickness / 2);
            add(angle + half, inner, 0);
        }
        return roundedPolygon(corners, corner * scale);
    };
    switch (shape) {
        case ChartSymbol::Shape::Circle: {
            const double radius = circleRadius(area, inset);
            return lightmorph::Path::ellipse({center.x - radius, center.y - radius, 2 * radius, 2 * radius});
        }
        case ChartSymbol::Shape::Square:
            return polygon(4, 0.7298, 0, 0.5);
        case ChartSymbol::Shape::Triangle:
            return polygon(3, 0.8319, 0.1360);
        case ChartSymbol::Shape::Diamond:
            return polygon(4, 0.6786);
        case ChartSymbol::Shape::Pentagon:
            return polygon(5, 0.6697, 0.0471);
        case ChartSymbol::Shape::Plus:
            return star(4, 0.6420, 0.4224, 0, 0.1445);
        case ChartSymbol::Shape::Cross:
            return star(4, 0.6580, 0.4224, 0.5, 0.1445);
        case ChartSymbol::Shape::Asterisk:
            return star(6, 0.6578, 0.3355, 0, 0.1067);
    }
    return {};
}

lightmorph::Path sectorPath(
    lightmorph::Point center,
    double inner,
    double outer,
    double start,
    double end,
    double inset,
    double cornerRadius
) {
    lightmorph::Path path;
    const double sweep = std::min(end - start, turn);
    outer = std::max(outer, 0.0);
    inner = std::clamp(inner, 0.0, outer);
    if (sweep <= 0 || outer <= 0) {
        return path;
    }
    const auto fraction = [](double angle) { return angle / turn - 0.25; };
    if (sweep > turn - 1e-9) {
        addArc(path, center, outer, fraction(start), 1);
        path.closeSubpath();
        if (inner > 0) {
            lightmorph::Path hole;
            addArc(hole, center, inner, fraction(start), -1);
            hole.closeSubpath();
            path.appendPath(hole);
        }
        return path;
    }
    // Half of a sector is smaller than a half turn, so this is where its sides are the furthest apart.
    const double opening = sweep < std::numbers::pi ? std::sin(sweep / 2) : 1;
    if (outer * opening <= inset) {
        return path;
    }
    const auto at = [&](double distance, double angle) {
        return lightmorph::path::Vec2{
            center.x + std::sin(angle) * distance, center.y - std::cos(angle) * distance
        };
    };
    // The angle between a side and a point this far from the center, and that far from the side's own line.
    const auto offset = [](double away, double distance) {
        return distance > 0 ? std::asin(std::clamp(away / distance, -1.0, 1.0)) : 0.0;
    };
    const bool hasHole = inner * opening > inset;
    const double thickness = outer - inner;
    const double wide =
        std::max(0.0, std::min({cornerRadius, thickness / 2, (outer * opening - inset) / (1 + opening)}));
    const double narrow =
        !hasHole ? 0
                 : std::max(
                       0.0,
                       std::min(
                           {cornerRadius,
                            thickness / 2,
                            opening < 1 ? (inner * opening - inset) / (1 - opening) : thickness / 2}
                       )
                   );
    // A corner is a part of a circle that touches the side and the arc.
    const auto addCorner = [&](double distance, double angle, double radius, double from, double sweep) {
        const auto place = at(distance, angle);
        addArc(path, {place.x, place.y}, radius, fraction(from), sweep / turn);
    };
    const double outerTurn = offset(inset + wide, outer - wide);
    const double innerTurn = offset(inset + narrow, inner + narrow);
    const double quarter = std::numbers::pi / 2;
    if (wide > 0) {
        addCorner(outer - wide, start + outerTurn, wide, start - quarter, quarter + outerTurn);
    }
    const double outerStart = start + (wide > 0 ? outerTurn : offset(inset, outer));
    const double outerEnd = end - (wide > 0 ? outerTurn : offset(inset, outer));
    addArc(path, center, outer, fraction(outerStart), (outerEnd - outerStart) / turn);
    if (wide > 0) {
        addCorner(outer - wide, end - outerTurn, wide, end - outerTurn, quarter + outerTurn);
    }
    if (!hasHole) {
        // The sides meet before the center.
        path.addLineToPoint(at(opening > 0 ? inset / opening : 0, (start + end) / 2));
        path.closeSubpath();
        return path;
    }
    if (narrow > 0) {
        addCorner(inner + narrow, end - innerTurn, narrow, end + quarter, quarter - innerTurn);
    }
    const double innerStart = start + (narrow > 0 ? innerTurn : offset(inset, inner));
    const double innerEnd = end - (narrow > 0 ? innerTurn : offset(inset, inner));
    addArc(path, center, inner, fraction(innerEnd), (innerStart - innerEnd) / turn);
    if (narrow > 0) {
        addCorner(
            inner + narrow,
            start + innerTurn,
            narrow,
            start + innerTurn + std::numbers::pi,
            quarter - innerTurn
        );
    }
    path.closeSubpath();
    return path;
}

std::shared_ptr<ChartPlot> ChartPlot::create() {
    const std::shared_ptr<ChartPlot> view(new ChartPlot());
    view->setUserInteractionEnabled(false);
    view->canvas_ = Canvas::create([plot = view.get()](GraphicsContext &context, lightmorph::Size) {
        plot->draw(context);
    });
    view->addSubview(view->canvas_);
    return view;
}

size_t ChartPlot::count(const ChartItem &item) {
    // Its opacity, and its color when it is one.
    return item.numbers.size() + 1 + (std::holds_alternative<Color>(item.paint) ? 4 : 0);
}

void ChartPlot::append(std::vector<double> &data, const ChartItem &item, bool isShown) const {
    data.insert(data.end(), item.numbers.begin(), item.numbers.end());
    data.push_back(isShown ? item.opacity : 0);
    if (const auto *color = std::get_if<Color>(&item.paint)) {
        const auto shown = color->components(traitCollection());
        data.insert(data.end(), {shown.red, shown.green, shown.blue, shown.alpha});
    }
}

void ChartPlot::show(std::vector<ChartItem> items, const std::function<double(const ChartItem &)> &travel) {
    const auto move = [&](const ChartItem &item, std::span<double> numbers, double way) {
        if (travel && item.axisValue) {
            const double distance = travel(item) * way;
            for (size_t index = item.isVertical ? 1 : 0; index < numbers.size(); index += 2) {
                numbers[index] += distance;
            }
        }
    };
    if (ViewAnimationState::currentAnimationDuration() <= 0) {
        // They are there at once: nothing goes from where it was.
        std::vector<double> to;
        for (const auto &item : items) {
            append(to, item, true);
        }
        items_ = std::move(items);
        setAnimatableData(std::move(to));
        if (canvas_) {
            canvas_->setNeedsDisplay();
        }
        return;
    }
    // Where each one is drawn now.
    std::unordered_map<std::string_view, std::pair<const ChartItem *, std::span<const double>>> shown;
    const auto before = animatableData();
    const auto old = std::move(items_);
    size_t offset = 0;
    for (const auto &item : old) {
        shown[item.key] = {&item, std::span(before).subspan(offset, count(item))};
        offset += count(item);
    }
    std::vector<double> from;
    std::vector<double> to;
    for (auto &item : items) {
        const auto found = shown.find(item.key);
        const size_t start = from.size();
        append(to, item, true);
        if (found == shown.end() || found->second.first->kind != item.kind) {
            append(from, item, false);
            move(item, std::span(from).subspan(start, item.numbers.size()), -1);
            continue;
        }
        const auto [last, data] = found->second;
        if (count(*last) == count(item) && last->corners == item.corners) {
            from.insert(from.end(), data.begin(), data.end());
        } else if (isLine(item) && count(*last) - last->numbers.size() == count(item) - item.numbers.size()) {
            // The corners there were go from their places, and the new ones wait in theirs.
            append(from, item, true);
            const size_t each = stride(item.kind);
            for (size_t corner = 0; corner < item.corners.size(); ++corner) {
                const auto same = std::ranges::find(last->corners, item.corners[corner]);
                if (same != last->corners.end()) {
                    const auto place = static_cast<size_t>(same - last->corners.begin()) * each;
                    std::copy_n(
                        data.begin() + static_cast<std::ptrdiff_t>(place),
                        each,
                        from.begin() + static_cast<std::ptrdiff_t>(start + corner * each)
                    );
                }
            }
        } else {
            append(from, item, true);
        }
        shown.erase(found);
    }
    for (const auto &item : old) {
        const auto found = shown.find(item.key);
        if (found == shown.end() || found->second.first != &item) {
            continue;
        }
        const auto data = found->second.second;
        // One that was already leaving goes on.
        from.insert(from.end(), data.begin(), data.end());
        to.insert(to.end(), data.begin(), data.end());
        const auto place = std::span(to).subspan(to.size() - count(item));
        place[item.numbers.size()] = 0;
        // One that was already leaving is on its way.
        if (item.opacity > 0) {
            move(item, place.first(item.numbers.size()), 1);
        }
        items.push_back(item);
        items.back().opacity = 0;
    }
    items_ = std::move(items);
    if (from != before) {
        performWithoutAnimation([&] { setAnimatableData(std::move(from)); });
    }
    setAnimatableData(std::move(to));
    // A label or a gradient can change without any number.
    if (canvas_) {
        canvas_->setNeedsDisplay();
    }
}

void ChartPlot::animatableDataDidChange() {
    if (canvas_) {
        canvas_->setNeedsDisplay();
    }
}

void ChartPlot::layoutSubviews() {
    View::layoutSubviews();
    const auto size = bounds().size;
    canvas_->setFrame({-margin, -margin, size.width + 2 * margin, size.height + 2 * margin});
}

void ChartPlot::draw(GraphicsContext &context) const {
    const std::span data(animatableData());
    context.translateBy(margin, margin);
    // The shapes of one opaque color, one after the other: a chart can have thousands. Boxes and circles are
    // plain layers, and the rest is drawn as one path.
    lightmorph::Path together;
    std::vector<RoundBox> boxes;
    std::optional<std::array<double, 4>> color;
    const auto flush = [&] {
        if (!color) {
            return;
        }
        const auto &[red, green, blue, alpha] = *color;
        const Color paint(
            static_cast<float>(red),
            static_cast<float>(green),
            static_cast<float>(blue),
            static_cast<float>(alpha)
        );
        const auto isJoined = joined(boxes);
        for (size_t index = 0; index < boxes.size(); ++index) {
            const auto &[rect, radii, curve] = boxes[index];
            if (isJoined[index]) {
                together.appendPath(Shape::unevenRoundedRectangle(radii, curve).path(rect));
            } else {
                context.fill(rect, radii, paint, curve);
            }
        }
        if (!together.empty()) {
            context.fill(together, paint);
        }
        together = {};
        boxes.clear();
        color.reset();
    };
    size_t offset = 0;
    for (const auto &item : items_) {
        const size_t size = count(item);
        if (offset + size > data.size()) {
            break;
        }
        const auto numbers = data.subspan(offset, size);
        const double opacity = numbers[item.numbers.size()];
        offset += size;
        if (opacity <= 0) {
            continue;
        }
        const bool isShape = item.kind == ChartItem::Kind::Box || item.kind == ChartItem::Kind::Symbol;
        const auto rgba = numbers.subspan(item.numbers.size() + 1);
        if (isShape && opacity >= 1 && rgba.size() == 4 && rgba[3] >= 1 && !item.stroke && !item.clip &&
            !item.shadow && item.blur <= 0) {
            const std::array next{rgba[0], rgba[1], rgba[2], rgba[3]};
            if (color != next) {
                flush();
                color = next;
            }
            if (const auto box = roundBox(item, numbers)) {
                boxes.push_back(*box);
            } else {
                together.appendPath(shape(item, numbers));
            }
            continue;
        }
        flush();
        auto copy = context;
        draw(copy, item, numbers);
    }
    flush();
}

std::optional<ChartPlot::RoundBox>
ChartPlot::roundBox(const ChartItem &item, std::span<const double> numbers) {
    if (item.kind == ChartItem::Kind::Box) {
        const lightmorph::Rect box{
            numbers[0], numbers[1], std::max(0.0, numbers[2]), std::max(0.0, numbers[3])
        };
        const auto &[topLeft, bottomLeft, bottomRight, topRight] = item.rounds;
        const double radius = std::clamp(numbers[4], 0.0, std::min(box.size.width, box.size.height) / 2);
        const auto corner = [&](bool isRound) { return isRound ? radius : 0; };
        return RoundBox{box, {corner(topLeft), corner(bottomLeft), corner(bottomRight), corner(topRight)}};
    }
    if (item.kind == ChartItem::Kind::Symbol && item.symbol.shape == ChartSymbol::Shape::Circle) {
        const double radius = circleRadius(numbers[2], item.stroke ? item.stroke->lineWidth / 2 : 0);
        return RoundBox{
            {numbers[0] - radius, numbers[1] - radius, 2 * radius, 2 * radius},
            {radius, radius, radius, radius},
            lightmorph::CornerCurve::Circular
        };
    }
    return {};
}

std::vector<bool> ChartPlot::joined(const std::vector<RoundBox> &boxes) {
    // Less than what a pixel shows.
    constexpr double near = 1.0 / 64;
    std::vector<bool> result(boxes.size());
    const auto along = [&](double lightmorph::Point::*place,
                           double lightmorph::Size::*length,
                           double lightmorph::Point::*otherPlace,
                           double lightmorph::Size::*otherLength) {
        std::vector<std::pair<double, size_t>> starts;
        starts.reserve(boxes.size());
        for (size_t index = 0; index < boxes.size(); ++index) {
            // Circles only touch in a point.
            if (boxes[index].curve != lightmorph::CornerCurve::Circular) {
                starts.emplace_back(boxes[index].rect.origin.*place, index);
            }
        }
        std::ranges::sort(starts);
        for (const auto &[start, index] : starts) {
            const auto &rect = boxes[index].rect;
            const double end = start + rect.size.*length;
            auto next = std::ranges::lower_bound(starts, std::pair(end - near, size_t(0)));
            for (; next != starts.end() && next->first <= end + near; ++next) {
                const auto &other = boxes[next->second].rect;
                if (next->second != index &&
                    rect.origin.*otherPlace < other.origin.*otherPlace + other.size.*otherLength &&
                    other.origin.*otherPlace < rect.origin.*otherPlace + rect.size.*otherLength) {
                    result[index] = result[next->second] = true;
                }
            }
        }
    };
    using lightmorph::Point;
    using lightmorph::Size;
    along(&Point::x, &Size::width, &Point::y, &Size::height);
    along(&Point::y, &Size::height, &Point::x, &Size::width);
    return result;
}

lightmorph::Path ChartPlot::shape(const ChartItem &item, std::span<const double> numbers) {
    switch (item.kind) {
        case ChartItem::Kind::Box: {
            const auto box = *roundBox(item, numbers);
            return Shape::unevenRoundedRectangle(box.radii, box.curve).path(box.rect);
        }
        case ChartItem::Kind::Symbol:
            return symbolPath(
                item.symbol.shape,
                {numbers[0], numbers[1]},
                numbers[2],
                item.stroke ? item.stroke->lineWidth / 2 : 0
            );
        case ChartItem::Kind::Sector:
            return sectorPath(
                {numbers[0], numbers[1]},
                numbers[2],
                numbers[3],
                numbers[4],
                numbers[5],
                numbers[6],
                numbers[7]
            );
        case ChartItem::Kind::Line: {
            lightmorph::Path path;
            addCurve(path, places(numbers, 2, 0), item.interpolation);
            return path;
        }
        case ChartItem::Kind::Area: {
            lightmorph::Path path;
            addCurve(path, places(numbers, 4, 0), item.interpolation);
            addCurve(path, places(numbers, 4, 2), item.interpolation, true, true);
            path.closeSubpath();
            return path;
        }
        case ChartItem::Kind::Text:
            break;
    }
    return {};
}

void ChartPlot::draw(GraphicsContext &context, const ChartItem &item, std::span<const double> data) {
    const auto numbers = data.first(item.numbers.size());
    context.setOpacity(std::clamp(data[numbers.size()], 0.0, 1.0));
    if (item.clip) {
        context.clip(lightmorph::Path::rectangle(*item.clip));
    }
    if (item.blur > 0) {
        context.setBlur(item.blur);
    }
    context.setShadow(item.shadow);
    auto paint = item.paint;
    if (std::holds_alternative<Color>(paint)) {
        const auto color = data.subspan(numbers.size() + 1, 4);
        paint = Color(
            static_cast<float>(color[0]),
            static_cast<float>(color[1]),
            static_cast<float>(color[2]),
            static_cast<float>(color[3])
        );
    }
    if (item.kind == ChartItem::Kind::Text) {
        context.translateBy(numbers[0], numbers[1]);
        if (item.rotation != 0) {
            context.rotateBy(item.rotation);
        }
        if (item.room) {
            const auto [width, height] = *item.room;
            context.draw(item.text, {-width * item.anchor.x, -height * item.anchor.y, width, height});
        } else {
            context.draw(item.text, {0, 0}, item.anchor);
        }
        return;
    }
    const auto path = shape(item, numbers);
    if (path.empty()) {
        return;
    }
    if (item.stroke) {
        context.stroke(path, paint, *item.stroke, item.gradientBox);
    } else {
        context.fill(path, paint, lightmorph::path::FillRule::NonZero, item.gradientBox);
    }
}
} // namespace morphglass::detail
