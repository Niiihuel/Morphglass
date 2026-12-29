//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Views/FaceEnrollmentView/FaceEnrollmentView.h"
#include "Path/Path.h"
#include "Scene/ShapeLayer.h"
#include "Source/Views/FaceScanView/CheckMark.h"
#include "Morphglass/Text/Localization/Localization.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace morphglass {
namespace {
constexpr double defaultSide = 220;
// Of the side.
constexpr double contentSide = 0.8;
constexpr double markStart = 0.43;
constexpr double restEnd = 0.485;
constexpr double filledEnd = 0.5;
constexpr double markWidth = 0.011;
constexpr double circleWidth = 0.028;
constexpr double checkSide = 0.5;
// In seconds: one mark, from the first mark of a side to its last one, and the end.
constexpr double fillDuration = 0.25;
constexpr double sweepDuration = 0.35;
constexpr double endDuration = 0.6;
// Of the end: when the marks have left, and when the check mark starts.
constexpr double marksLeave = 0.4;
constexpr double checkStart = 0.45;

lightmorph::Color colorOf(const Color &color, const TraitCollection &traits) {
    const auto parts = color.components(traits);
    return {
        static_cast<float>(parts.red),
        static_cast<float>(parts.green),
        static_cast<float>(parts.blue),
        static_cast<float>(parts.alpha)
    };
}
} // namespace

FaceEnrollmentView::FaceEnrollmentView()
    : content_(std::make_shared<View>()), ring_(std::make_shared<lightmorph::Layer>()) {
    layer()->setName("FaceEnrollmentView");
    layer()->addSublayer(ring_);
    for (auto &mark : marks_) {
        mark = std::make_shared<lightmorph::Layer>();
        mark->setCornerCurve(lightmorph::CornerCurve::Circular);
        ring_->addSublayer(mark);
    }
    for (auto *line : {&circle_, &check_}) {
        *line = std::make_shared<lightmorph::ShapeLayer>();
        (*line)->setFills(false);
        layer()->addSublayer(*line);
    }
    content_->setClipsToBounds(true);
}

FaceEnrollmentView::~FaceEnrollmentView() = default;

std::shared_ptr<FaceEnrollmentView> FaceEnrollmentView::create() {
    const std::shared_ptr<FaceEnrollmentView> view(new FaceEnrollmentView);
    view->addSubview(view->content_);
    view->setFrame({0, 0, defaultSide, defaultSide});
    view->show();
    return view;
}

size_t FaceEnrollmentView::capturedCount() const {
    return static_cast<size_t>(std::ranges::count(captured_, true));
}

void FaceEnrollmentView::setCaptured(size_t sector, bool captured, bool animated) {
    if (captured_.at(sector) != captured) {
        captured_[sector] = captured;
        change(animated);
    }
}

void FaceEnrollmentView::setFinished(bool finished, bool animated) {
    if (finished_ != finished) {
        finished_ = finished;
        change(animated);
    }
}

double FaceEnrollmentView::goal(size_t mark) const {
    // The middle of the first side is at the top.
    constexpr size_t marksOfSector = markCount / sectorCount;
    return captured_[(mark + marksOfSector / 2) % markCount / marksOfSector] ? 1 : 0;
}

void FaceEnrollmentView::change(bool animated) {
    if (animated && window()) {
        setNeedsAnimationUpdate();
        return;
    }
    for (size_t mark = 0; mark < markCount; ++mark) {
        filled_[mark] = goal(mark);
    }
    end_ = finished_ ? 1 : 0;
    show();
}

bool FaceEnrollmentView::advanceAnimations(double timestamp) {
    if (!window()) {
        return false;
    }
    const double step = std::clamp(timestamp - lastTime_.value_or(timestamp), 0.0, 0.1);
    lastTime_ = timestamp;
    bool moves = false;
    const auto approach = [&](double &value, double goal, double duration) {
        value =
            goal > value ? std::min(goal, value + step / duration) : std::max(goal, value - step / duration);
        moves = moves || value != goal;
    };
    // A side fills clockwise: each mark waits for the one before it, unless that one was of another side.
    constexpr size_t marksOfSector = markCount / sectorCount;
    constexpr double wait = sweepDuration / marksOfSector / fillDuration;
    const auto before = filled_;
    for (size_t mark = 0; mark < markCount; ++mark) {
        const bool first = (mark + marksOfSector / 2) % marksOfSector == 0;
        const bool waits = !first && before[mark] == 0 && before[(mark + markCount - 1) % markCount] < wait;
        if (goal(mark) > 0 && waits) {
            moves = true;
        } else {
            approach(filled_[mark], goal(mark), fillDuration);
        }
    }
    approach(end_, finished_ ? 1 : 0, endDuration);
    show();
    if (!moves) {
        lastTime_.reset();
    }
    return moves;
}

