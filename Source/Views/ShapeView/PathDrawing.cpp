//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Views/ShapeView/PathDrawing.h"
#include "Source/Colors/Internal/GradientDrawing.h"
#include "Source/Views/ShapeView/PathMeasure.h"
#include <algorithm>
#include <utility>

namespace morphglass::detail {
void PathDrawing::remove() {
    if (const auto shown = layer()) {
        shown->removeFromSuperlayer();
    }
    outline_.reset();
    clip_.reset();
    gradient_.reset();
}

std::shared_ptr<lightmorph::Layer> PathDrawing::layer() const {
    return clip_ ? clip_ : std::static_pointer_cast<lightmorph::Layer>(outline_);
}

void PathDrawing::draw(
    lightmorph::Layer &parent,
    size_t index,
    lightmorph::Path path,
    lightmorph::Rect rect,
    const Paint &paint,
    const StrokeStyle *stroke,
    lightmorph::path::FillRule rule
) {
    if (!outline_ || paint.gradient.has_value() != static_cast<bool>(gradient_)) {
        remove();
        outline_ = std::make_shared<lightmorph::ShapeLayer>();
        if (paint.gradient) {
            clip_ = std::make_shared<lightmorph::Layer>();
            gradient_ = std::make_shared<lightmorph::GradientLayer>();
            clip_->addSublayer(gradient_);
            clip_->setMask(outline_);
        }
        parent.insertSublayer(layer(), index);
    }
    if (stroke && !stroke->dash.empty()) {
        path = PathMeasure(path).dashed(stroke->dash, stroke->dashPhase);
    }
    // A layer draws nothing outside its bounds: they hold the line and its corners too.
    const double reach = stroke ? stroke->lineWidth * std::max(1.0, stroke->miterLimit / 2) + 1 : 1;
    lightmorph::Rect covered = rect;
    if (const auto box = path.boundingBox()) {
        const double left = std::min(rect.origin.x, box->origin.x);
        const double top = std::min(rect.origin.y, box->origin.y);
        covered = {
            left,
            top,
            std::max(rect.origin.x + rect.size.width, box->origin.x + box->size.width) - left,
            std::max(rect.origin.y + rect.size.height, box->origin.y + box->size.height) - top
        };
    }
    covered = {
        covered.origin.x - reach,
        covered.origin.y - reach,
        covered.size.width + 2 * reach,
        covered.size.height + 2 * reach
    };
    const auto place = [&](lightmorph::Layer &layer) {
        layer.setBounds(covered);
        layer.setPosition(
            {covered.origin.x + covered.size.width / 2, covered.origin.y + covered.size.height / 2}
        );
    };
    lightmorph::Color color(0, 0, 0, 1);
    if (paint.gradient) {
        place(*clip_);
        drawGradient(*gradient_, *paint.gradient, paint.data, rect, covered);
    } else {
        const auto channel = [&](size_t component) {
            return static_cast<float>(std::clamp(paint.data[component], 0.0, 1.0));
        };
        color = {channel(0), channel(1), channel(2), channel(3)};
    }
    place(*outline_);
    outline_->setFills(!stroke);
    outline_->setFillRule(rule);
    outline_->setFillColor(color);
    outline_->setStrokeColor(color);
    outline_->setStroke(
        stroke ? std::optional(
                     lightmorph::path::StrokeStyle{
                         stroke->lineWidth, stroke->lineJoin, stroke->lineCap, stroke->miterLimit
                     }
                 )
               : std::nullopt
    );
    outline_->setPath(path.data());
}
} // namespace morphglass::detail
