//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Path/PathStroke.h"
#include "Morphglass/Colors/Gradient.h"
#include "Morphglass/Views/ShapeView/Shape.h"
#include "Morphglass/Views/View/View.h"
#include <optional>
#include <variant>

namespace morphglass {
namespace detail {
class PathDrawing;
}

struct StrokeStyle {
    double lineWidth = 1;
    lightmorph::path::LineCap lineCap = lightmorph::path::LineCap::Butt;
    lightmorph::path::LineJoin lineJoin = lightmorph::path::LineJoin::Miter;
    double miterLimit = 10;
    // The lengths of the dashes and of the gaps between them, in turn. None draws a line without gaps.
    std::vector<double> dash;
    // How far into the pattern the line starts.
    double dashPhase = 0;
    // The line stays inside the outline, and is not centered on it.
    bool isInside = false;

    bool operator==(const StrokeStyle &) const = default;
};

// Draws a shape in its bounds. What it draws animates inside View::animate: the numbers of the shape, the
// part of the outline that shows, the line and the colors.
class ShapeView : public View {
    public:
    // Dynamic colors follow the traits of the view.
    using Paint = std::variant<Color, Gradient>;

    static std::shared_ptr<ShapeView> create(Shape shape, std::optional<Paint> fill = Color::label());

    ~ShapeView() override;

    const Shape &shape() const {
        return shape_;
    }

    void setShape(Shape shape);

    const std::optional<Paint> &fill() const {
        return fill_;
    }

    void setFill(std::optional<Paint> fill);

    void setFillRule(lightmorph::path::FillRule rule);

    const std::optional<Paint> &stroke() const {
        return stroke_;
    }

    const StrokeStyle &strokeStyle() const {
        return strokeStyle_;
    }

    void setStroke(std::optional<Paint> stroke);

    void setStrokeStyle(StrokeStyle style);

    double trimStart() const {
        return trimStart_;
    }

    double trimEnd() const {
        return trimEnd_;
    }

    // The part of the outline that shows, from 0 to 1 of its length. A fill closes it with a line.
    void setTrim(double start, double end);

    // The outline as it is drawn now, in the bounds of the view.
    lightmorph::Path presentedPath() const;

    protected:
    explicit ShapeView(Shape shape);

    void layoutSubviews() override;

    void traitCollectionDidChange(const TraitCollection &previous) override;

    void animatableDataDidChange() override;

    private:
    void updateData(bool animates = true);

    lightmorph::Path presentedPath(double inset) const;

    void draw(detail::PathDrawing &drawing, const std::optional<Paint> &paint, size_t offset, bool strokes);

    Shape shape_;
    std::optional<Paint> fill_;
    std::optional<Paint> stroke_;
    StrokeStyle strokeStyle_;
    lightmorph::path::FillRule fillRule_ = lightmorph::path::FillRule::NonZero;
    double trimStart_ = 0;
    double trimEnd_ = 1;
    std::unique_ptr<detail::PathDrawing> filled_;
    std::unique_ptr<detail::PathDrawing> stroked_;
};
} // namespace morphglass