void FaceEnrollmentView::didMoveToWindow() {
    View::didMoveToWindow();
    if (!window()) {
        lastTime_.reset();
        change(false);
    }
}

void FaceEnrollmentView::show() {
    const auto size = bounds().size;
    const double side = std::min(size.width, size.height);
    if (!(side > 0)) {
        return;
    }
    const lightmorph::Point center{size.width / 2, size.height / 2};
    const lightmorph::Rect box{0, 0, size.width, size.height};
    const auto draw =
        [&](lightmorph::ShapeLayer &layer, const lightmorph::Path &path, double width, double opacity) {
            layer.setOpacity(opacity);
            layer.setBounds(box);
            layer.setPosition(center);
            layer.setStroke(
                lightmorph::path::StrokeStyle{
                    width * side, lightmorph::path::LineJoin::Round, lightmorph::path::LineCap::Round, 10
                }
            );
            layer.setPath(path.data());
        };
    const auto rest = colorOf(Color::tertiaryLabel(), traitCollection());
    const auto tint = colorOf(tintColor(), traitCollection());
    const double left = std::max(0.0, 1 - end_ / marksLeave);
    ring_->setBounds(box);
    ring_->setPosition(center);
    ring_->setOpacity(left);
    for (size_t index = 0; index < markCount; ++index) {
        const double angle = (static_cast<double>(index) / markCount - 0.25) * 2 * std::numbers::pi;
        const double end = std::lerp(restEnd, filledEnd, filled_[index]);
        const double middle = (markStart + end) / 2 * side;
        auto &mark = *marks_[index];
        mark.setBounds({0, 0, (end - markStart) * side, markWidth * side});
        mark.setCornerRadius(markWidth * side / 2);
        mark.setPosition({center.x + std::cos(angle) * middle, center.y + std::sin(angle) * middle});
        mark.setTransform(lightmorph::Transform3D::rotation(angle, 0, 0, 1));
        const auto part = static_cast<float>(filled_[index]);
        mark.setBackgroundColor(
            lightmorph::Color{
                std::lerp(rest.red, tint.red, part),
                std::lerp(rest.green, tint.green, part),
                std::lerp(rest.blue, tint.blue, part),
                std::lerp(rest.alpha, tint.alpha, part)
            }
        );
    }
    for (const auto &line : {circle_, check_}) {
        line->setStrokeColor(tint);
    }
    const double radius = (filledEnd - circleWidth / 2) * side;
    const lightmorph::Rect whole{center.x - radius, center.y - radius, 2 * radius, 2 * radius};
    draw(*circle_, lightmorph::Path::ellipse(whole), circleWidth, std::min(1.0, end_ / marksLeave));
    const double inner = checkSide * side;
    draw(
        *check_,
        detail::checkMark(
            {center.x - inner / 2, center.y - inner / 2, inner, inner},
            std::clamp((end_ - checkStart) / (1 - checkStart), 0.0, 1.0)
        ),
        circleWidth,
        end_ > checkStart ? 1 : 0
    );
    content_->setAlpha(left);
}

void FaceEnrollmentView::layoutSubviews() {
    View::layoutSubviews();
    const auto size = bounds().size;
    const double side = std::min(size.width, size.height) * contentSide;
    content_->setFrame({(size.width - side) / 2, (size.height - side) / 2, side, side});
    content_->layer()->setCornerCurve(lightmorph::CornerCurve::Circular);
    content_->layer()->setCornerRadius(side / 2);
    show();
}

void FaceEnrollmentView::tintColorDidChange() {
    View::tintColorDidChange();
    show();
}

void FaceEnrollmentView::traitCollectionDidChange(const TraitCollection &previous) {
    View::traitCollectionDidChange(previous);
    show();
}

lightmorph::Size FaceEnrollmentView::sizeThatFits(lightmorph::Size) const {
    return {defaultSide, defaultSide};
}

std::string FaceEnrollmentView::defaultAccessibilityLabel() const {
    return Localization::text("Face Recognition");
}

std::string FaceEnrollmentView::defaultAccessibilityValue() const {
    return Localization::text("%1 of %2", {std::to_string(capturedCount()), std::to_string(sectorCount)});
}

AccessibilityTraits FaceEnrollmentView::defaultAccessibilityTraits() const {
    return AccessibilityTraits::StaticText;
}
} // namespace morphglass
