//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Path/Path.h"
#include "Scene/GradientLayer.h"
#include "Scene/ShapeLayer.h"
#include "Morphglass/Views/ShapeView/ShapeView.h"
#include <memory>
#include <optional>
#include <span>

namespace morphglass::detail {
// One fill or one line in layers: one of a color, or a gradient that the same layer masks.
class PathDrawing {
    public:
    // Color components or a gradient's numbers (appendGradientData).
    struct Paint {
        std::optional<Gradient::Kind> gradient;
        std::span<const double> data;
    };

    // Draws in place of what it drew, among the sublayers of the parent. A gradient fills the rectangle; a
    // line may go out of it. Without a style it fills the path.
    void draw(
        lightmorph::Layer &parent,
        size_t index,
        lightmorph::Path path,
        lightmorph::Rect rect,
        const Paint &paint,
        const StrokeStyle *stroke,
        lightmorph::path::FillRule rule = lightmorph::path::FillRule::NonZero
    );

    void remove();

    // What is in the parent, or null.
    std::shared_ptr<lightmorph::Layer> layer() const;

    private:
    std::shared_ptr<lightmorph::ShapeLayer> outline_;
    std::shared_ptr<lightmorph::Layer> clip_;
    std::shared_ptr<lightmorph::GradientLayer> gradient_;
};
} // namespace morphglass::detail
