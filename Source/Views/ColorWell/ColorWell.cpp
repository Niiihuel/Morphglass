//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "UiUi/Views/ColorWell/ColorWell.h"
#include "Source/Controllers/ColorPickerViewController/Internal/ColorViews.h"
#include "UiUi/Controllers/ColorPickerViewController/ColorPickerViewController.h"
#include "UiUi/Controllers/Presentation/PopoverPresentationController.h"
#include <algorithm>

namespace uiui {
namespace {
using detail::colorPicker::CheckerboardView;
using detail::colorPicker::colorOf;
using detail::colorPicker::GradientView;

constexpr double side = 28;
// The rainbow's width, and the room between it and the color.
constexpr double ringWidth = 3;
constexpr double ringGap = 2;

// The hues around a circle, with a hole for the color.
class HueRing final : public View {
    public:
    void install() {
        setUserInteractionEnabled(false);
        hues_ = std::make_shared<GradientView>();
        std::vector<ipr::Color> hues;
        for (int step = 0; step <= 6; ++step) {
            hues.push_back(colorOf({step / 6.0, 1, 0.55}));
        }
        const auto &gradient = hues_->gradient();
        gradient->setType(ipr::GradientType::Conic);
        gradient->setColors(std::move(hues));
        gradient->setStartPoint({0.5, 0.5});
        gradient->setEndPoint({0.5, 0});
        hole_ = std::make_shared<ipr::ShapeLayer>();
        hole_->setFillColor({0, 0, 0, 0});
        hole_->setStrokeColor({0, 0, 0, 1});
        hole_->setStroke(ipr::path::StrokeStyle{.width = ringWidth});
        hues_->layer()->setMask(hole_);
        addSubview(hues_);
    }

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        const auto size = bounds().size;
        hues_->setFrame({0, 0, size.width, size.height});
        hole_->setBounds({0, 0, size.width, size.height});
        hole_->setPosition({size.width / 2, size.height / 2});
        hole_->setPath(
            ipr::Path::ellipse(
                {ringWidth / 2, ringWidth / 2, size.width - ringWidth, size.height - ringWidth}
            )
                .data()
        );
    }

    private:
    std::shared_ptr<GradientView> hues_;
    std::shared_ptr<ipr::ShapeLayer> hole_;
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
        static_cast<WellSwatch &>(*swatch_).setColor(color_);
    }
}

ipr::Size ColorWell::sizeThatFits(ipr::Size) const {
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
        openPicker();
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
} // namespace uiui
