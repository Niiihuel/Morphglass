//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Views/ColorWell/ColorWell.h"
#include "Source/Controllers/ColorPickerViewController/Internal/ColorViews.h"
#include "Morphglass/Controllers/ColorPickerViewController/ColorPickerViewController.h"
#include "Morphglass/Controllers/Presentation/PopoverPresentationController.h"
#include <algorithm>
#include <array>
#include <cstdint>

namespace morphglass {
namespace {
using detail::colorPicker::CheckerboardView;
using detail::colorPicker::GradientView;

constexpr double side = 28;
// The rainbow's width, and the room between it and the color.
constexpr double ringWidth = 3;
constexpr double ringGap = 2;

// iOS's hues at the rim, clockwise from the top, and the white they come from.
constexpr std::array<std::array<uint8_t, 3>, 12> hues{{
    {227, 227, 56},
    {232, 185, 58},
    {232, 131, 54},
    {232, 54, 53},
    {200, 56, 155},
    {154, 58, 217},
    {96, 55, 231},
    {71, 152, 231},
    {54, 205, 197},
    {56, 232, 131},
    {107, 231, 74},
    {159, 228, 54},
}};
constexpr std::array<uint8_t, 3> white{231, 230, 230};

lightmorph::Color color(const std::array<uint8_t, 3> &value, float alpha = 1) {
    return {value[0] / 255.0F, value[1] / 255.0F, value[2] / 255.0F, alpha};
}

// The hues around a circle, with a hole for the color when there is one.
class HueRing final : public View {
    public:
    void install() {
        setUserInteractionEnabled(false);
        hues_ = std::make_shared<GradientView>();
        std::vector<lightmorph::Color> colors;
        for (size_t step = 0; step <= hues.size(); ++step) {
            colors.push_back(color(hues[step % hues.size()]));
        }
        const auto &gradient = hues_->gradient();
        gradient->setType(lightmorph::GradientType::Conic);
        gradient->setColors(std::move(colors));
        gradient->setStartPoint({0.5, 0.5});
        gradient->setEndPoint({0.5, 0});
        hole_ = std::make_shared<lightmorph::ShapeLayer>();
        auto fade = std::make_shared<GradientView>();
        fade->gradient()->setType(lightmorph::GradientType::Radial);
        fade->gradient()->setColors({color(white), color(white, 0)});
        fade->gradient()->setStartPoint({0.5, 0.5});
        fade->gradient()->setEndPoint({1, 1});
        fade_ = std::move(fade);
        hues_->addSubview(fade_);
        hole_->setStrokeColor({0, 0, 0, 1});
        hole_->setStroke(lightmorph::path::StrokeStyle{.width = ringWidth});
        hues_->layer()->setMask(hole_);
        addSubview(hues_);
        setHollow(false);
    }

    void setHollow(bool hollow) {
        hole_->setFillColor({0, 0, 0, hollow ? 0.0F : 1.0F});
    }

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        const auto size = bounds().size;
        hues_->setFrame({0, 0, size.width, size.height});
        fade_->setFrame({0, 0, size.width, size.height});
        hole_->setBounds({0, 0, size.width, size.height});
        hole_->setPosition({size.width / 2, size.height / 2});
        hole_->setPath(
            lightmorph::Path::ellipse(
                {ringWidth / 2, ringWidth / 2, size.width - ringWidth, size.height - ringWidth}
            )
                .data()
        );
    }

    private:
    std::shared_ptr<GradientView> hues_;
    std::shared_ptr<View> fade_;
    std::shared_ptr<lightmorph::ShapeLayer> hole_;
};

class WellSwatch final : public View {
    public:
    void install() {
        setUserInteractionEnabled(false);
        setClipsToBounds(true);
        board_ = std::make_shared<CheckerboardView>();
        addSubview(board_);
        fill_ = std::make_shared<View>();
        addSubview(fill_);
    }

