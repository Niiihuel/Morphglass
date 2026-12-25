//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "UiUi/Views/ShapeView/ShapeView.h"
#include "Scene/GradientLayer.h"
#include "Scene/ShapeLayer.h"
#include "Source/Colors/Internal/GradientDrawing.h"
#include "Source/Views/ShapeView/PathMeasure.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace uiui {
namespace {
// What is drawn, in numbers: the part of the outline, the line, the shape's own, the fill and the stroke.
enum Number : size_t { TrimStart, TrimEnd, LineWidth, DashPhase, ShapeNumbers };

void append(
    std::vector<double> &data, const std::optional<ShapeView::Paint> &paint, const TraitCollection &traits
) {
    if (!paint) {
        return;
    }
    if (const auto *gradient = std::get_if<Gradient>(&*paint)) {
        detail::appendGradientData(data, *gradient, traits);
        return;
    }
    const auto color = std::get<Color>(*paint).components(traits);
    data.insert(data.end(), {color.red, color.green, color.blue, color.alpha});
}

size_t count(const std::optional<ShapeView::Paint> &paint) {
    if (!paint) {
        return 0;
    }
    const auto *gradient = std::get_if<Gradient>(&*paint);
    return gradient ? detail::gradientDataSize(*gradient) : 4;
}

// Whether the numbers of one paint mean the same as those of another.
bool matches(const std::optional<ShapeView::Paint> &a, const std::optional<ShapeView::Paint> &b) {
    if (!a || !b) {
        return !a && !b;
    }
    const auto *first = std::get_if<Gradient>(&*a);
    const auto *second = std::get_if<Gradient>(&*b);
    return first && second ? first->kind() == second->kind() : !first && !second;
}
} // namespace

ShapeView::ShapeView(Shape shape) : shape_(std::move(shape)) {}

ShapeView::~ShapeView() = default;

std::shared_ptr<ShapeView> ShapeView::create(Shape shape, std::optional<Paint> fill) {
    const std::shared_ptr<ShapeView> view(new ShapeView(std::move(shape)));
    view->fill_ = std::move(fill);
    view->updateData();
    return view;
}

void ShapeView::setShape(Shape shape) {
    const bool animates = shape.name() == shape_.name();
    shape_ = std::move(shape);
    updateData(animates);
}

void ShapeView::setFill(std::optional<Paint> fill) {
    const bool animates = matches(fill_, fill);
    fill_ = std::move(fill);
    updateData(animates);
}

void ShapeView::setFillRule(ipr::path::FillRule rule) {
    fillRule_ = rule;
    setNeedsLayout();
}

void ShapeView::setStroke(std::optional<Paint> stroke) {
    const bool animates = matches(stroke_, stroke);
    stroke_ = std::move(stroke);
    updateData(animates);
}

void ShapeView::setStrokeStyle(StrokeStyle style) {
    if (!(style.lineWidth >= 0) || !std::isfinite(style.lineWidth) || !std::isfinite(style.dashPhase) ||
        std::any_of(style.dash.begin(), style.dash.end(), [](double length) {
            return !(length >= 0) || !std::isfinite(length);
        })) {
        throw std::invalid_argument("A line has a finite width and dashes");
    }
    strokeStyle_ = std::move(style);
    updateData();
}

void ShapeView::setTrim(double start, double end) {
    if (!std::isfinite(start) || !std::isfinite(end)) {
        throw std::invalid_argument("The ends of an outline are finite");
    }
    trimStart_ = std::clamp(start, 0.0, 1.0);
    trimEnd_ = std::clamp(end, 0.0, 1.0);
    updateData();
}

void ShapeView::updateData(bool animates) {
    std::vector<double> data{trimStart_, trimEnd_, strokeStyle_.lineWidth, strokeStyle_.dashPhase};
    data.insert(data.end(), shape_.parameters().begin(), shape_.parameters().end());
    append(data, fill_, traitCollection());
    append(data, stroke_, traitCollection());
    if (animates) {
        setAnimatableData(std::move(data));
    } else {
        performWithoutAnimation([&] { setAnimatableData(std::move(data)); });
    }
}

ipr::Path ShapeView::presentedPath() const {
    return presentedPath(0);
}

ipr::Path ShapeView::presentedPath(double inset) const {
    const auto &data = animatableData();
    const auto size = bounds().size;
    const auto first = data.begin() + ShapeNumbers;
    auto path = shape_.path(
        {0, 0, size.width, size.height},
        {first, first + static_cast<std::ptrdiff_t>(shape_.parameters().size())},
        inset
    );
    const double start = std::clamp(data[TrimStart], 0.0, 1.0);
    const double end = std::clamp(data[TrimEnd], 0.0, 1.0);
    if (start <= 0 && end >= 1) {
        return path;
    }
    ipr::Path part;
    if (end > start) {
        const detail::PathMeasure measure(path);
        measure.append(start * measure.length(), end * measure.length(), part);
    }
    return part;
}

