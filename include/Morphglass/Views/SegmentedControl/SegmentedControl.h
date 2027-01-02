//
//  Created by ktiays on 2026/9/22.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Morphglass/Views/Control/Control.h"
#include "Morphglass/Images/Image.h"

namespace morphglass {
class LiquidLensView;
class NavigationBarContentView;
struct LiquidLensSpring;

struct Segment {
    // Shown when the segment has no image.
    std::string title;
    // Displayed image content. Zero width uses automatic sizing.
    std::shared_ptr<const Image> image;
    bool enabled = true;
    double width = 0;
};

// A Mac's has smaller titles and lines between the segments, and in a window, out of the glass of a bar, it is
// lower and has nearly square corners.
enum class SegmentedControlStyle { Automatic, Mac };

class SegmentedControl : public Control {
    public:
    SegmentedControl();

    ~SegmentedControl() override;

    // Exposes Control::setSelected, which the private per-segment overload below would otherwise hide.
    using Control::setSelected;

    void setSegments(std::vector<Segment> segments);

    std::vector<Segment> segments() const;

    size_t numberOfSegments() const;

    void insertSegment(Segment segment, size_t index);

    void removeSegment(size_t index);

    void removeAllSegments();

    void setTitle(std::string title, size_t index);

    void setImage(std::shared_ptr<const Image> image, size_t index);

    void setSegmentEnabled(bool enabled, size_t index);

    void setWidth(double width, size_t index);

    std::optional<size_t> selectedSegmentIndex() const;

    // Programmatic changes never send ValueChanged. A null index clears selection.
    void setSelectedSegmentIndex(std::optional<size_t> index, bool animated = false);

    void setPreferredStyle(SegmentedControlStyle style);

    SegmentedControlStyle preferredStyle() const;

    // Of what is behind the selected segment. By default that of a control, or what the glass has.
    void setSelectedSegmentTintColor(std::optional<Color> color);

    const std::optional<Color> &selectedSegmentTintColor() const;

    bool isMomentary() const;

    void setMomentary(bool momentary);

    bool apportionsSegmentWidthsByContent() const;

    void setApportionsSegmentWidthsByContent(bool enabled);

    // Whether the segments run right to left: the effective layout direction. Indices stay logical.
    bool isRightToLeft() const {
        return effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    }

    void setSemanticContentAttribute(SemanticContentAttribute attribute) override;

    std::optional<size_t> highlightedSegmentIndex() const;

    // Frames use control coordinates and preserve logical indices in RTL layout.
    std::vector<lightmorph::Rect> segmentFrames() const;

    std::shared_ptr<LiquidLensView> liquidLensView() const;

    lightmorph::Size sizeThatFits(lightmorph::Size availableSize) const override;

    AccessibilityContainerType accessibilityContainerType() const override {
        return AccessibilityContainerType::TabBar;
    }

    std::vector<AccessibilityElement> accessibilityElements() const override;

    // While it is focused the arrows change the value.
    bool handleKeyEvent(const KeyEvent &event) override;

    std::optional<FocusEffect> focusEffect() const override;

    void focusDidChange(bool focused) override;

    ControlEvent controlEventsForActionTriggered() const override {
        return ControlEvent::ValueChanged;
    }

    bool gestureRecognizerShouldBegin(const GestureRecognizer &gestureRecognizer) override;

    std::shared_ptr<PointerRegion> pointerInteractionRegionForRequest(
        PointerInteraction &interaction,
        const PointerRegionRequest &request,
        const std::shared_ptr<PointerRegion> &defaultRegion
    ) override;

    // The selected segment uses a lift pointer effect over its frame inset by the selection
    // indicator's inset, previewed in the control's superview (past a clipping superview and a visual
    // effect view); other segments use a highlight pointer effect over their divider-adjusted frames.
    // The shape's corner radius matches the control's (less the indicator's inset for the selected
    // segment). Non-segment regions hide the pointer.
    std::optional<PointerStyle> pointerInteractionStyleForRegion(
        PointerInteraction &interaction, const std::shared_ptr<PointerRegion> &region
    ) override;

    void pointerInteractionWillEnterRegion(
        PointerInteraction &interaction,
        const std::shared_ptr<PointerRegion> &region,
        PointerInteractionAnimator &animator
    ) override;

    void pointerInteractionWillExitRegion(
        PointerInteraction &interaction,
        const std::shared_ptr<PointerRegion> &region,
        PointerInteractionAnimator &animator
    ) override;

    protected:
    // Its parts are.
    bool isAccessibilityElementByDefault() const override {
        return false;
    }

    void layoutSubviews() override;

    void traitCollectionDidChange(const TraitCollection &previous) override;

    void didMoveToWindow() override;

    void stateDidChange() override;

    bool beginTracking(const std::shared_ptr<Touch> &touch, const Event &event) override;

    bool continueTracking(const std::shared_ptr<Touch> &touch, const Event &event) override;

    void endTracking(const std::shared_ptr<Touch> &touch, const Event &event) override;

    void cancelTracking(const Event *event) override;

    bool advanceAnimations(double timestamp) override;

    private:
    friend class SearchBar;
    friend class Toolbar;
    friend class NavigationBarContentView;

    // Its background is the glass that it is on, as in a bar, which can leave room around it by itself.
    void joinGlass(bool hasRoom = false);

    void placeDividers();

    class ValueChangedDeferral;

    void ensureSubviews();

    void updateSegments();

    void updateLensColor();

    void updateAppearance();

    void trackingBegan(lightmorph::Point point, double deliveryTime);

    void trackingMoved(lightmorph::Point point, lightmorph::Point previousPoint);

    void trackingEnded(lightmorph::Point point);

    void trackingCancelled();

    // Ends input tracking when segments, momentary mode or enablement change under it.
    void resetTracking();

    void tapSegmentAtPoint(lightmorph::Point point, bool touchDown, double deliveryTime);

    void setSelectedSegmentIndex(std::optional<size_t> index, bool notify, bool animate);

    void setSelected(bool selected, size_t index, bool forceInfoDisplay);

    void emitValueChanged();

    void sendValueChanged();

    void clearSelectedSegment();

    void highlightSegment(std::optional<size_t> index);

    void setHighlightedSegmentHighlighted(bool highlighted);

    void setHoverOnSegment(std::optional<size_t> index, bool hovered);

    void hoverOnSegment(size_t index);

    void hoverOffSegment(size_t index);

    void animationDidStop(bool finished);

    // Morphglass design: suppresses pointer platters whose source hierarchy is concurrently replayed by the
    // control's visible selection lens.
    void updatePointerPlatters();

    std::optional<size_t> segmentIndexToHighlight(bool &highlight) const;

    bool disableSlidingControl() const;

    void updateSelectionIndicator();

    void insertSelectionViewForSegment(size_t index);

    void updateSelectionToSegment(size_t index, bool highlight, bool shouldAnimate, bool sameSegment);

    std::optional<size_t> closestSegmentIndexAtPoint(lightmorph::Point point) const;

    bool pointMostlyInside(lightmorph::Point point) const;

    void setIndicatorSize(
        lightmorph::Size size, const std::optional<LiquidLensSpring> &spring, bool smoothDraggedWidth
    );

    struct Storage;
    std::unique_ptr<Storage> storage_;
};
} // namespace morphglass