    void setColor(const std::optional<Color> &color) {
        setHidden(!color);
        if (color) {
            fill_->setBackgroundColor(*color);
        }
    }

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        const auto size = bounds().size;
        layer()->setCornerRadius(size.width / 2);
        board_->setFrame({0, 0, size.width, size.height});
        fill_->setFrame({0, 0, size.width, size.height});
    }

    private:
    std::shared_ptr<View> board_;
    std::shared_ptr<View> fill_;
};
} // namespace

class ColorWell::Receiver final : public ColorPickerViewControllerDelegate {
    public:
    explicit Receiver(ColorWell &well) : well_(well) {}

    void
    colorPickerViewControllerDidSelectColor(ColorPickerViewController &, const Color &color, bool) override {
        const auto lifetime = well_.shared_from_this();
        well_.setSelectedColor(color);
        well_.sendActionsForEvents(ControlEvent::ValueChanged, nullptr);
    }

    private:
    // The well owns this and the picker holds it weakly.
    ColorWell &well_;
};

ColorWell::ColorWell() : receiver_(std::make_shared<Receiver>(*this)) {}

ColorWell::~ColorWell() = default;

void ColorWell::install() {
    if (ring_) {
        return;
    }
    auto ring = std::make_shared<HueRing>();
    ring->install();
    ring->setHollow(color_.has_value());
    ring_ = std::move(ring);
    addSubview(ring_);
    auto swatch = std::make_shared<WellSwatch>();
    swatch->install();
    swatch->setColor(color_);
    swatch_ = std::move(swatch);
    addSubview(swatch_);
}

void ColorWell::setSelectedColor(std::optional<Color> color) {
    color_ = std::move(color);
    if (swatch_) {
        static_cast<HueRing &>(*ring_).setHollow(color_.has_value());
        static_cast<WellSwatch &>(*swatch_).setColor(color_);
    }
}

lightmorph::Size ColorWell::sizeThatFits(lightmorph::Size) const {
    return {side, side};
}

void ColorWell::layoutSubviews() {
    Control::layoutSubviews();
    install();
    const auto size = bounds().size;
    const double diameter = std::min(size.width, size.height);
    const double left = (size.width - diameter) / 2;
    const double top = (size.height - diameter) / 2;
    ring_->setFrame({left, top, diameter, diameter});
    const double inset = ringWidth + ringGap;
    const double inner = std::max(0.0, diameter - inset * 2);
    swatch_->setFrame({left + inset, top + inset, inner, inner});
}

void ColorWell::stateDidChange() {
    Control::stateDidChange();
    setAlpha(!isEnabled() ? 0.35 : isHighlighted() ? 0.6 : 1);
}

void ColorWell::endTracking(const std::shared_ptr<Touch> &touch, const Event &event) {
    const bool inside = isTouchInside();
    Control::endTracking(touch, event);
    if (inside) {
        performPress();
    }
}

void ColorWell::openPicker() {
    std::shared_ptr<ViewController> presenter;
    for (std::shared_ptr<Responder> next = shared_from_this(); next && !presenter;
         next = next->nextResponder()) {
        presenter = std::dynamic_pointer_cast<ViewController>(next);
    }
    while (presenter && presenter->presentedViewController()) {
        presenter = presenter->presentedViewController();
    }
    if (!presenter || presenter->isTransitioning()) {
        return;
    }
    auto picker = std::make_shared<ColorPickerViewController>();
    picker->setTitle(title_);
    picker->setSupportsAlpha(supportsAlpha_);
    if (color_) {
        picker->setSelectedColor(*color_);
    }
    picker->setDelegate(receiver_);
    picker->setModalPresentationStyle(PresentationStyle::Popover);
    picker->popoverPresentationController()->setSourceView(
        std::static_pointer_cast<View>(shared_from_this())
    );
    picker_ = picker;
    presenter->present(picker);
}
} // namespace morphglass
