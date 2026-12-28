//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Views/Canvas/Canvas.h"
#include "Scene/BlurFilter.h"
#include "Source/Colors/Internal/GradientDrawing.h"
#include "Source/Views/Canvas/Internal/CanvasGroup.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace morphglass {
namespace {
lightmorph::Point applied(const lightmorph::Transform3D &transform, double x, double y) {
    return {
        transform.m11 * x + transform.m21 * y + transform.m41,
        transform.m12 * x + transform.m22 * y + transform.m42
    };
}

// Text is drawn with the pixels it takes, in steps so that it is not drawn again in every frame while it
// grows.
double textScale(const lightmorph::Transform3D &transform, double displayScale) {
    const double scale =
        std::max(std::hypot(transform.m11, transform.m12), std::hypot(transform.m21, transform.m22));
    return displayScale * (scale > 1 ? std::exp2(std::ceil(std::log2(std::min(scale, 16.0)))) : 1);
}
} // namespace

GraphicsContext::GraphicsContext(
    detail::CanvasGroup &group, const TraitCollection &traits, lightmorph::Size size
)
    : group_(&group), traits_(&traits), size_(size) {}

const TraitCollection &GraphicsContext::traitCollection() const {
    return *traits_;
}

void GraphicsContext::setOpacity(double opacity) {
    state_.opacity = std::isfinite(opacity) ? std::clamp(opacity, 0.0, 1.0) : 1;
}

void GraphicsContext::setBlur(double radius) {
    state_.blur = std::isfinite(radius) ? std::max(radius, 0.0) : 0;
}

void GraphicsContext::translateBy(double x, double y) {
    concatenate(lightmorph::Transform3D::translation(x, y));
}

void GraphicsContext::scaleBy(double x, double y) {
    concatenate(lightmorph::Transform3D::scale(x, y));
}

void GraphicsContext::rotateBy(double angle) {
    auto turn = lightmorph::Transform3D::rotation(angle, 0, 0, 1);
    turn.m33 = 1;
    concatenate(turn);
}

void GraphicsContext::concatenate(const lightmorph::Transform3D &transform) {
    if (!transform.isFinite() || !transform.isAffine()) {
        throw std::invalid_argument("A canvas draws with finite transforms in the plane");
    }
    state_.transform = transform.concatenated(state_.transform);
}

void GraphicsContext::clip(lightmorph::Path path, lightmorph::path::FillRule rule) {
    // One number for each clip of the canvas, so that a copy goes on in the group of the original.
    static thread_local size_t identifiers = 0;
    const auto &t = state_.transform;
    path.applyTransform(t.m11, t.m12, t.m21, t.m22, t.m41, t.m42);
    state_.clips.push_back({std::move(path), rule, ++identifiers});
}

detail::CanvasGroup &GraphicsContext::destination() const {
    auto *group = group_;
    for (const auto &clip : state_.clips) {
        group = &group->clipped(clip.identifier, clip.path, clip.rule, size_);
    }
    return *group;
}

void GraphicsContext::apply(lightmorph::Layer &layer, lightmorph::Point center) const {
    const auto &t = state_.transform;
    const auto bounds = layer.bounds();
    const double x = bounds.size.width / 2;
    const double y = bounds.size.height / 2;
    auto linear = t;
    linear.m41 = 0;
    linear.m42 = 0;
    layer.setTransform(linear);
    layer.setPosition(applied(t, center.x, center.y));
    layer.setAllowsEdgeAntialiasing(linear != lightmorph::Transform3D() && x > 0 && y > 0);
    layer.setOpacity(state_.opacity);
    if (state_.blur > 0) {
        auto blur = std::make_shared<lightmorph::BlurFilter>();
        blur->setRadius(state_.blur);
        layer.setFilters({blur});
    } else if (!layer.filters().empty()) {
        layer.setFilters({});
    }
    const auto &shadow = state_.shadow;
    layer.setShadowOpacity(shadow ? 1 : 0);
    if (shadow) {
        layer.setShadowColor(shadow->color.components(*traits_));
        layer.setShadowRadius(shadow->radius);
        layer.setShadowOffset(shadow->offset);
    }
    switch (state_.blendMode) {
        case BlendMode::Normal:
            layer.setCompositingMode(lightmorph::CompositingMode::SourceOver);
            break;
        case BlendMode::Multiply:
            layer.setCompositingMode(lightmorph::CompositingMode::Multiply);
            break;
        case BlendMode::DestinationOut:
            layer.setCompositingMode(lightmorph::CompositingMode::DestinationOut);
            break;
        case BlendMode::DestinationIn:
            layer.setCompositingMode(lightmorph::CompositingMode::DestinationIn);
            break;
    }
}

