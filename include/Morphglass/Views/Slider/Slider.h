//
//  Created by ktiays on 2026/11/13.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Morphglass/Images/Image.h"
#include "Morphglass/Views/Control/Control.h"
#include "Morphglass/Views/LiquidLens/LiquidLensView.h"
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

namespace morphglass {
namespace detail {
class SliderDataModel;
class SliderGlassVisualElement;
} // namespace detail

enum class SliderStyle : uint8_t {
    Default = 0,
    Thumbless = 1,
};

// Continuous value slider backed by its glass visual element. Its actions also hear of TouchDown as it is
// held, and of TouchUpInside, TouchUpOutside or TouchCancel as it is let go, after its last ValueChanged.
class Slider : public Control {
    public:
    Slider();

    ~Slider() override;

    float value() const;

    void setValue(float value);

    void setValue(float value, bool animated);

    float minimumValue() const;

    void setMinimumValue(float minimumValue);

    float maximumValue() const;

    void setMaximumValue(float maximumValue);

    bool isContinuous() const;

    void setContinuous(bool continuous);

    SliderStyle sliderStyle() const;

    void setSliderStyle(SliderStyle style);

    // How thick the bar of a slider without a thumb is, and how many times thicker while it is held.
    void setThumblessTrack(double height, double expansion);

    // The values that have a mark under the track. It may stop only at them, and the arrows go from one to the
    // next.
    void setTicks(std::vector<float> values, bool allowsTickValuesOnly = false);

    const std::vector<float> &ticks() const;

    bool allowsTickValuesOnly() const;

    const std::optional<Color> &minimumTrackTintColor() const;

    void setMinimumTrackTintColor(std::optional<Color> color);

    const std::optional<Color> &maximumTrackTintColor() const;

    void setMaximumTrackTintColor(std::optional<Color> color);

    const std::optional<Color> &thumbTintColor() const;

    void setThumbTintColor(std::optional<Color> color);

    std::shared_ptr<const Image> minimumValueImage() const;

    void setMinimumValueImage(std::shared_ptr<const Image> image);

    std::shared_ptr<const Image> maximumValueImage() const;

    void setMaximumValueImage(std::shared_ptr<const Image> image);

    std::shared_ptr<const Image> thumbImage(ControlState state) const;

    void setThumbImage(std::shared_ptr<const Image> image, ControlState state = ControlState::Normal);

    std::shared_ptr<const Image> currentThumbImage() const;

    lightmorph::Rect minimumValueImageRectForBounds(lightmorph::Rect bounds) const;

    lightmorph::Rect maximumValueImageRectForBounds(lightmorph::Rect bounds) const;

    lightmorph::Rect trackRectForBounds(lightmorph::Rect bounds) const;

    lightmorph::Rect
    thumbRectForBounds(lightmorph::Rect bounds, lightmorph::Rect trackRect, float value) const;

    std::shared_ptr<LiquidLensView> liquidLensView() const;

    bool isTracking() const;

    bool isInteractivelyTracking() const;

    lightmorph::Size sizeThatFits(lightmorph::Size availableSize) const override;

    std::optional<AccessibilityRange> accessibilityRange() const override;

    void adjustAccessibilityValue(double value) override;

    // While it is focused the arrows change the value, by a twentieth of the range.
    bool handleKeyEvent(const KeyEvent &event) override;

    std::optional<FocusEffect> focusEffect() const override;

    void setBounds(lightmorph::Rect bounds) override;

    void setFrame(lightmorph::Rect frame) override;

    void setSemanticContentAttribute(SemanticContentAttribute attribute) override;

    std::shared_ptr<View> hitTest(lightmorph::Point point) override;

    bool gestureRecognizerShouldBegin(const GestureRecognizer &gestureRecognizer) override;

    ControlEvent controlEventsForActionTriggered() const override {
        return ControlEvent::ValueChanged;
    }

    protected:
    std::string defaultAccessibilityValue() const override;

    AccessibilityTraits accessibilityRole() const override {
        return AccessibilityTraits::Adjustable;
    }

    void layoutSubviews() override;

    void didMoveToWindow() override;

    void stateDidChange() override;

    void traitCollectionDidChange(const TraitCollection &previous) override;

    bool beginTracking(const std::shared_ptr<Touch> &touch, const Event &event) override;

    private:
    friend class detail::SliderGlassVisualElement;

    void ensureVisualElement();

    bool layoutsRightToLeft() const;

    std::shared_ptr<detail::SliderDataModel> data_;
    std::shared_ptr<detail::SliderGlassVisualElement> visualElement_;
    SliderStyle sliderStyle_ = SliderStyle::Default;
    double thumblessTrackHeight_ = 7;
    // How much taller it is while it is held.
    double thumblessExpansion_ = 2.4;
};

} // namespace morphglass
