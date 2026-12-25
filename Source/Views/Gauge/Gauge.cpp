//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "UiUi/Views/Gauge/Gauge.h"
#include "Path/Path.h"
#include "Scene/GradientLayer.h"
#include "Scene/ShapeLayer.h"
#include "UiUi/Views/Label/Label.h"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>

namespace uiui {
namespace {
constexpr double diameter = 58;
constexpr double ringWidth = 6;
// The open ring leaves a quarter of the turn at the bottom.
constexpr double openTurn = 0.75;
// The room between the marker and the bar it cuts.
constexpr double markerGap = 2;
constexpr double textSpacing = 8;

enum Text : size_t { Title, Value, Minimum, Maximum };

double barHeight(GaugeStyle style) {
    return style == GaugeStyle::LinearCapacity ? 4 : 6;
}

// Part of a turn, clockwise from the start angle, both as fractions of it.
ipr::Path arc(ipr::Point center, double radius, double start, double length) {
    ipr::Path path;
    const int pieces = std::max(1, static_cast<int>(std::ceil(length * 4)));
    const double step = length * 2 * std::numbers::pi / pieces;
    const double handle = 4.0 / 3 * std::tan(step / 4) * radius;
    double angle = start * 2 * std::numbers::pi;
    const auto at = [&](double angle) {
        return ipr::path::Vec2{center.x + std::cos(angle) * radius, center.y + std::sin(angle) * radius};
    };
    path.moveToPoint(at(angle));
    for (int piece = 0; piece < pieces; ++piece, angle += step) {
        const auto from = at(angle);
        const auto to = at(angle + step);
        path.addCurveToPoint(
            to,
            {from.x - std::sin(angle) * handle, from.y + std::cos(angle) * handle},
            {to.x + std::sin(angle + step) * handle, to.y - std::cos(angle + step) * handle}
        );
    }
    return path;
}
} // namespace

// The bar or the ring: its colors seen through the shape of what it fills.
class Gauge::Track final : public View {
    public:
    void install() {
        setUserInteractionEnabled(false);
        for (const auto &colors : {rest_, fill_}) {
            layer()->addSublayer(colors);
        }
        for (const auto &shape : {restShape_, fillShape_}) {
            shape->setFillColor({0, 0, 0, 0});
            shape->setStrokeColor({0, 0, 0, 1});
        }
        rest_->setMask(restShape_);
        fill_->setMask(fillShape_);
    }

    void show(GaugeStyle style, double fraction, std::vector<ipr::Color> colors) {
        const bool circular =
            style == GaugeStyle::AccessoryCircular || style == GaugeStyle::AccessoryCircularCapacity;
        const bool marks = style == GaugeStyle::AccessoryCircular || style == GaugeStyle::AccessoryLinear;
        if (colors.size() == 1) {
            colors.push_back(colors.front());
        }
        const auto size = bounds().size;
        const double width = circular ? ringWidth : size.height;
        const double turn = style == GaugeStyle::AccessoryCircular ? openTurn : 1;
        // Straight down is a quarter of a turn, and the closed ring starts at the top.
        const double start = style == GaugeStyle::AccessoryCircular ? 0.25 + (1 - openTurn) / 2 : 0.75;
        const ipr::Point center{size.width / 2, size.height / 2};
        const double radius = std::max(0.0, std::min(size.width, size.height) / 2 - width / 2);
        // The caps' halves lie within the bar.
        const double length = std::max(0.0, size.width - width);
        const auto part = [&](double from, double to) {
            if (circular) {
                return arc(center, radius, start + from * turn, std::max(1e-4, (to - from) * turn));
            }
            ipr::Path path;
            path.moveToPoint({width / 2 + from * length, center.y});
            path.addLineToPoint({width / 2 + std::max(to, from + 1e-4) * length, center.y});
            return path;
        };
        for (const auto &gradient : {rest_, fill_}) {
            gradient->setBounds({0, 0, size.width, size.height});
            gradient->setPosition(center);
            gradient->setColors(colors);
            // An open ring's colors start in the middle of its opening, away from the round ends.
            const double lead = (1 - turn) / 2;
            std::vector<double> locations;
            for (size_t index = 0; index < colors.size(); ++index) {
                locations.push_back(
                    lead + static_cast<double>(index) * turn / static_cast<double>(colors.size() - 1)
                );
            }
            gradient->setLocations(std::move(locations));
            gradient->setType(circular ? ipr::GradientType::Conic : ipr::GradientType::Axial);
            const double angle = (start - lead) * 2 * std::numbers::pi;
            gradient->setStartPoint(circular ? ipr::Point{0.5, 0.5} : ipr::Point{0, 0.5});
            gradient->setEndPoint(
                circular ? ipr::Point{0.5 + std::cos(angle) / 2, 0.5 + std::sin(angle) / 2}
                         : ipr::Point{1, 0.5}
            );
        }
        // What is left to fill is a faint trace of it; a marker has all of the bar at its full color.
        rest_->setOpacity(marks ? 1 : 0.2f);
        const ipr::path::StrokeStyle stroke{.width = width, .cap = ipr::path::LineCap::Round};
        for (const auto &shape : {restShape_, fillShape_}) {
            shape->setBounds({0, 0, size.width, size.height});
            shape->setPosition(center);
            shape->setStroke(stroke);
        }
        if (!marks) {
            restShape_->setPath(part(0, 1).data());
            fillShape_->setPath(part(0, fraction).data());
            fill_->setOpacity(fraction > 0 ? 1 : 0);
            return;
        }
        // The bar stops short of the marker at both sides, and their round ends follow its circle.
        const double whole = circular ? radius * 2 * std::numbers::pi * turn : length;
        const double reach = whole > 0 ? (width + markerGap) / whole : 1;
        ipr::Path bar;
        if (fraction - reach > 0) {
            bar.appendPath(part(0, fraction - reach));
        }
        if (fraction + reach < 1) {
            bar.appendPath(part(fraction + reach, 1));
        }
        restShape_->setPath(bar.data());
        fillShape_->setPath(part(fraction, fraction).data());
        fill_->setOpacity(1);
    }