void GraphicsContext::fill(
    const lightmorph::Path &path,
    const Paint &paint,
    lightmorph::path::FillRule rule,
    std::optional<lightmorph::Rect> gradientBox
) {
    draw(path, paint, nullptr, rule, gradientBox);
}

void GraphicsContext::stroke(
    const lightmorph::Path &path,
    const Paint &paint,
    StrokeStyle style,
    std::optional<lightmorph::Rect> gradientBox
) {
    if (style.lineWidth > 0) {
        draw(path, paint, &style, lightmorph::path::FillRule::NonZero, gradientBox);
    }
}

void GraphicsContext::draw(
    const lightmorph::Path &path,
    const Paint &paint,
    const StrokeStyle *style,
    lightmorph::path::FillRule rule,
    std::optional<lightmorph::Rect> gradientBox
) {
    const auto box = path.boundingBox();
    if (!box) {
        return;
    }
    std::vector<double> data;
    std::optional<Gradient::Kind> gradient;
    if (const auto *stops = std::get_if<Gradient>(&paint)) {
        gradient = stops->kind();
        detail::appendGradientData(data, *stops, *traits_);
    } else {
        const auto color = std::get<Color>(paint).components(*traits_);
        data = {color.red, color.green, color.blue, color.alpha};
    }
    auto &group = destination();
    auto &drawing = group.path();
    drawing.draw(
        *group.layer(), group.index(), path, gradientBox.value_or(*box), {gradient, data}, style, rule
    );
    apply(*drawing.layer(), drawing.layer()->position());
}

void GraphicsContext::fill(
    lightmorph::Rect box, lightmorph::CornerRadii radii, const Color &color, lightmorph::CornerCurve curve
) {
    if (box.size.width <= 0 || box.size.height <= 0) {
        return;
    }
    auto &layer = destination().box();
    layer.setBounds({0, 0, box.size.width, box.size.height});
    layer.setCornerRadii(radii);
    layer.setCornerCurve(curve);
    layer.setBackgroundColor(color.components(*traits_));
    apply(layer, {box.origin.x + box.size.width / 2, box.origin.y + box.size.height / 2});
    // It moves and grows by less than a pixel, as a path does.
    layer.setAllowsEdgeAntialiasing(true);
}

void GraphicsContext::draw(const std::shared_ptr<const Image> &image, lightmorph::Rect rect) {
    if (!image || rect.size.width <= 0 || rect.size.height <= 0) {
        return;
    }
    auto &content = destination().content();
    const auto shown = (image->rendersAsTemplate() ? image->withTintColor(Color::label()) : image)
                           ->withTraitCollection(*traits_);
    if (content.image != shown) {
        content.layer->setContent(shown->makeContent());
        content.image = shown;
        content.text.reset();
    }
    content.layer->setBounds({0, 0, rect.size.width, rect.size.height});
    apply(*content.layer, {rect.origin.x + rect.size.width / 2, rect.origin.y + rect.size.height / 2});
}

void GraphicsContext::draw(const std::shared_ptr<const Image> &image, lightmorph::Point center) {
    if (image) {
        const auto size = image->size();
        draw(image, {center.x - size.width / 2, center.y - size.height / 2, size.width, size.height});
    }
}

