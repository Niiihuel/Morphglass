//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Path/Path.h"
#include "Morphglass/Images/Image.h"
#include "Morphglass/Text/AttributedString/AttributedString.h"
#include "Morphglass/Views/ShapeView/ShapeView.h"
#include "Morphglass/Views/View/View.h"
#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace morphglass {
namespace detail {
class CanvasGroup;
}

// What a canvas draws with. It is a value: a copy has a state of its own and draws in the same canvas, so
// that a change that should not last is made in a copy.
class GraphicsContext {
    public:
    using Paint = ShapeView::Paint;

    // How a drawing meets what is under it.
    enum class BlendMode { Normal, Multiply, DestinationOut, DestinationIn };

    struct Shadow {
        Color color = Color::black().withAlphaComponent(0.33);
        double radius = 0;
        lightmorph::Point offset;
    };

    const TraitCollection &traitCollection() const;

    // The state applies to what is drawn after it.
    void setOpacity(double opacity);

    double opacity() const {
        return state_.opacity;
    }

    void setBlendMode(BlendMode mode) {
        state_.blendMode = mode;
    }

    void setBlur(double radius);

    void setShadow(std::optional<Shadow> shadow) {
        state_.shadow = std::move(shadow);
    }

    void translateBy(double x, double y);

    void scaleBy(double x, double y);

    void rotateBy(double angle);

    // Before the transform there is, as each of those above. Throws std::invalid_argument unless it stays in
    // the plane.
    void concatenate(const lightmorph::Transform3D &transform);

    const lightmorph::Transform3D &transform() const {
        return state_.transform;
    }

    // Together with the clips there are.
    void clip(lightmorph::Path path, lightmorph::path::FillRule rule = lightmorph::path::FillRule::NonZero);

    // A gradient takes the box of the path, unless it is given another.
    void fill(
        const lightmorph::Path &path,
        const Paint &paint,
        lightmorph::path::FillRule rule = lightmorph::path::FillRule::NonZero,
        std::optional<lightmorph::Rect> gradientBox = {}
    );

    // A box with round corners. It costs far less than its path: the one for drawings with hundreds of boxes
    // or circles, or that change in every frame. The radii have to fit in the box.
    void fill(
        lightmorph::Rect box,
        lightmorph::CornerRadii radii,
        const Color &color,
        lightmorph::CornerCurve curve = lightmorph::CornerCurve::Continuous
    );

    void stroke(
        const lightmorph::Path &path,
        const Paint &paint,
        StrokeStyle style = {},
        std::optional<lightmorph::Rect> gradientBox = {}
    );

    // Symbols that are not tinted take the color of labels.
    void draw(const std::shared_ptr<const Image> &image, lightmorph::Rect rect);

    void draw(const std::shared_ptr<const Image> &image, lightmorph::Point center);

    // The anchor is the part of the text that goes at the point, from 0 to 1.
    void draw(const AttributedString &text, lightmorph::Point point, lightmorph::Point anchor = {0.5, 0.5});

    // In lines as wide as the rectangle, down to its end.
    void draw(const AttributedString &text, lightmorph::Rect rect);

    lightmorph::Size measure(const AttributedString &text, std::optional<double> width = {}) const;

    // What the block draws takes the opacity, the shadow and the rest of the state as one.
    void drawLayer(const std::function<void(GraphicsContext &)> &content);

    private:
    friend class Canvas;

    struct Clip {
        lightmorph::Path path;
        lightmorph::path::FillRule rule;
        size_t identifier = 0;
    };

    struct State {
        lightmorph::Transform3D transform;
        double opacity = 1;
        double blur = 0;
        BlendMode blendMode = BlendMode::Normal;
        std::optional<Shadow> shadow;
        std::vector<Clip> clips;
    };

    GraphicsContext(detail::CanvasGroup &group, const TraitCollection &traits, lightmorph::Size size);

    // Where the next drawing goes, inside of its clips.
    detail::CanvasGroup &destination() const;

    // The state for a layer whose center is there without the transform.
    void apply(lightmorph::Layer &layer, lightmorph::Point center) const;

    void draw(
        const lightmorph::Path &path,
        const Paint &paint,
        const StrokeStyle *style,
        lightmorph::path::FillRule rule,
        std::optional<lightmorph::Rect> gradientBox
    );

    void drawText(
        const AttributedString &text,
        std::optional<double> width,
        double height,
        lightmorph::Point origin,
        lightmorph::Point anchor
    );

    detail::CanvasGroup *group_;
    const TraitCollection *traits_;
    lightmorph::Size size_;
    State state_;
};

// A view that a function draws. It draws again when its size or its appearance change and after
// setNeedsDisplay.
class Canvas : public View {
    public:
    using Renderer = std::function<void(GraphicsContext &, lightmorph::Size)>;

    static std::shared_ptr<Canvas> create(Renderer renderer);

    ~Canvas() override;

    void setRenderer(Renderer renderer);

    void setNeedsDisplay();

    protected:
    explicit Canvas(Renderer renderer);

    void layoutSubviews() override;

    void traitCollectionDidChange(const TraitCollection &previous) override;

    private:
    Renderer renderer_;
    std::unique_ptr<detail::CanvasGroup> group_;
    lightmorph::Size drawnSize_;
    bool needsDisplay_ = true;
};
} // namespace morphglass
