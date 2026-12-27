//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Animation/SpringState.h"
#include "Morphglass/Colors/Color.h"
#include "Morphglass/Views/View/View.h"
#include <array>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace morphglass {
class Label;
class ProgressView;

enum class GaugeStyle {
    // A bar that fills up to the value, with the title above and the value below.
    LinearCapacity,
    // A bar with a marker at the value.
    AccessoryLinear,
    // A smaller bar that fills up to the value.
    AccessoryLinearCapacity,
    // An open ring with a marker at the value, and the value inside.
    AccessoryCircular,
    // A closed ring that fills up to the value.
    AccessoryCircularCapacity
};

// Shows a value within a range.
class Gauge : public View {
    public:
    Gauge();

    ~Gauge() override;

    GaugeStyle gaugeStyle() const {
        return style_;
    }

    void setGaugeStyle(GaugeStyle style);

    double value() const {
        return value_;
    }

    std::optional<AccessibilityRange> accessibilityRange() const override;

    // Kept within the range.
    void setValue(double value, bool animated = false);

    double minimumValue() const {
        return minimum_;
    }

    double maximumValue() const {
        return maximum_;
    }

    void setRange(double minimum, double maximum);

    // What the gauge measures.
    const std::string &title() const {
        return texts_[0];
    }

    void setTitle(std::string title);

    // The texts of the value and of the range's ends. The gauge does not write them by itself.
    const std::string &currentValueText() const {
        return texts_[1];
    }

    void setCurrentValueText(std::string text);

    const std::string &minimumValueText() const {
        return texts_[2];
    }

    void setMinimumValueText(std::string text);

    const std::string &maximumValueText() const {
        return texts_[3];
    }

    void setMaximumValueText(std::string text);

    // The colors along the gauge, from its start to its end. Empty for the tint color.
    const std::vector<Color> &tintColors() const {
        return colors_;
    }

    void setTintColors(std::vector<Color> colors);

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override;

    protected:
    bool isAccessibilityElementByDefault() const override {
        return true;
    }

    std::string defaultAccessibilityLabel() const override {
        return title();
    }

    std::string defaultAccessibilityValue() const override;

    void layoutSubviews() override;

    bool advanceAnimations(double timestamp) override;

    void tintColorDidChange() override;

    void traitCollectionDidChange(const TraitCollection &previous) override;

    private:
    class Track;

    bool isCircular() const {
        return style_ == GaugeStyle::AccessoryCircular || style_ == GaugeStyle::AccessoryCircularCapacity;
    }

    void setText(size_t index, std::string text);

    void install();

    void updateFonts();

    double fraction() const;

    // Nothing for an empty text.
    double textHeight(size_t index) const;

    GaugeStyle style_ = GaugeStyle::LinearCapacity;
    double value_ = 0;
    double minimum_ = 0;
    double maximum_ = 1;
    // The title, the value and the range's ends.
    std::array<std::string, 4> texts_;
    std::array<std::shared_ptr<Label>, 4> labels_;
    std::vector<Color> colors_;
    std::shared_ptr<Track> track_;
    // The bar of AccessoryLinearCapacity.
    std::shared_ptr<ProgressView> bar_;
    SpringState shown_{0, Spring::fromResponse(0.55, 1)};
    std::optional<double> timestamp_;
};
} // namespace morphglass
