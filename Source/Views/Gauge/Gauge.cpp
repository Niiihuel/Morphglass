//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Views/Gauge/Gauge.h"
#include "Source/Accessibility/AccessibilityTree.h"
#include "Path/Path.h"
#include "Scene/GradientLayer.h"
#include "Scene/ShapeLayer.h"
#include "Source/Colors/Internal/GradientDrawing.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/ProgressView/ProgressView.h"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>

namespace morphglass {
namespace {
// Measured from SwiftUI in iOS 27.
constexpr double diameter = 58;
constexpr double ringWidth = diameter / 10.5;
// The open ring leaves more of the turn at the bottom to the texts of its ends than to its title.
constexpr double openTurn = 0.75;
constexpr double endedTurn = 2.0 / 3;
constexpr double textSpacing = 8;
// Around a bar between its title and its value.
constexpr double aboveBar = 10.5;
constexpr double belowBar = 6.5;
constexpr double smallSpacing = 4;
// Of the texts in the ring's opening, from its top.
constexpr double endsTop = 42;
// What is left to fill of a ring is a faint trace of it.
constexpr float restOpacity = 0.35f;

enum Text : size_t { Title, Value, Minimum, Maximum };

double barHeight(GaugeStyle style) {
    switch (style) {
        case GaugeStyle::LinearCapacity:
            return 16;
        case GaugeStyle::AccessoryLinear:
            return 8;
        default:
            return 4;
    }
}

// Part of a turn, clockwise from the start angle, both as fractions of it.
lightmorph::Path arc(lightmorph::Point center, double radius, double start, double length) {
    lightmorph::Path path;
    const int pieces = std::max(1, static_cast<int>(std::ceil(length * 4)));
    const double step = length * 2 * std::numbers::pi / pieces;
    const double handle = 4.0 / 3 * std::tan(step / 4) * radius;
    double angle = start * 2 * std::numbers::pi;
    const auto at = [&](double angle) {
        return lightmorph::path::Vec2{
            center.x + std::cos(angle) * radius, center.y + std::sin(angle) * radius
        };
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
        hole_->setBackgroundColor({0, 0, 0, 1});
        hole_->setCompositingMode(lightmorph::CompositingMode::DestinationOut);
        cut_->addSublayer(restShape_);
        cut_->addSublayer(hole_);
        rest_->setMask(cut_);
        fill_->setMask(fillShape_);
        shade_->setBackgroundColor({0, 0, 0, 1});
        shade_->setShadowColor(lightmorph::Color{0, 0, 0, 1});
        shade_->setShadowOpacity(0.9f);
        shade_->setShadowOffset({0, 0});
        shade_->setShadowRadius(1);
        rest_->addSublayer(shade_);
    }

    // `rest` is the color of what a bar has left to fill, and `turn` how much of a turn a ring takes.
    void show(
        GaugeStyle style,
        double fraction,
        double turn,
        std::vector<lightmorph::Color> colors,
        lightmorph::Color rest
    ) {
        const bool circular =
            style == GaugeStyle::AccessoryCircular || style == GaugeStyle::AccessoryCircularCapacity;
        const bool marks = style == GaugeStyle::AccessoryCircular || style == GaugeStyle::AccessoryLinear;
        if (colors.size() == 1) {
            colors.push_back(colors.front());
        }
        const auto size = bounds().size;
        const double side = std::min(size.width, size.height);
        const double width = circular ? side / diameter * ringWidth : size.height;
        // Straight down is a quarter of a turn, and the closed ring starts at the top.
        const double start = turn < 1 ? 0.25 + (1 - turn) / 2 : 0.75;
        const lightmorph::Point center{size.width / 2, size.height / 2};
        const double radius = std::max(0.0, side / 2 - width / 2);
        // The caps' halves lie within the bar.
        const double length = std::max(0.0, size.width - width);
        const auto part = [&](double from, double to) {
            if (circular) {
                return arc(center, radius, start + from * turn, std::max(1e-4, (to - from) * turn));
            }
            lightmorph::Path path;
            path.moveToPoint({width / 2 + from * length, center.y});
            path.addLineToPoint({width / 2 + std::max(to, from + 1e-4) * length, center.y});
            return path;
        };
        const auto at = [&](double fraction) {
            const double angle = (start + fraction * turn) * 2 * std::numbers::pi;
            return circular
                       ? lightmorph::
                             Point{center.x + std::cos(angle) * radius, center.y + std::sin(angle) * radius}
                       : lightmorph::Point{width / 2 + fraction * length, center.y};
        };
        // An open ring's colors start in the middle of its opening, away from the round ends.
        const double lead = (1 - turn) / 2;
        for (const auto &gradient : {rest_, fill_}) {
            gradient->setBounds({0, 0, size.width, size.height});
            gradient->setPosition(center);
            gradient->setType(circular ? lightmorph::GradientType::Conic : lightmorph::GradientType::Axial);
            const double angle = (start - lead) * 2 * std::numbers::pi;
            gradient->setStartPoint(circular ? lightmorph::Point{0.5, 0.5} : lightmorph::Point{0, 0.5});
            gradient->setEndPoint(
                circular ? lightmorph::Point{0.5 + std::cos(angle) / 2, 0.5 + std::sin(angle) / 2}
                         : lightmorph::Point{1, 0.5}
            );
        }
        std::vector<detail::ColorStop> stops;
        for (size_t index = 0; index < colors.size(); ++index) {
            const double location = static_cast<double>(index) / static_cast<double>(colors.size() - 1);
            stops.push_back({lead + location * turn, colors[index]});
        }
        detail::setColorStops(*fill_, stops);
        if (!marks) {
            for (auto &[location, color] : stops) {
                if (circular) {
                    color.alpha *= restOpacity;
                } else {
                    color = rest;
                }
            }
        }
        detail::setColorStops(*rest_, stops);
        const lightmorph::path::StrokeStyle stroke{.width = width, .cap = lightmorph::path::LineCap::Round};
        for (const auto &shape : {restShape_, fillShape_}) {
            shape->setBounds({0, 0, size.width, size.height});
            shape->setPosition(center);
            shape->setStroke(stroke);
        }
        cut_->setBounds({0, 0, size.width, size.height});
        cut_->setPosition(center);
        restShape_->setPath(part(0, 1).data());
        // The end of a ring casts a shade on what is left of it.
        shade_->setOpacity(circular && !marks && fraction > 0 ? 1 : 0);
        shade_->setBounds({0, 0, width, width});
        shade_->setCornerRadius(width / 2);
        shade_->setPosition(at(fraction));
        const double cut = circular ? width * 0.9 : width;
        hole_->setOpacity(marks ? 1 : 0);
        hole_->setBounds({0, 0, 2 * cut, 2 * cut});
        hole_->setCornerRadius(cut);
        hole_->setPosition(at(fraction));
        fill_->setOpacity(marks || fraction > 0 ? 1 : 0);
        if (marks) {
            fillShape_->setPath(part(fraction, fraction).data());
        } else if (circular) {
            fillShape_->setPath(part(0, fraction).data());
        } else {
            // A whole bar comes in from the start, which the ends of this one cut.
            lightmorph::Path path;
            const double end = fraction * size.width - width / 2;
            path.moveToPoint({end - length, center.y});
            path.addLineToPoint({end, center.y});
            fillShape_->setPath(path.data());
        }
        setClipsToBounds(!marks && !circular);
        layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
        layer()->setCornerRadius(!marks && !circular ? width / 2 : 0);
    }

    private:
    std::shared_ptr<lightmorph::GradientLayer> rest_ = std::make_shared<lightmorph::GradientLayer>();
    std::shared_ptr<lightmorph::GradientLayer> fill_ = std::make_shared<lightmorph::GradientLayer>();
    std::shared_ptr<lightmorph::ShapeLayer> restShape_ = std::make_shared<lightmorph::ShapeLayer>();
    std::shared_ptr<lightmorph::ShapeLayer> fillShape_ = std::make_shared<lightmorph::ShapeLayer>();
    std::shared_ptr<lightmorph::Layer> cut_ = std::make_shared<lightmorph::Layer>();
    std::shared_ptr<lightmorph::Layer> hole_ = std::make_shared<lightmorph::Layer>();
    std::shared_ptr<lightmorph::Layer> shade_ = std::make_shared<lightmorph::Layer>();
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
    bar_ = std::make_shared<ProgressView>();
    bar_->setProgress(static_cast<float>(fraction()), false);
    addSubview(track_);
    addSubview(bar_);
    for (const auto &label : labels_) {
        addSubview(label);
    }
    updateFonts();
}

void Gauge::updateFonts() {
    const bool circular = isCircular();
    const bool small = style_ == GaugeStyle::AccessoryLinearCapacity;
    const auto ends = circular                                ? Font::systemFont(11, FontWeight::Medium)
                      : style_ == GaugeStyle::AccessoryLinear ? Font::systemFont(17, FontWeight::Semibold)
                                                              : Font::systemFont(17);
    labels_[Title]->setFont(circular ? ends : Font::systemFont(17));
    labels_[Value]->setFont(
        circular ? Font::systemFont(24, FontWeight::Medium) : Font::systemFont(small ? 12 : 17)
    );
    labels_[Value]->setTextColor(small ? Color::secondaryLabel() : Color::label());
    labels_[Minimum]->setFont(ends);
    labels_[Maximum]->setFont(ends);
    for (const auto &label : labels_) {
        label->setTextAlignment(small ? TextAlignment::Natural : TextAlignment::Center);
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
    if (bar_) {
        bar_->setProgress(static_cast<float>(fraction()), animated && window());
    }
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

lightmorph::Size Gauge::sizeThatFits(lightmorph::Size size) const {
    if (isCircular()) {
        return {diameter, diameter};
    }
    const double width = size.width > 0 ? size.width : 200;
    const double bar = barHeight(style_);
    const double ends = std::max(textHeight(Minimum), textHeight(Maximum));
    const double title = textHeight(Title);
    const double value = textHeight(Value);
    switch (style_) {
        case GaugeStyle::LinearCapacity:
            return {
                width,
                std::max(bar, ends) + (title > 0 ? title + aboveBar : 0) + (value > 0 ? value + belowBar : 0)
            };
        case GaugeStyle::AccessoryLinear:
            // The texts at its ends are taller, and take no room, as in SwiftUI.
            return {width, bar};
        default:
            return {
                width,
                std::max(
                    ends,
                    bar + (title > 0 ? title + smallSpacing : 0) + (value > 0 ? value + smallSpacing : 0)
                )
            };
    }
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
    const auto place = [&](const std::shared_ptr<View> &view, lightmorph::Rect frame) {
        if (reversed) {
            frame.origin.x = size.width - frame.origin.x - frame.size.width;
        }
        view->setFrame(frame);
    };
    const bool ended = !texts_[Minimum].empty() || !texts_[Maximum].empty();
    track_->setTransform({});
    bar_->setHidden(style_ != GaugeStyle::AccessoryLinearCapacity);
    track_->setHidden(!bar_->isHidden());
    if (isCircular()) {
        const double side = std::min(size.width, size.height);
        const double left = (size.width - side) / 2;
        const double top = (size.height - side) / 2;
        const double scale = side / diameter;
        track_->setFrame({left, top, side, side});
        const bool open = style_ == GaugeStyle::AccessoryCircular;
        const double inner = std::max(0.0, side - (ringWidth * scale + 5) * 2);
        const double value = labels_[Value]->sizeThatFits({}).height;
        const double lift = open ? 2.0 / 3 : 0;
        place(labels_[Value], {left + (side - inner) / 2, top + (side - value) / 2 - lift, inner, value});
        labels_[Title]->setHidden(!open || ended || texts_[Title].empty());
        labels_[Minimum]->setHidden(!open || texts_[Minimum].empty());
        labels_[Maximum]->setHidden(!open || texts_[Maximum].empty());
        // The texts below lie in the ring's opening.
        const double below = top + endsTop * scale;
        const double room = side * 0.56;
        place(labels_[Title], {left + (side - room) / 2, below, room, textHeight(Title)});
        std::array<double, 2> widths{};
        for (size_t end = 0; end < 2; ++end) {
            widths[end] = texts_[Minimum + end].empty() ? 0 : labels_[Minimum + end]->sizeThatFits({}).width;
        }
        const double spacing = widths[0] > 0 && widths[1] > 0 ? textSpacing : 0;
        const double fitting = std::min(1.0, room / std::max(1.0, widths[0] + widths[1] + spacing));
        double x = left + (side - fitting * (widths[0] + widths[1] + spacing)) / 2;
        for (size_t end = 0; end < 2; ++end) {
            place(labels_[Minimum + end], {x, below, fitting * widths[end], textHeight(Minimum + end)});
            x += fitting * (widths[end] + spacing);
        }
    } else {
        const double bar = barHeight(style_);
        const bool small = style_ == GaugeStyle::AccessoryLinearCapacity;
        const double title = textHeight(Title);
        const double value = textHeight(Value);
        const double ends = std::max(textHeight(Minimum), textHeight(Maximum));
        const double height = sizeThatFits(size).height;
        std::array<double, 2> room{};
        for (size_t end = 0; end < 2; ++end) {
            if (!texts_[Minimum + end].empty()) {
                room[end] = labels_[Minimum + end]->sizeThatFits({}).width + textSpacing;
            }
        }
        const double inner = std::max(0.0, size.width - room[0] - room[1]);
        // The bar's middle, which is that of the texts at its ends but where they are beside all of it.
        double middle = height / 2;
        if (style_ == GaugeStyle::LinearCapacity) {
            middle = (title > 0 ? title + aboveBar : 0) + std::max(bar, ends) / 2;
            place(labels_[Title], {0, 0, size.width, title});
            place(labels_[Value], {0, height - value, size.width, value});
        } else if (small) {
            const double all =
                bar + (title > 0 ? title + smallSpacing : 0) + (value > 0 ? value + smallSpacing : 0);
            const double top = (height - all) / 2;
            middle = top + (title > 0 ? title + smallSpacing : 0) + bar / 2;
            place(labels_[Title], {room[0], top, inner, title});
            place(labels_[Value], {room[0], middle + bar / 2 + smallSpacing, inner, value});
        } else {
            labels_[Title]->setHidden(true);
            labels_[Value]->setHidden(true);
        }
        const double beside = small ? height / 2 : middle;
        for (size_t end = 0; end < 2; ++end) {
            const double line = textHeight(Minimum + end);
            const double width = std::max(0.0, room[end] - textSpacing);
            place(
                labels_[Minimum + end], {end == 0 ? 0 : size.width - width, beside - line / 2, width, line}
            );
        }
        place(small ? bar_ : std::static_pointer_cast<View>(track_), {room[0], middle - bar / 2, inner, bar});
        if (small) {
            // shortcut: its bar has one color, use the track for more when SwiftUI's are known.
            bar_->setProgressTintColor(
                colors_.empty() ? std::nullopt : std::optional<Color>(colors_.front())
            );
            return;
        }
        if (reversed) {
            track_->setTransform(lightmorph::Transform3D::scale(-1, 1));
        }
    }
    std::vector<lightmorph::Color> colors;
    for (const auto &color : colors_) {
        colors.push_back(color.components(traitCollection()));
    }
    if (colors.empty()) {
        const bool tinted = style_ == GaugeStyle::LinearCapacity;
        colors.push_back((tinted ? tintColor() : Color::label()).components(traitCollection()));
    }
    track_->show(
        style_,
        std::clamp(shown_.value(), 0.0, 1.0),
        style_ != GaugeStyle::AccessoryCircular ? 1
        : ended                                 ? endedTurn
                                                : openTurn,
        std::move(colors),
        Color::tertiarySystemFill().components(traitCollection())
    );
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

std::optional<AccessibilityRange> Gauge::accessibilityRange() const {
    return AccessibilityRange{value_, minimum_, maximum_, 0};
}

std::string Gauge::defaultAccessibilityValue() const {
    return currentValueText().empty() ? detail::percentage(value_, minimum_, maximum_) : currentValueText();
}
} // namespace morphglass