    private:
    std::shared_ptr<ipr::GradientLayer> rest_ = std::make_shared<ipr::GradientLayer>();
    std::shared_ptr<ipr::GradientLayer> fill_ = std::make_shared<ipr::GradientLayer>();
    std::shared_ptr<ipr::ShapeLayer> restShape_ = std::make_shared<ipr::ShapeLayer>();
    std::shared_ptr<ipr::ShapeLayer> fillShape_ = std::make_shared<ipr::ShapeLayer>();
};

Gauge::Gauge() {
    for (auto &label : labels_) {
        label = std::make_shared<Label>();
    }
}

Gauge::~Gauge() = default;

void Gauge::install() {
    if (track_) {
        return;
    }
    track_ = std::make_shared<Track>();
    track_->install();
    addSubview(track_);
    for (const auto &label : labels_) {
        addSubview(label);
    }
    updateFonts();
}

void Gauge::updateFonts() {
    const bool circular = isCircular();
    const bool full = style_ == GaugeStyle::LinearCapacity;
    labels_[Title]->setFont(Font::systemFont(circular ? 11 : full ? 17 : 13));
    labels_[Value]->setFont(
        circular ? Font::systemFont(20, FontWeight::Medium) : Font::systemFont(full ? 15 : 12)
    );
    labels_[Value]->setTextColor(circular ? Color::label() : Color::secondaryLabel());
    for (const auto index : {Minimum, Maximum}) {
        labels_[index]->setFont(Font::systemFont(circular ? 11 : full ? 15 : 12));
        labels_[index]->setTextColor(circular ? Color::label() : Color::secondaryLabel());
    }
    for (const auto &label : labels_) {
        label->setTextAlignment(circular ? TextAlignment::Center : TextAlignment::Natural);
        label->setAdjustsFontSizeToFitWidth(circular);
        label->setMinimumScaleFactor(circular ? 0.5 : 0);
    }
}

void Gauge::setGaugeStyle(GaugeStyle style) {
    if (style_ == style) {
        return;
    }
    style_ = style;
    updateFonts();
    invalidateIntrinsicContentSize();
    setNeedsLayout();
}

double Gauge::fraction() const {
    return (value_ - minimum_) / (maximum_ - minimum_);
}

void Gauge::setValue(double value, bool animated) {
    if (!std::isfinite(value)) {
        throw std::invalid_argument("A gauge's value must be finite");
    }
    value_ = std::clamp(value, minimum_, maximum_);
    if (animated && window()) {
        shown_.setTarget(fraction());
        setNeedsAnimationUpdate();
    } else {
        shown_.snap(fraction());
    }
    setNeedsLayout();
}

void Gauge::setRange(double minimum, double maximum) {
    if (!std::isfinite(minimum) || !std::isfinite(maximum) || minimum >= maximum) {
        throw std::invalid_argument("A gauge's range must be finite and not empty");
    }
    minimum_ = minimum;
    maximum_ = maximum;
    setValue(value_);
}

void Gauge::setText(size_t index, std::string text) {
    if (texts_[index] == text) {
        return;
    }
    texts_[index] = std::move(text);
    labels_[index]->setText(texts_[index]);
    invalidateIntrinsicContentSize();
    setNeedsLayout();
}

void Gauge::setTitle(std::string title) {
    setText(Title, std::move(title));
}

void Gauge::setCurrentValueText(std::string text) {
    setText(Value, std::move(text));
}

void Gauge::setMinimumValueText(std::string text) {
    setText(Minimum, std::move(text));
}

void Gauge::setMaximumValueText(std::string text) {
    setText(Maximum, std::move(text));
}

void Gauge::setTintColors(std::vector<Color> colors) {
    colors_ = std::move(colors);
    setNeedsLayout();
}

void Gauge::tintColorDidChange() {
    View::tintColorDidChange();
    setNeedsLayout();
}

void Gauge::traitCollectionDidChange(const TraitCollection &previous) {
    View::traitCollectionDidChange(previous);
    if (previous.hasDifferentColorAppearance(traitCollection())) {
        setNeedsLayout();
    }
}

double Gauge::textHeight(size_t index) const {
    return texts_[index].empty() ? 0 : labels_[index]->sizeThatFits({}).height;
}

ipr::Size Gauge::sizeThatFits(ipr::Size size) const {
    if (isCircular()) {
        return {diameter, diameter};
    }
    double total = std::max({barHeight(style_), textHeight(Minimum), textHeight(Maximum)});
    if (style_ != GaugeStyle::AccessoryLinear) {
        for (const auto index : {Title, Value}) {
            total += texts_[index].empty() ? 0 : textHeight(index) + textSpacing / 2;
        }
    }
    return {size.width > 0 ? size.width : 200, total};
}

void Gauge::layoutSubviews() {
    View::layoutSubviews();
    install();
    const auto size = bounds().size;
    const bool reversed =
        effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    for (size_t index = 0; index < labels_.size(); ++index) {
        labels_[index]->setHidden(texts_[index].empty());
    }
    if (isCircular()) {
        const double side = std::min(size.width, size.height);
        const double left = (size.width - side) / 2;
        const double top = (size.height - side) / 2;
        const double scale = side / diameter;
        track_->setFrame({left, top, side, side});
        const double inner = std::max(0.0, side - (ringWidth + 5) * 2);
        const double value = labels_[Value]->sizeThatFits({}).height;
        labels_[Value]->setFrame({left + (side - inner) / 2, top + (side - value) / 2, inner, value});
        const bool open = style_ == GaugeStyle::AccessoryCircular;
        const bool ends = !texts_[Minimum].empty() || !texts_[Maximum].empty();
        labels_[Title]->setHidden(!open || ends || texts_[Title].empty());
        labels_[Minimum]->setHidden(!open || texts_[Minimum].empty());
        labels_[Maximum]->setHidden(!open || texts_[Maximum].empty());
        // The texts below lie in the ring's opening.
        const double line = std::max({textHeight(Title), textHeight(Minimum), textHeight(Maximum)});
        const double bottom = top + side - line + 2 * scale;
        labels_[Title]->setFrame({left + side * 0.25, bottom, side * 0.5, line});
        const double half = side * 0.24;
        const double first = left + side / 2 - half - 1;
        const double second = left + side / 2 + 1;
        labels_[Minimum]->setFrame({reversed ? second : first, bottom, half, line});
        labels_[Maximum]->setFrame({reversed ? first : second, bottom, half, line});
    } else {
        double top = 0;
        const auto line = [&](Text index) {
            if (texts_[index].empty() || style_ == GaugeStyle::AccessoryLinear) {
                labels_[index]->setHidden(true);
                return;
            }
            const double height = labels_[index]->sizeThatFits({}).height;
            top += index == Value ? textSpacing / 2 : 0;
            labels_[index]->setFrame({0, top, size.width, height});
            top += height + (index == Title ? textSpacing / 2 : 0);
        };
        line(Title);
        const double thickness = barHeight(style_);
        double row = thickness;
        double leading = 0;
        double trailing = 0;
        for (const auto index : {Minimum, Maximum}) {
            if (!texts_[index].empty()) {
                const auto fitting = labels_[index]->sizeThatFits({});
                row = std::max(row, fitting.height);
                (index == Minimum ? leading : trailing) = fitting.width + textSpacing;
            }
        }
        const auto place = [&](const std::shared_ptr<View> &view, double x, double width, double height) {
            view->setFrame({reversed ? size.width - x - width : x, top + (row - height) / 2, width, height});
        };
        place(labels_[Minimum], 0, std::max(0.0, leading - textSpacing), row);
        place(
            labels_[Maximum], size.width - trailing + textSpacing, std::max(0.0, trailing - textSpacing), row
        );
        place(track_, leading, std::max(0.0, size.width - leading - trailing), thickness);
        track_->setTransform(ipr::Transform3D::scale(reversed ? -1 : 1, 1));
        top += row;
        line(Value);
    }
    if (isCircular()) {
        track_->setTransform({});
    }
    std::vector<ipr::Color> colors;
    for (const auto &color : colors_) {
        colors.push_back(color.components(traitCollection()));
    }
    if (colors.empty()) {
        colors.push_back(tintColor().components(traitCollection()));
    }
    track_->show(style_, std::clamp(shown_.value(), 0.0, 1.0), std::move(colors));
}

bool Gauge::advanceAnimations(double timestamp) {
    const bool more = View::advanceAnimations(timestamp);
    const double dt = timestamp_ ? timestamp - *timestamp_ : 0;
    if (!shown_.isRunning()) {
        timestamp_.reset();
        return more;
    }
    timestamp_ = timestamp;
    shown_.advance(dt);
    setNeedsLayout();
    if (!shown_.isRunning()) {
        timestamp_.reset();
        return more;
    }
    return true;
}
} // namespace uiui
