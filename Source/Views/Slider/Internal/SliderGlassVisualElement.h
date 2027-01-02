//
//  Created by ktiays on 2026/11/13.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Source/Views/Slider/Internal/SliderDataModel.h"
#include "Morphglass/Animation/SpringState.h"
#include "Morphglass/Feedback/ImpactFeedbackGenerator/ImpactFeedbackGenerator.h"
#include "Morphglass/Gestures/LongPressGestureRecognizer/LongPressGestureRecognizer.h"
#include "Morphglass/Gestures/PanGestureRecognizer/PanGestureRecognizer.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/LiquidLens/LiquidLensView.h"
#include <cmath>
#include <memory>
#include <optional>
#include <vector>

namespace morphglass {
class Slider;
enum class SliderStyle : uint8_t;
} // namespace morphglass

namespace morphglass::detail {

// macOS has a smaller one.
lightmorph::Size sliderThumbSize(const TraitCollection &traits);

class SliderGlassVisualElement final : public View, public GestureRecognizerDelegate {
    public:
    static std::shared_ptr<SliderGlassVisualElement> create();

    SliderGlassVisualElement();

    ~SliderGlassVisualElement() override;

    void attach(const std::shared_ptr<Slider> &slider, const std::shared_ptr<SliderDataModel> &data);

    void setValue(float value, bool animated);

    void didSetValues();

    void didUpdateSliderStyle();

    void didSetTicks();

    void didSetMinimumTrackTintColor();

    void didSetMaximumTrackTintColor();

    void didSetThumbTintColor();

    void didSetThumbImageForState(ControlState state);

    void didSetMinimumValueImage();

    void didSetMaximumValueImage();

    void setEnabled(bool enabled);

    bool isEnabled() const {
        return enabled_;
    }

    bool isInteractivelyChanging() const {
        return isInteractivelyChanging_;
    }

    bool isAnimatingValue() const {
        return !valueSpring_.isSettled(SpringTolerance::fine());
    }

    double presentationNormalizedValue() const {
        return valueSpring_.value();
    }

    double presentationPressScale() const {
        return pressScaleSpring_.value();
    }

    std::shared_ptr<const Image> currentThumbImage() const;

    std::shared_ptr<View> clipView() const {
        return clipView_;
    }

    std::shared_ptr<View> trackView() const {
        return trackView_;
    }

    std::shared_ptr<View> barView() const {
        return barView_;
    }

    std::shared_ptr<ImageView> minimumView() const {
        return minimumView_;
    }

    std::shared_ptr<ImageView> maximumView() const {
        return maximumView_;
    }

    std::shared_ptr<LiquidLensView> lensView() const {
        return lensView_;
    }

    std::shared_ptr<ImageView> thumbImageView() const {
        return thumbImageView_;
    }

    std::shared_ptr<LongPressGestureRecognizer> expansionGesture() const {
        return expansionGesture_;
    }

    std::shared_ptr<PanGestureRecognizer> panGesture() const {
        return pan_;
    }

    std::shared_ptr<ImpactFeedbackGenerator> impactFeedbackGenerator() const {
        return feedbackGenerator_;
    }

    bool gestureRecognizerShouldBegin(const GestureRecognizer &gestureRecognizer) override;

    bool shouldReceiveTouch(const GestureRecognizer &gestureRecognizer, const Touch &touch) override;

    bool shouldReceiveEvent(const GestureRecognizer &gestureRecognizer, const Event &event) override;

    bool
    shouldRecognizeSimultaneously(const GestureRecognizer &first, const GestureRecognizer &second) override;

    protected:
    void layoutSubviews() override;

    void didMoveToWindow() override;

    void tintColorDidChange() override;

    void traitCollectionDidChange(const TraitCollection &previous) override;

    bool advanceAnimations(double timestamp) override;

    private:
    void initSubviews();

    void updateColorsAndThumbAppearance();

    void updateSubviewOrder();

    void applyPresentationState();

    void handleExpansionGesture();

    void handlePan();

    // Tells the slider's actions that a finger holds it, and once both gestures are over how it was let go.
    void beginHold();

    void endHold(const GestureRecognizer &gesture);

    bool shouldBeginAtLocation(lightmorph::Point pointInElement, const Slider &slider) const;

    void updateBoundaryFeedback(double clampedNormalizedValue, bool interactive);

    lightmorph::Size restingThumbSize() const;

    lightmorph::Size liftedThumbSize() const;

    // How far the thumb goes from one end to the other.
    double thumbTravel(double trackLength) const;

    bool layoutsRightToLeft() const;

    std::weak_ptr<Slider> slider_;
    std::shared_ptr<SliderDataModel> data_;
    std::shared_ptr<View> clipView_;
    std::shared_ptr<View> trackView_;
    std::shared_ptr<View> barView_;
    std::vector<std::shared_ptr<View>> tickViews_;
    std::shared_ptr<ImageView> minimumView_;
    std::shared_ptr<ImageView> maximumView_;
    std::shared_ptr<LiquidLensView> lensView_;
    std::shared_ptr<ImageView> thumbImageView_;
    std::shared_ptr<LongPressGestureRecognizer> expansionGesture_;
    std::shared_ptr<PanGestureRecognizer> pan_;
    std::shared_ptr<ImpactFeedbackGenerator> feedbackGenerator_;

    SpringState valueSpring_{0.0, Spring::fromResponse(0.4, 0.8)};
    SpringState pressScaleSpring_{1.0, Spring::fromResponse(0.4, 0.8)};
    std::optional<double> animationTimestamp_;

    double panTarget_ = 0.0;
    double previousPanTranslation_ = 0.0;
    PointerKind lastTouchKind_ = PointerKind::Touch;
    int currentFeedbackRegion_ = 0;
    bool enabled_ = true;
    bool isInteractivelyChanging_ = false;
    bool panActive_ = false;
    bool held_ = false;
    bool hasPendingNonContinuousEvent_ = false;
};

} // namespace morphglass::detail