void GraphicsContext::draw(const AttributedString &text, lightmorph::Point point, lightmorph::Point anchor) {
    drawText(text, {}, 0, point, anchor);
}

void GraphicsContext::draw(const AttributedString &text, lightmorph::Rect rect) {
    if (rect.size.width > 0 && rect.size.height > 0) {
        drawText(text, rect.size.width, rect.size.height, rect.origin, {0, 0});
    }
}

lightmorph::Size GraphicsContext::measure(const AttributedString &text, std::optional<double> width) const {
    typeset::LayoutConstraints constraints;
    if (width) {
        constraints.size.width = *width;
    }
    const auto layout = StringLayout::create(text, *traits_, constraints);
    return layout ? layout->size() : lightmorph::Size{};
}

void GraphicsContext::drawText(
    const AttributedString &text,
    std::optional<double> width,
    double height,
    lightmorph::Point origin,
    lightmorph::Point anchor
) {
    if (text.empty()) {
        return;
    }
    auto &content = destination().content();
    const double scale = textScale(state_.transform, std::max(traits_->displayScale, 1.0));
    const lightmorph::Size constraint{width.value_or(0), height};
    const bool sameText = content.text == text && content.constraint == constraint;
    if (!sameText || content.scale != scale) {
        typeset::LayoutConstraints constraints;
        if (width) {
            constraints.size = {*width, height};
        }
        if (!sameText) {
            content.layout = StringLayout::create(text, *traits_, constraints);
        }
        content.text = text;
        content.constraint = constraint;
        content.scale = scale;
        const auto size = content.layout ? content.layout->size() : lightmorph::Size{};
        const lightmorph::Size canvas{width.value_or(std::ceil(size.width)), std::ceil(size.height)};
        content.image = content.layout ? content.layout->image(canvas, scale) : nullptr;
        content.layer->setContent(content.image ? content.image->makeContent() : nullptr);
        content.layer->setBounds({0, 0, canvas.width, canvas.height});
    }
    const auto size = content.layer->bounds().size;
    apply(
        *content.layer, {origin.x + (0.5 - anchor.x) * size.width, origin.y + (0.5 - anchor.y) * size.height}
    );
}

void GraphicsContext::drawLayer(const std::function<void(GraphicsContext &)> &content) {
    auto &group = destination().nested(size_);
    GraphicsContext context(group, *traits_, size_);
    // The block goes on in the coordinates there are; the rest of the state is of the whole.
    context.state_.transform = state_.transform;
    content(context);
    auto whole = *this;
    whole.state_.transform = {};
    group.layer()->setIsolatesCompositing(true);
    whole.apply(*group.layer(), {size_.width / 2, size_.height / 2});
}

Canvas::Canvas(Renderer renderer) : renderer_(std::move(renderer)) {}

Canvas::~Canvas() = default;

std::shared_ptr<Canvas> Canvas::create(Renderer renderer) {
    const std::shared_ptr<Canvas> view(new Canvas(std::move(renderer)));
    view->setClipsToBounds(true);
    view->group_ = std::make_unique<detail::CanvasGroup>(view->layer());
    return view;
}

void Canvas::setRenderer(Renderer renderer) {
    renderer_ = std::move(renderer);
    setNeedsDisplay();
}

void Canvas::setNeedsDisplay() {
    needsDisplay_ = true;
    setNeedsLayout();
}

void Canvas::layoutSubviews() {
    View::layoutSubviews();
    const auto size = bounds().size;
    if (!needsDisplay_ && size == drawnSize_) {
        return;
    }
    needsDisplay_ = false;
    drawnSize_ = size;
    group_->begin();
    if (renderer_ && size.width > 0 && size.height > 0) {
        GraphicsContext context(*group_, traitCollection(), size);
        renderer_(context, size);
    }
    group_->end();
}

void Canvas::traitCollectionDidChange(const TraitCollection &previous) {
    View::traitCollectionDidChange(previous);
    // Texts were laid out with the colors and the scale they had.
    group_->begin();
    group_->end();
    setNeedsDisplay();
}
} // namespace morphglass
