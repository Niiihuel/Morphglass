//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Path/PathStroke.h"
#include "UiUi/Colors/Gradient.h"
#include "UiUi/Views/ShapeView/Shape.h"
#include "UiUi/Views/View/View.h"
#include <optional>
#include <variant>

namespace ipr {
class GradientLayer;
class ShapeLayer;
} // namespace ipr

namespace uiui {
struct StrokeStyle {
    double lineWidth = 1;
    ipr::path::LineCap lineCap = ipr::path::LineCap::Butt;
    ipr::path::LineJoin lineJoin = ipr::path::LineJoin::Miter;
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

    void setFillRule(ipr::path::FillRule rule);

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
    ipr::Path presentedPath() const;

    protected:
    explicit ShapeView(Shape shape);

    void layoutSubviews() override;

    void traitCollectionDidChange(const TraitCollection &previous) override;

    void animatableDataDidChange() override;

    private:
    // One fill or one line: a layer of one color, or a gradient that the same layer masks.
    struct Drawing {
        std::shared_ptr<ipr::ShapeLayer> outline;
        std::shared_ptr<ipr::Layer> clip;
        std::shared_ptr<ipr::GradientLayer> gradient;
    };

    void updateData(bool animates = true);

    ipr::Path presentedPath(double inset) const;

    void draw(Drawing &drawing, const std::optional<Paint> &paint, size_t offset, bool strokes);

    Shape shape_;
    std::optional<Paint> fill_;
    std::optional<Paint> stroke_;
    StrokeStyle strokeStyle_;
    ipr::path::FillRule fillRule_ = ipr::path::FillRule::NonZero;
    double trimStart_ = 0;
    double trimEnd_ = 1;
    Drawing filled_;
    Drawing stroked_;
};
} // namespace uiui
