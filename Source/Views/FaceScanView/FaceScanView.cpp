//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Views/FaceScanView/FaceScanView.h"
#include "Path/Path.h"
#include "Scene/ShapeLayer.h"
#include "Source/Views/FaceScanView/CheckMark.h"
#include "Source/Views/ShapeView/PathArc.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Application/WindowScene.h"
#include "Morphglass/Text/Localization/Localization.h"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

namespace morphglass {
namespace {
using lightmorph::path::Vec2;

constexpr double defaultSide = 60;
// Of the side.
constexpr double lineWidth = 0.075;
constexpr double faceLineWidth = 0.068;
// What shows of a corner is its arc and a little of its sides.
constexpr double cornerRadius = 0.25;
constexpr double cornerSide = 0.015;

// When each part of a recognition starts and ends, measured frame by frame on public videos.
struct Span {
    double start;
    double end;

    double fraction(double time) const {
        return std::clamp((time - start) / (end - start), 0.0, 1.0);
    }
};

constexpr Span joins{0, 0.16};
constexpr Span leaves{0.09, 0.16};
constexpr Span rounds{0.14, 0.23};
constexpr Span turns{0.2, 0.68};
constexpr Span checks{0.72, FaceScanView::recognitionDuration};

// From how a state is left to the start of the next one.
constexpr double blendDuration = 0.12;
// Back from the check mark to the face.
constexpr double returnDuration = 0.3;
constexpr double breath = 1;
constexpr double faintOpacity = 0.6;
constexpr double shakes = 3;
constexpr double shakeReach = 0.11;
// Between where a hoop is seen and where it was before that.
constexpr double trailStep = 1.0 / 60;

double eased(double fraction) {
    return fraction * fraction * (3 - 2 * fraction);
}

// A circle of the ball around the glyph. It turns around a line through its middle, which may turn too.
// Angles are fractions of a turn, and times of the whole movement.
struct Hoop {
    double line;
    double lineEnd;
    double start;
};

constexpr std::array<Hoop, 3> ball = {{{-0.01, -0.25, 0}, {0.25, 0.25, 0}, {0.4, 0.27, 0.12}}};

void appendHoop(
    lightmorph::Path &path,
    const Hoop &hoop,
    lightmorph::Point center,
    double radius,
    double width,
    double spin
) {
    const double fraction = std::clamp((spin - hoop.start) / (1 - hoop.start), 0.0, 1.0);
    // Almost even, and soft at its ends.
    const double turn = fraction - 0.3 * std::sin(fraction * 2 * std::numbers::pi) / (2 * std::numbers::pi);
    const double line = std::lerp(hoop.line, hoop.lineEnd, eased(std::min(1.0, turn * 2)));
    const double cosine = std::cos(line * 2 * std::numbers::pi);
    const double sine = std::sin(line * 2 * std::numbers::pi);
    // One seen from its edge would have no inside.
    const double height = std::max(0.02, std::abs(std::cos(turn * 2 * std::numbers::pi)));
    // Both edges of its line, the inner one backwards. As a line, the engine takes twenty times longer.
    constexpr int sides = 72;
    for (const double edge : {1.0, -1.0}) {
        for (int side = 0; side < sides; ++side) {
            const double angle = edge * side * 2 * std::numbers::pi / sides;
            // With more points where a flat one bends.
            const double x = std::cos(angle);
            const double y = std::sin(angle) * std::sqrt(height);
            const double length = std::hypot(x, y);
            const double normalX = height * x;
            const double normalY = y;
            const double offset = edge * width / 2 / std::hypot(normalX, normalY);
            const double across = x / length * radius + normalX * offset;
            const double down = y / length * height * radius + normalY * offset;
            const Vec2 point{
                center.x + across * cosine - down * sine, center.y + across * sine + down * cosine
            };
            if (side == 0) {
                path.moveToPoint(point);
            } else {
                path.addLineToPoint(point);
            }
        }
        path.closeSubpath();
    }
}

// The four corners of a square with its middle at a point, or the circle that they become.
lightmorph::Path framePath(lightmorph::Point center, double half, double joined, double round) {
    const double radius = std::lerp(cornerRadius * 2, 1.0, round) * half;
    const double side = half - radius;
    const double shown = std::lerp(std::min(cornerSide * 2 * half, side), side, joined);
    lightmorph::Path path;
    for (int corner = 0; corner < 4; ++corner) {
        // From the left end of the one at the top left, clockwise.
        const double angle = (0.5 + corner * 0.25) * 2 * std::numbers::pi;
        const double x = std::cos(angle);
        const double y = std::sin(angle);
        lightmorph::Path piece;
        // Along its first side, the arc, and along the second one.
        const lightmorph::Point middle{center.x + (x - y) * side, center.y + (y + x) * side};
        // A circle has no sides, and the engine draws no lines without a length.
        const bool hasSides = shown > 1e-3;
        if (hasSides) {
            piece.moveToPoint({middle.x + x * radius + y * shown, middle.y + y * radius - x * shown});
        }
        detail::addArc(piece, middle, radius, 0.5 + corner * 0.25, 0.25);
        if (hasSides) {
            piece.addLineToPoint({middle.x - y * radius - x * shown, middle.y + x * radius - y * shown});
        }
        path.appendPath(piece);
    }
    return path;
}

// In a square of side 1.
lightmorph::Path facePath() {
    lightmorph::Path path;
    for (const double x : {0.31, 0.69}) {
        path.moveToPoint({x, 0.3});
        path.addLineToPoint({x, 0.42});
    }
    path.moveToPoint({0.525, 0.3});
    path.addCurveToPoint({0.455, 0.54}, {0.525, 0.4}, {0.525, 0.525});
    path.moveToPoint({0.31, 0.695});
    path.addCurveToPoint({0.69, 0.695}, {0.4, 0.8}, {0.6, 0.8});
    return path;
}

void place(lightmorph::Layer &layer, double side) {
    layer.setBounds({0, 0, side, side});
    layer.setPosition({side / 2, side / 2});
}

void setLine(lightmorph::ShapeLayer &layer, const lightmorph::Path &path, double width) {
    layer.setStroke(
        lightmorph::path::StrokeStyle{
            width, lightmorph::path::LineJoin::Round, lightmorph::path::LineCap::Round, 10
        }
    );
    layer.setPath(path.data());
}

std::shared_ptr<lightmorph::ShapeLayer> makeLine() {
    auto layer = std::make_shared<lightmorph::ShapeLayer>();
    layer->setFills(false);
    return layer;
}
} // namespace

FaceScanView::FaceScanView()
    : glyph_(std::make_shared<lightmorph::Layer>()), frame_(makeLine()), face_(makeLine()),
      check_(makeLine()) {
    layer()->setName("FaceScanView");
    layer()->addSublayer(glyph_);
    for (size_t index = 0; index < hoops_.size(); ++index) {
        hoops_[index] = std::make_shared<lightmorph::ShapeLayer>();
        const double age = static_cast<double>(index) / hoops_.size();
        hoops_[index]->setOpacity(index == 0 ? 1 : 0.5 * (1 - age));
    }
    // The oldest under the others.
    for (auto hoop = hoops_.rbegin(); hoop != hoops_.rend(); ++hoop) {
        glyph_->addSublayer(*hoop);
    }
    for (const auto &line : {frame_, face_, check_}) {
        glyph_->addSublayer(line);
    }
}

FaceScanView::~FaceScanView() = default;

std::shared_ptr<FaceScanView> FaceScanView::create() {
    const std::shared_ptr<FaceScanView> view(new FaceScanView);
    view->setUserInteractionEnabled(false);
    view->setFrame({0, 0, defaultSide, defaultSide});
    view->updateColor();
    return view;
}

FaceScanView::Look FaceScanView::lookOf(FaceScanState state, double elapsed, bool still) {
    Look look;
    switch (state) {
        case FaceScanState::Idle:
            break;
        case FaceScanState::Scanning: {
            // It fades and comes back in each breath.
            const double depth = (1 - std::cos(elapsed / breath * 2 * std::numbers::pi)) / 2;
            look.opacity = std::lerp(1.0, faintOpacity, depth);
            look.scale = still ? 1 : std::lerp(1.0, 0.97, depth);
            break;
        }
        case FaceScanState::Recognized:
            look.joined = eased(joins.fraction(elapsed));
            look.face = 1 - leaves.fraction(elapsed);
            look.round = eased(rounds.fraction(elapsed));
            look.spin = turns.fraction(elapsed);
            look.check = eased(checks.fraction(elapsed));
            break;
        case FaceScanState::Failed: {
            const double fraction = std::clamp(elapsed / failureDuration, 0.0, 1.0);
            if (!still) {
                look.shift = shakeReach * std::sin(fraction * shakes * 2 * std::numbers::pi) * (1 - fraction);
            }
            break;
        }
    }
    return look;
}

FaceScanView::Look FaceScanView::between(const Look &from, const Look &to, double fraction) {
    const auto mix = [&](double Look::*part) { return std::lerp(from.*part, to.*part, fraction); };
    return {
        .joined = mix(&Look::joined),
        .round = mix(&Look::round),
        .face = mix(&Look::face),
        .spin = to.spin,
        .check = mix(&Look::check),
        .opacity = mix(&Look::opacity),
        .scale = mix(&Look::scale),
        .shift = mix(&Look::shift)
    };
}

FaceScanView::Look FaceScanView::lookAt(double elapsed) const {
    if (traitCollection().accessibilityReduceMotion) {
        // One gives way to the other, and nothing goes from its place.
        const double half = blendDuration;
        auto look = elapsed < half
                        ? from_
                        : lookOf(state_, state_ == FaceScanState::Scanning ? elapsed - half : 10, true);
        look.spin = 0;
        look.opacity *= std::min(1.0, std::abs(elapsed - half) / half);
        return look;
    }
    const auto look = lookOf(state_, elapsed, false);
    const bool returns = state_ != FaceScanState::Recognized && from_.joined > 0;
    const double fraction = std::min(1.0, elapsed / (returns ? returnDuration : blendDuration));
    return fraction < 1 ? between(from_, look, eased(fraction)) : look;
}

void FaceScanView::setState(FaceScanState state, bool animated, std::function<void(bool)> completion) {
    settle(false);
    const bool changed = state != state_;
    state_ = state;
    from_ = shown_;
    if (!animated || !window()) {
        show(lookOf(state, 10, false));
        moves_ = state == FaceScanState::Scanning;
    } else {
        moves_ = true;
    }
    const auto scene = window() ? window()->windowScene() : nullptr;
    if (changed && scene && (state == FaceScanState::Recognized || state == FaceScanState::Failed)) {
        scene->postAccessibilityAnnouncement(defaultAccessibilityValue());
    }
    if (moves_) {
        setNeedsAnimationUpdate();
    }
    if (moves_ && state != FaceScanState::Scanning) {
        completion_ = std::move(completion);
    } else if (completion) {
        completion(true);
    }
}

void FaceScanView::settle(bool finished) {
    moves_ = false;
    startTime_.reset();
    if (const auto completion = std::exchange(completion_, {})) {
        completion(finished);
    }
}

bool FaceScanView::advanceAnimations(double timestamp) {
    if (!moves_ || !window()) {
        return false;
    }
    if (!startTime_) {
        startTime_ = timestamp;
    }
    const double elapsed = std::max(0.0, timestamp - *startTime_);
    show(lookAt(elapsed));
    const double duration = state_ == FaceScanState::Recognized ? recognitionDuration
                            : state_ == FaceScanState::Failed   ? failureDuration
                                                                : returnDuration;
    if (state_ != FaceScanState::Scanning && elapsed >= duration) {
        settle(true);
    }
    // The completion may have started another.
    return moves_;
}

void FaceScanView::didMoveToWindow() {
    View::didMoveToWindow();
    if (window()) {
        if (moves_) {
            setNeedsAnimationUpdate();
        }
        return;
    }
    if (state_ == FaceScanState::Scanning) {
        startTime_.reset();
    } else if (moves_) {
        show(lookOf(state_, 10, false));
        settle(false);
    }
}

void FaceScanView::show(const Look &look) {
    const auto size = bounds().size;
    const double side = std::min(size.width, size.height);
    const auto before = std::exchange(shown_, look);
    if (!(side > 0)) {
        return;
    }
    glyph_->setBounds({0, 0, side, side});
    glyph_->setPosition({size.width / 2 + look.shift * side, size.height / 2});
    glyph_->setOpacity(look.opacity);
    glyph_->setTransform(lightmorph::Transform3D::scale(look.scale, look.scale, 1));

    // What stays as it is does not have its lines prepared again.
    const bool resized = std::exchange(side_, side) != side;
    if (resized) {
        for (const auto &line : glyph_->sublayers()) {
            place(*line, side);
        }
    }
    const auto changes = [&](auto... parts) { return resized || ((before.*parts != look.*parts) || ...); };
    const lightmorph::Point center{side / 2, side / 2};
    const double half = side * (1 - lineWidth) / 2;
    if (changes(&Look::joined, &Look::round, &Look::spin)) {
        const bool spins = look.spin > 0 && look.spin < 1;
        if (spins) {
            frame_->setPath(std::nullopt);
        } else {
            setLine(*frame_, framePath(center, half, look.joined, look.round), lineWidth * side);
        }
        for (size_t index = 0; index < hoops_.size(); ++index) {
            if (!spins) {
                hoops_[index]->setPath(std::nullopt);
                continue;
            }
            const double age = static_cast<double>(index) * trailStep / (turns.end - turns.start);
            lightmorph::Path path;
            for (const auto &hoop : ball) {
                appendHoop(path, hoop, center, half, lineWidth * side, std::max(0.0, look.spin - age));
            }
            hoops_[index]->setPath(path.data());
        }
    }
    face_->setOpacity(look.face);
    if (resized) {
        auto path = facePath();
        path.applyTransform(side, 0, 0, side, 0, 0);
        setLine(*face_, path, faceLineWidth * side);
    }
    if (changes(&Look::check)) {
        if (look.check > 0) {
            setLine(*check_, detail::checkMark({0, 0, side, side}, look.check), lineWidth * side);
        } else {
            check_->setPath(std::nullopt);
        }
    }
}

void FaceScanView::updateColor() {
    const auto color = tintColor().components(traitCollection());
    const lightmorph::Color line(
        static_cast<float>(color.red),
        static_cast<float>(color.green),
        static_cast<float>(color.blue),
        static_cast<float>(color.alpha)
    );
    for (const auto &layer : {frame_, face_, check_}) {
        layer->setStrokeColor(line);
    }
    for (const auto &hoop : hoops_) {
        hoop->setFillColor(line);
    }
}

void FaceScanView::layoutSubviews() {
    View::layoutSubviews();
    show(shown_);
}

void FaceScanView::tintColorDidChange() {
    View::tintColorDidChange();
    updateColor();
}

void FaceScanView::traitCollectionDidChange(const TraitCollection &previous) {
    View::traitCollectionDidChange(previous);
    updateColor();
}

lightmorph::Size FaceScanView::sizeThatFits(lightmorph::Size) const {
    return {defaultSide, defaultSide};
}

std::string FaceScanView::defaultAccessibilityLabel() const {
    return Localization::text("Face Recognition");
}

std::string FaceScanView::defaultAccessibilityValue() const {
    switch (state_) {
        case FaceScanState::Idle:
            return {};
        case FaceScanState::Scanning:
            return Localization::text("Looking for You…");
        case FaceScanState::Recognized:
            return Localization::text("Recognized");
        case FaceScanState::Failed:
            return Localization::text("Not Recognized");
    }
    return {};
}

AccessibilityTraits FaceScanView::defaultAccessibilityTraits() const {
    return AccessibilityTraits::StaticText;
}
} // namespace morphglass
