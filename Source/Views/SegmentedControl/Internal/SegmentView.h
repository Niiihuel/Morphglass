//
//  Created by ktiays on 2026/9/27.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Morphglass/Views/SegmentedControl/SegmentedControl.h"
#include "Source/Colors/Internal/ControlColors.h"
#include "Source/Views/SegmentedControl/Internal/ContentView.h"
#include <optional>

namespace morphglass {
class LiquidLensView;
} // namespace morphglass

namespace morphglass::detail::segmentedControl {
class SegmentLabel;

// A scalar animated with the default cubic timing curve from its current displayed value, starting at
// the given timestamp (or on the first display update when none is supplied).
struct TimedValue {
    double value = 0;
    double from = 0;
    double target = 0;
    double duration = 0;
    std::optional<double> start;

    // Animates over `duration`, or assigns immediately when duration is non-positive. An unchanged
    // target leaves any active animation untouched.
    void setTarget(double next, double duration, std::optional<double> startTime = std::nullopt);

    // Returns whether the value is still animating.
    bool advance(double timestamp);
};

// Represents one segment's info view (title label or image view), provisional highlight, and the
// per-segment selection indicator used by momentary controls and hovered selected segments.
class SegmentView final : public View {
    public:
    SegmentView(Segment segment, TitleStyle titleStyle);

    ~SegmentView() override;

    // Creates and adds the info view. Views add subviews once shared, so this follows construction.
    void setObjectValue();

    // The first text color and content update.
    void finishInitialSegmentSetup();

    const Segment &segment() const {
        return segment_;
    }

    bool isSelected() const {
        return selected_;
    }

    bool isHighlighted() const {
        return highlighted_;
    }

    bool isHovered() const {
        return hovered_;
    }

    bool isAnimatingSelectionIndicator() const {
        return animatingSelectionIndicator_;
    }

    // The content update waits for the next layout or a forced info display; the image tint follows at
    // once.
    void setSelected(bool selected);

    void setHighlighted(bool highlighted);

    void setOnPlate(bool onPlate);

    void setSelectionIndicatorDragged(bool dragged);

    void setHovered(bool hovered);

    void setAnimatingSelectionIndicator(bool animating);

    void setMomentary(bool momentary);

    // Whether the owning control is enabled; the segment's own flag comes from its Segment.
    void setControlEnabled(bool enabled);

    // What is behind it while it is on and the control's own lens is not there. Without a radius it is a
    // capsule, and without a color that of glass.
    void setIndicator(std::optional<Color> color, std::optional<double> radius);

    // The content update and the info view's display now, inside the caller's animation, so the title's
    // new image crossfades with the old one and its frame moves with it.
    void forceInfoDisplay();

    // The segment's content view (label or image container).
    std::shared_ptr<View> infoView() const {
        return info_;
    }

    // The per-segment selection indicator, when shown.
    std::shared_ptr<LiquidLensView> selectionIndicatorView() const {
        return selectionIndicatorView_;
    }

    protected:
    void layoutSubviews() override;

    void traitCollectionDidChange(const TraitCollection &previous) override;

    bool advanceAnimations(double timestamp) override;

    private:
    void setNeedsBackgroundAndContentViewUpdate();

    void updateBackgroundAndContentViewsIfNeeded();

    void updateBackgroundAndContentViews();

    void updateTextColors();

    void updateMasking();

    void updateHighlight();

    void updateSelectionIndicator();

    void insertSelectionView();

    void updateSelectionToTransform(bool hideSelection);

    // The info view at its fitting size, centered.
    void positionInfo();

    Color foregroundColor() const;

    void updateSelectionIndicatorGeometry();

    Segment segment_;
    TitleStyle titleStyle_ = TitleStyle::Plain;
    bool onPlate_ = false;
    std::shared_ptr<View> info_;
    std::shared_ptr<SegmentLabel> title_;
    std::shared_ptr<LiquidLensView> selectionIndicatorView_;
    std::optional<Color> indicatorColor_ = controlForegroundColor();
    std::optional<double> indicatorRadius_;
    lightmorph::Size contentSize_;
    TimedValue selectionScale_{1, 1, 1};
    TimedValue selectionOpacity_{1, 1, 1};
    bool selected_ = false;
    bool highlighted_ = false;
    bool selectionIndicatorDragged_ = false;
    // Hovered by the pointer interaction.
    bool hovered_ = false;
    // The control's selection indicator is animating onto this segment.
    bool animatingSelectionIndicator_ = false;
    bool momentary_ = false;
    bool controlEnabled_ = true;
    bool mediumFont_ = false;
    // A background and content update is pending.
    bool needsBackgroundAndContentViewUpdate_ = false;
};
} // namespace morphglass::detail::segmentedControl
