//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Source/Views/Dock/DockMinimize.h"
#include "Scene/MeshTransform.h"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>
#include <vector>

namespace morphglass::detail::dock {
namespace {
// Measured on macOS 27. The sides close while the view starts to slide between them.
constexpr double genieDuration = 0.5;
constexpr double squeezeDuration = 0.26;
constexpr double slideDelay = 0.05;
constexpr double scaleDuration = 0.2;
// The Dock shows the view this much before it ends.
constexpr double showing = 0.07;
constexpr size_t meshRows = 48;
constexpr double shadowMargin = 48;

double ease(double t) {
    return (1 - std::cos(std::numbers::pi * std::clamp(t, 0.0, 1.0))) / 2;
}

// A rect with one axis along the Dock and the other toward it.
struct Box {
    double start;
    double length;
    double far;
    double near;
};

Box boxOf(lightmorph::Rect rect, DockEdge edge) {
    const auto [x, y] = rect.origin;
    const auto [width, height] = rect.size;
    switch (edge) {
        case DockEdge::Left:
            return {y, height, -x - width, -x};
        case DockEdge::Right:
            return {y, height, x, x + width};
        default:
            return {x, width, y, y + height};
    }
}
} // namespace

double Pour::duration(DockMinimizeEffect effect) {
    return effect == DockMinimizeEffect::Genie ? genieDuration : scaleDuration;
}

lightmorph::Point Pour::at(lightmorph::Point unit, double time) const {
    if (effect == DockMinimizeEffect::Scale) {
        const double part = ease(time / scaleDuration);
        return {
            std::lerp(
                window.origin.x + unit.x * window.size.width,
                target.origin.x + unit.x * target.size.width,
                part
            ),
            std::lerp(
                window.origin.y + unit.y * window.size.height,
                target.origin.y + unit.y * target.size.height,
                part
            )
        };
    }
    const auto from = boxOf(window, edge);
    const auto to = boxOf(target, edge);
    const double slide = ease((time - slideDelay) / (genieDuration - slideDelay));
    const double far = std::lerp(from.far, to.far, slide);
    // It stops at the near end of its place, and what follows is pressed against it.
    const double end = std::lerp(std::max(from.near, to.near), to.near, slide);
    const double near = std::min(far + from.near - from.far, end);
    const double along = edge == DockEdge::Bottom ? unit.x : unit.y;
    const double deep = edge == DockEdge::Bottom ? unit.y : edge == DockEdge::Left ? 1 - unit.x : unit.x;
    const double depth = std::lerp(far, near, deep);
    const double way = to.far - from.far;
    const double closed = ease(time / squeezeDuration) * (way > 0 ? ease((depth - from.far) / way) : 1);
    const double side =
        std::lerp(from.start, to.start, closed) + along * std::lerp(from.length, to.length, closed);
    return edge == DockEdge::Bottom ? lightmorph::Point{side, depth}
           : edge == DockEdge::Left ? lightmorph::Point{-depth, side}
                                    : lightmorph::Point{depth, side};
}

bool Pour::arrives(double time) const {
    if (effect == DockMinimizeEffect::Scale) {
        return time >= scaleDuration;
    }
    const auto from = boxOf(window, edge);
    const auto to = boxOf(target, edge);
    const double slide = ease((time - slideDelay) / (genieDuration - slideDelay));
    return std::lerp(from.far, to.far, slide) + from.near - from.far >= to.near;
}

std::shared_ptr<Replica> Replica::create(const std::shared_ptr<View> &source, double margin) {
    auto replica = std::make_shared<Replica>();
    replica->setUserInteractionEnabled(false);
    const auto size = source->bounds().size;
    replica->setBounds({0, 0, size.width + 2 * margin, size.height + 2 * margin});
    replica->portal_->setSourceLayer(source->outermostLayer());
    replica->portal_->setFrame({margin, margin, size.width, size.height});
    replica->layer()->addSublayer(replica->portal_);
    return replica;
}

Replica::~Replica() {
    portal_->setSourceLayer(nullptr);
}

void Replica::setHidesSource(bool hides) {
    portal_->setHidesSourceLayer(hides);
}

Minimized::Minimized(std::shared_ptr<View> view, DockMinimizeEffect effect)
    : view_(std::move(view)), effect_(effect), wasEnabled_(view_->isUserInteractionEnabled()),
      picture_(Replica::create(view_)) {
    view_->setUserInteractionEnabled(false);
    picture_->setHidesSource(true);
}

Minimized::~Minimized() {
    if (stage_) {
        stage_->removeFromSuperview();
    }
    picture_->setHidesSource(false);
    view_->setUserInteractionEnabled(wasEnabled_);
}

void Minimized::start(bool returns, std::function<void()> completion) {
    returns_ = returns;
    isShown_ = showsImage_ = false;
    completion_ = std::move(completion);
    start_ = -1;
    const auto parent = view_->superview();
    if (!parent) {
        return;
    }
    if (!stage_) {
        stage_ = Replica::create(view_, shadowMargin);
        const auto &views = parent->subviews();
        parent->insertSubview(stage_, std::ranges::find(views, view_) - views.begin() + 1);
    }
    // shortcut: a view with a transform of its own starts from its frame, when windows are turned.
    stage_->setCenter(view_->center());
}

bool Minimized::advance(double time, const View &dock, lightmorph::Rect target, DockEdge edge) {
    const auto parent = stage_ ? stage_->superview() : nullptr;
    if (!parent) {
        return false;
    }
    if (start_ < 0) {
        start_ = time;
    }
    const double duration = Pour::duration(effect_);
    const double passed = dock.traitCollection().accessibilityReduceMotion ? duration : time - start_;
    const double at = returns_ ? duration - passed : passed;
    const auto first = dock.convertPointToView(target.origin, parent);
    const auto last = dock.convertPointToView(
        {target.origin.x + target.size.width, target.origin.y + target.size.height}, parent
    );
    if (passed >= duration || !first || !last) {
        isShown_ = showsImage_ = !returns_;
        std::exchange(stage_, nullptr)->removeFromSuperview();
        if (const auto completion = std::exchange(completion_, nullptr)) {
            completion();
        }
        return false;
    }
    const auto window = view_->frame();
    const Pour pour{window, {first->x, first->y, last->x - first->x, last->y - first->y}, edge, effect_};
    showsImage_ = !returns_ && pour.arrives(at);
    isShown_ = showsImage_ && duration - at < showing;
    const auto [width, height] = stage_->bounds().size;
    const auto origin = stage_->frame().origin;
    // Rows go from the far end to the Dock, and only their ends matter.
    std::vector<lightmorph::MeshVertex> vertices;
    std::vector<lightmorph::MeshFace> faces;
    for (size_t row = 0; row <= meshRows; ++row) {
        for (const double side : {0.0, 1.0}) {
            const double deep = double(row) / meshRows;
            const lightmorph::Point unit =
                edge == DockEdge::Bottom ? lightmorph::Point{side, deep} : lightmorph::Point{deep, side};
            const auto point = pour.at(
                {(unit.x * width - shadowMargin) / window.size.width,
                 (unit.y * height - shadowMargin) / window.size.height},
                at
            );
            vertices.push_back(
                {{float(unit.x), float(unit.y)},
                 {float((point.x - origin.x) / width), float((point.y - origin.y) / height), 0}}
            );
        }
        if (row > 0) {
            const auto index = uint32_t(2 * row);
            faces.push_back({{index - 2, index - 1, index + 1, index}, {0, 0, 0, 0}});
        }
    }
    stage_->layer()->setMeshTransform(
        lightmorph::MeshTransform::create(
            std::move(vertices), faces, lightmorph::MeshDepthNormalization::None, 0
        )
    );
    return true;
}
} // namespace morphglass::detail::dock
