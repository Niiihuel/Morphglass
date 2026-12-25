//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Path/Path.h"
#include "UiUi/Images/Image.h"
#include "UiUi/Text/AttributedString/AttributedString.h"
#include "UiUi/Views/ShapeView/ShapeView.h"
#include "UiUi/Views/View/View.h"
#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace uiui {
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
        ipr::Point offset;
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
    void concatenate(const ipr::Transform3D &transform);

    const ipr::Transform3D &transform() const {
        return state_.transform;
    }

    // Together with the clips there are.
    void clip(ipr::Path path, ipr::path::FillRule rule = ipr::path::FillRule::NonZero);

    // A gradient takes the box of the path.
    void
    fill(const ipr::Path &path, const Paint &paint, ipr::path::FillRule rule = ipr::path::FillRule::NonZero);

    void stroke(const ipr::Path &path, const Paint &paint, StrokeStyle style = {});

    // Symbols that are not tinted take the color of labels.
    void draw(const std::shared_ptr<const Image> &image, ipr::Rect rect);

    void draw(const std::shared_ptr<const Image> &image, ipr::Point center);

    // The anchor is the part of the text that goes at the point, from 0 to 1.
    void draw(const AttributedString &text, ipr::Point point, ipr::Point anchor = {0.5, 0.5});

    // In lines as wide as the rectangle, down to its end.
    void draw(const AttributedString &text, ipr::Rect rect);

    ipr::Size measure(const AttributedString &text, std::optional<double> width = {}) const;

    // What the block draws takes the opacity, the shadow and the rest of the state as one.
    void drawLayer(const std::function<void(GraphicsContext &)> &content);

    private:
    friend class Canvas;

    struct Clip {
        ipr::Path path;
        ipr::path::FillRule rule;
        size_t identifier = 0;
    };

    struct State {
        ipr::Transform3D transform;
        double opacity = 1;
        double blur = 0;
        BlendMode blendMode = BlendMode::Normal;
        std::optional<Shadow> shadow;
        std::vector<Clip> clips;
    };

    GraphicsContext(detail::CanvasGroup &group, const TraitCollection &traits, ipr::Size size);

    // Where the next drawing goes, inside of its clips.
    detail::CanvasGroup &destination() const;

    void apply(ipr::Layer &layer) const;

    void drawText(
        const AttributedString &text,
        std::optional<double> width,
        double height,
        ipr::Point origin,
        ipr::Point anchor
    );

    detail::CanvasGroup *group_;
    const TraitCollection *traits_;
    ipr::Size size_;
    State state_;
};

// A view that a function draws. It draws again when its size or its appearance change and after
// setNeedsDisplay.
class Canvas : public View {
    public:
    using Renderer = std::function<void(GraphicsContext &, ipr::Size)>;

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
    ipr::Size drawnSize_;
    bool needsDisplay_ = true;
};
} // namespace uiui
