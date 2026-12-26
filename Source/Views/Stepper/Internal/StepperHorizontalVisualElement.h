//
//  Created by ktiays on 2026/11/13.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Morphglass/Events/Timer/Timer.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include <map>
#include <memory>
#include <utility>

namespace morphglass {
class Stepper;
} // namespace morphglass

namespace morphglass::detail {

// Shifts the segment content rect toward the outer rounded cap and centers the glyph rounded to the
// display scale.
class StepperButton final : public Button {
    public:
    StepperButton();

    bool isLeft() const {
        return left_;
    }

    void setLeft(bool left);

    lightmorph::Rect imageRectForContentRect(lightmorph::Rect contentRect) const override;

    private:
    bool left_ = false;
};

// Horizontal stepper visual element: owns the capsule and its highlight, segment backgrounds, center
// divider, plus/minus glyph buttons, touch tracking, and three-tier autorepeat timer.
class StepperHorizontalVisualElement final : public View {
    public:
    static std::shared_ptr<StepperHorizontalVisualElement> create();

    StepperHorizontalVisualElement();

    ~StepperHorizontalVisualElement() override;

    static constexpr lightmorph::Size initialSize() {
        return {94.0, 32.0};
    }

    void setStepperControl(const std::shared_ptr<Stepper> &stepper) {
        stepperControl_ = stepper;
    }

    double value() const {
        return value_;
    }

    void setValue(double value);

    double minimumValue() const {
        return minimumValue_;
    }

    void setMinimumValue(double minimumValue);

    double maximumValue() const {
        return maximumValue_;
    }

    void setMaximumValue(double maximumValue);

    double stepValue() const {
        return stepValue_;
    }

    void setStepValue(double stepValue);

    bool isContinuous() const {
        return continuous_;
    }

    void setContinuous(bool continuous) {
        continuous_ = continuous;
    }

    bool autorepeat() const {
        return autorepeat_;
    }

    void setAutorepeat(bool autorepeat);

    bool wraps() const {
        return wraps_;
    }

    void setWraps(bool wraps);

    void setEnabled(bool enabled);

    bool isEnabled() const {
        return enabled_;
    }

    void setBackgroundImage(std::shared_ptr<const Image> image, ControlState state);

    std::shared_ptr<const Image> backgroundImage(ControlState state) const;

    void setDividerImage(std::shared_ptr<const Image> image, ControlState leftState, ControlState rightState);

    std::shared_ptr<const Image> dividerImage(ControlState leftState, ControlState rightState) const;

    void setIncrementImage(std::shared_ptr<const Image> image, ControlState state);

    std::shared_ptr<const Image> incrementImage(ControlState state) const;

    void setDecrementImage(std::shared_ptr<const Image> image, ControlState state);

    std::shared_ptr<const Image> decrementImage(ControlState state) const;

    lightmorph::Size sizeThatFitsForControl(lightmorph::Size availableSize) const;

    bool pointMostlyInside(lightmorph::Point point, const Event *event) const;

    std::shared_ptr<View> hitTest(lightmorph::Point point) override;

    bool beginTracking(const std::shared_ptr<Touch> &touch, const Event &event);

    bool continueTracking(const std::shared_ptr<Touch> &touch, const Event &event);

    void endTracking(const std::shared_ptr<Touch> &touch, const Event &event);

    void cancelTracking(const Event *event);

    void stopTimer();

    void didMoveFromWindow(
        const std::shared_ptr<View> &fromWindow, const std::shared_ptr<View> &toWindow
    ) override;

    const std::shared_ptr<StepperButton> &minusButton() const {
        return minusButton_;
    }

    const std::shared_ptr<StepperButton> &plusButton() const {
        return plusButton_;
    }

    const std::shared_ptr<ImageView> &leftBackground() const {
        return leftBackground_;
    }

    const std::shared_ptr<ImageView> &rightBackground() const {
        return rightBackground_;
    }

    const std::shared_ptr<ImageView> &middleView() const {
        return middleView_;
    }

    const std::shared_ptr<View> &dividerPillView() const {
        return dividerPillView_;
    }

    bool hasActiveTimer() const {
        return repeatTimer_ != nullptr && repeatTimer_->isValid();
    }

    protected:
    void layoutSubviews() override;

    void traitCollectionDidChange(const TraitCollection &previous) override;

    private:
    void commonStepperInit();

    void updateButtonEnabled();

    void updateElementAlphaAndCornerRadius();

    void applyDefaultSymbolImages(StepperButton &button, const char *symbolName);

    void updateBackgroundForButtonState();

    void updateDividerImageForButtonState();

    void startTimer();

    void scheduleTimer(double delay);

    void updateCount();

    void applyStep(bool incrementing);

    double dividerWidth() const;

    double onPixel(double position) const;

    const std::shared_ptr<StepperButton> &leftOrderedButton() const;

    const std::shared_ptr<StepperButton> &rightOrderedButton() const;

    std::shared_ptr<StepperButton> buttonAtPoint(lightmorph::Point point) const;

    ControlState segmentStateForButton(const StepperButton &button) const;

    bool hasCustomBackgroundImages() const {
        return !backgroundImages_.empty();
    }

    bool hasCustomImages() const {
        return !backgroundImages_.empty() || !dividerImages_.empty() || !customIncrementImages_.empty() ||
               !customDecrementImages_.empty();
    }

    using DividerKey = std::pair<uint64_t, uint64_t>;

    std::weak_ptr<Stepper> stepperControl_;
    std::shared_ptr<ImageView> leftBackground_;
    std::shared_ptr<ImageView> rightBackground_;
    std::shared_ptr<ImageView> middleView_;
    std::shared_ptr<View> dividerPillView_;
    std::shared_ptr<View> capsule_;
    std::shared_ptr<View> highlight_;
    std::shared_ptr<StepperButton> minusButton_;
    std::shared_ptr<StepperButton> plusButton_;
    std::shared_ptr<Timer> repeatTimer_;
    double value_ = 0.0;
    double minimumValue_ = 0.0;
    double maximumValue_ = 100.0;
    double stepValue_ = 1.0;
    int repeatCount_ = 0;
    bool didStepDuringTracking_ = false;
    bool continuous_ = true;
    bool autorepeat_ = true;
    bool wraps_ = false;
    bool enabled_ = true;
    std::map<uint64_t, std::shared_ptr<const Image>> backgroundImages_;
    std::map<DividerKey, std::shared_ptr<const Image>> dividerImages_;
    std::map<uint64_t, std::shared_ptr<const Image>> customIncrementImages_;
    std::map<uint64_t, std::shared_ptr<const Image>> customDecrementImages_;
};

} // namespace morphglass::detail
