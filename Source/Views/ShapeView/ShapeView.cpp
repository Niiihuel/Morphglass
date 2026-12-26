//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Views/ShapeView/ShapeView.h"
#include "Source/Colors/Internal/GradientDrawing.h"
#include "Source/Views/ShapeView/PathDrawing.h"
#include "Source/Views/ShapeView/PathMeasure.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace morphglass {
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

ShapeView::ShapeView(Shape shape)
    : shape_(std::move(shape)), filled_(std::make_unique<detail::PathDrawing>()),
      stroked_(std::make_unique<detail::PathDrawing>()) {}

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

void ShapeView::setFillRule(lightmorph::path::FillRule rule) {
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

lightmorph::Path ShapeView::presentedPath() const {
    return presentedPath(0);
}

lightmorph::Path ShapeView::presentedPath(double inset) const {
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
    lightmorph::Path part;
    if (end > start) {
        const detail::PathMeasure measure(path);
        measure.append(start * measure.length(), end * measure.length(), part);
    }
    return part;
}

void ShapeView::draw(
    detail::PathDrawing &drawing, const std::optional<Paint> &paint, size_t offset, bool strokes
) {
    const auto &data = animatableData();
    auto style = strokeStyle_;
    style.lineWidth = strokes ? std::max(0.0, data[LineWidth]) : 0;
    style.dashPhase = data[DashPhase];
    if (!paint || (strokes && style.lineWidth <= 0)) {
        drawing.remove();
        return;
    }
    const auto *gradient = std::get_if<Gradient>(&*paint);
    // The line goes over the fill, and both under the subviews.
    drawing.draw(
        *layer(),
        strokes && filled_->layer() ? 1 : 0,
        presentedPath(strokes && style.isInside ? style.lineWidth / 2 : 0),
        {0, 0, bounds().size.width, bounds().size.height},
        {gradient ? std::optional(gradient->kind()) : std::nullopt,
         std::span(data).subspan(offset, count(paint))},
        strokes ? &style : nullptr,
        fillRule_
    );
}

void ShapeView::animatableDataDidChange() {
    const size_t fill = ShapeNumbers + shape_.parameters().size();
    draw(*filled_, fill_, fill, false);
    draw(*stroked_, stroke_, fill + count(fill_), true);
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
} // namespace morphglass
