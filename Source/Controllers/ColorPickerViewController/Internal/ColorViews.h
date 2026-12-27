//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Scene/Color.h"
#include "Scene/GradientLayer.h"
#include "Scene/ShapeLayer.h"
#include "Morphglass/Views/Control/Control.h"
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace morphglass {
class Button;
class Label;
class TextField;
} // namespace morphglass

namespace morphglass::detail::colorPicker {
// Hue, saturation and lightness, from 0 to 1.
struct HSL {
    double hue = 0;
    double saturation = 0;
    double lightness = 0;
};

HSL hslOf(const lightmorph::Color &color);

lightmorph::Color colorOf(const HSL &value, float alpha = 1);

// "FF9500".
std::string hexOf(const lightmorph::Color &color);

std::optional<lightmorph::Color> colorFromHex(std::string text);

// Fills its bounds with a gradient.
class GradientView final : public View {
    public:
    GradientView();

    const std::shared_ptr<lightmorph::GradientLayer> &gradient() const {
        return gradient_;
    }

    protected:
    void layoutSubviews() override;

    private:
    std::shared_ptr<lightmorph::GradientLayer> gradient_;
};

// The squares that show through a translucent color.
class CheckerboardView final : public View {
    public:
    CheckerboardView();

    protected:
    void layoutSubviews() override;

    private:
    std::shared_ptr<lightmorph::ShapeLayer> squares_;
};

// Something a touch slides over to choose. It sends ValueChanged, once more when the touch ends, and keeps
// the touch from scrolling what it is in.
class SlidingControl : public Control {
    public:
    // Whether the touch is still choosing.
    bool isContinuous() const {
        return continuous_;
    }

    bool gestureRecognizerShouldBegin(const GestureRecognizer &gestureRecognizer) override;

    protected:
    // The touch is at a point, maybe out of the bounds.
    virtual void choose(lightmorph::Point point) = 0;

    bool beginTracking(const std::shared_ptr<Touch> &touch, const Event &event) override;

    bool continueTracking(const std::shared_ptr<Touch> &touch, const Event &event) override;

    void endTracking(const std::shared_ptr<Touch> &touch, const Event &event) override;

    void cancelTracking(const Event *event) override;

    private:
    void follow(const std::shared_ptr<Touch> &touch, bool continuous);

    bool continuous_ = false;
};

class ColorArea : public SlidingControl {
    public:
    // The color shown, or chosen when it sends ValueChanged.
    virtual void setColor(const lightmorph::Color &color) = 0;

    const lightmorph::Color &color() const {
        return color_;
    }

    protected:
    // The sliders choose the same colors, one number after the other.
    bool isAccessibilityElementByDefault() const override {
        return false;
    }

    // The color under a point, within the bounds.
    virtual lightmorph::Color colorAt(lightmorph::Point point) const = 0;

    void choose(lightmorph::Point point) override;

    lightmorph::Color color_;
};

std::shared_ptr<ColorArea> makeColorGrid();

std::shared_ptr<ColorArea> makeColorSpectrum();

// A track that shows the colors a value gives, and a field with the value.
class ColorSlider final : public SlidingControl {
    public:
    // `scale` is the value of the end of the track in the field, such as 255.
    static std::shared_ptr<ColorSlider> create(double scale, std::string suffix, bool checkerboard);

    double value() const {
        return value_;
    }

    void setValue(double value);

    void setColors(std::vector<lightmorph::Color> colors);

    std::optional<AccessibilityRange> accessibilityRange() const override {
        return AccessibilityRange{value_ * scale_, 0, scale_, 1};
    }

    void adjustAccessibilityValue(double value) override {
        changeValue(value);
    }

    protected:
    AccessibilityTraits accessibilityRole() const override {
        return AccessibilityTraits::Adjustable;
    }

    std::string defaultAccessibilityValue() const override;

    void layoutSubviews() override;

    void choose(lightmorph::Point point) override;

    private:
    void commitField();

    // As the user does, in the field's scale.
    void changeValue(double value);

    double scale_ = 1;
    std::string suffix_;
    double value_ = 0;
    std::shared_ptr<View> track_;
    std::shared_ptr<GradientView> gradient_;
    std::shared_ptr<View> thumb_;
    std::shared_ptr<TextField> field_;
};

// Red, green and blue, and the hexadecimal value.
class SlidersView final : public Control {
    public:
    static std::shared_ptr<SlidersView> create();

    const lightmorph::Color &color() const {
        return color_;
    }

    void setColor(const lightmorph::Color &color);

    // Whether a touch is still on one of its tracks.
    bool isContinuous() const {
        return continuous_;
    }

    protected:
    // Its parts are.
    bool isAccessibilityElementByDefault() const override {
        return false;
    }

    void layoutSubviews() override;

    private:
    lightmorph::Color color_;
    bool continuous_ = false;
    std::vector<std::shared_ptr<Label>> titles_;
    std::vector<std::shared_ptr<ColorSlider>> sliders_;
    std::shared_ptr<Label> hexTitle_;
    std::shared_ptr<TextField> hex_;
};

// The chosen color beside the ones that were kept, and a button that keeps it.
class SwatchView final : public Control {
    public:
    static std::shared_ptr<SwatchView> create();

    // The color a swatch gave when it sends ValueChanged.
    const lightmorph::Color &color() const {
        return color_;
    }

    void setColor(const lightmorph::Color &color);

    size_t count() const {
        return circles_.size();
    }

    protected:
    // Its parts are.
    bool isAccessibilityElementByDefault() const override {
        return false;
    }

    void layoutSubviews() override;

    private:
    void rebuild();

    lightmorph::Color color_;
    std::shared_ptr<View> shown_;
    std::shared_ptr<View> fill_;
    std::vector<std::shared_ptr<View>> circles_;
    std::shared_ptr<Button> add_;
};
} // namespace morphglass::detail::colorPicker