void ShapeView::draw(Drawing &drawing, const std::optional<Paint> &paint, size_t offset, bool strokes) {
    const auto &data = animatableData();
    const double width = strokes ? std::max(0.0, data[LineWidth]) : 0;
    const bool gradient = paint && std::holds_alternative<Gradient>(*paint);
    if (!paint || (strokes && width <= 0)) {
        for (const auto &layer : {std::static_pointer_cast<ipr::Layer>(drawing.outline), drawing.clip}) {
            if (layer) {
                layer->removeFromSuperlayer();
            }
        }
        drawing = {};
        return;
    }
    if (!drawing.outline || gradient != static_cast<bool>(drawing.gradient)) {
        if (drawing.outline) {
            drawing.outline->removeFromSuperlayer();
        }
        if (drawing.clip) {
            drawing.clip->removeFromSuperlayer();
        }
        drawing = {std::make_shared<ipr::ShapeLayer>(), nullptr, nullptr};
        std::shared_ptr<ipr::Layer> shown = drawing.outline;
        if (gradient) {
            drawing.clip = std::make_shared<ipr::Layer>();
            drawing.gradient = std::make_shared<ipr::GradientLayer>();
            drawing.clip->addSublayer(drawing.gradient);
            drawing.clip->setMask(drawing.outline);
            shown = drawing.clip;
        }
        // The line goes over the fill, and both under the subviews.
        layer()->insertSublayer(shown, strokes && (filled_.clip || filled_.outline) ? 1 : 0);
    }
    auto path = presentedPath(strokes && strokeStyle_.isInside ? width / 2 : 0);
    if (strokes && !strokeStyle_.dash.empty()) {
        path = detail::PathMeasure(path).dashed(strokeStyle_.dash, data[DashPhase]);
    }
    // A layer draws nothing outside its bounds: they hold the line and its corners too.
    const double reach = strokes ? width * std::max(1.0, strokeStyle_.miterLimit / 2) + 1 : 1;
    const auto size = bounds().size;
    ipr::Rect rect{0, 0, size.width, size.height};
    if (const auto box = path.boundingBox()) {
        const double left = std::min(0.0, box->origin.x);
        const double top = std::min(0.0, box->origin.y);
        rect = {
            left,
            top,
            std::max(size.width, box->origin.x + box->size.width) - left,
            std::max(size.height, box->origin.y + box->size.height) - top
        };
    }
    rect = {
        rect.origin.x - reach,
        rect.origin.y - reach,
        rect.size.width + 2 * reach,
        rect.size.height + 2 * reach
    };
    const auto place = [&](ipr::Layer &layer) {
        layer.setBounds(rect);
        layer.setPosition({rect.origin.x + rect.size.width / 2, rect.origin.y + rect.size.height / 2});
    };
    auto &outline = *drawing.outline;
    ipr::Color color(0, 0, 0, 1);
    if (gradient) {
        place(*drawing.clip);
        detail::drawGradient(
            *drawing.gradient,
            std::get<Gradient>(*paint).kind(),
            std::span(data).subspan(offset, count(paint)),
            {0, 0, size.width, size.height},
            rect
        );
    } else {
        const auto channel = [&](size_t index) {
            return static_cast<float>(std::clamp(data[offset + index], 0.0, 1.0));
        };
        color = {channel(0), channel(1), channel(2), channel(3)};
    }
    place(outline);
    outline.setFills(!strokes);
    outline.setFillRule(fillRule_);
    outline.setFillColor(color);
    outline.setStrokeColor(color);
    outline.setStroke(
        strokes ? std::optional(
                      ipr::path::StrokeStyle{
                          width, strokeStyle_.lineJoin, strokeStyle_.lineCap, strokeStyle_.miterLimit
                      }
                  )
                : std::nullopt
    );
    outline.setPath(path.data());
}

void ShapeView::animatableDataDidChange() {
    const size_t fill = ShapeNumbers + shape_.parameters().size();
    draw(filled_, fill_, fill, false);
    draw(stroked_, stroke_, fill + count(fill_), true);
}

void ShapeView::layoutSubviews() {
    View::layoutSubviews();
    animatableDataDidChange();
}

void ShapeView::traitCollectionDidChange(const TraitCollection &previous) {
    View::traitCollectionDidChange(previous);
    if (previous.hasDifferentColorAppearance(traitCollection())) {
        updateData(false);
    }
}
} // namespace uiui
