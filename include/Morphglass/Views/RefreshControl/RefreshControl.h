//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Text/AttributedString/AttributedString.h"
#include "Morphglass/Views/Control/Control.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include <array>

namespace morphglass {
class ActivityIndicatorView;
class ImpactFeedbackGenerator;
class Label;

// Refreshes a scroll view's content when a drag pulls it down past its top: give it to
// ScrollView::setRefreshControl and act on ControlEvent::ValueChanged, then call endRefreshing.
class RefreshControl : public Control, public ScrollViewDelegate {
    public:
    RefreshControl();

    ~RefreshControl() override;

    bool isRefreshing() const {
        return refreshing_;
    }

    // Shows the control as refreshing without an event. It makes room for itself above the content, but does
    // not scroll there.
    void beginRefreshing();

    void endRefreshing();

    // Colors the spinner; its own gray without one.
    void setTintColor(std::optional<Color> color);

    // Shown below the spinner.
    void setAttributedTitle(std::optional<AttributedString> title);

    const std::optional<AttributedString> &attributedTitle() const {
        return title_;
    }

    lightmorph::Size sizeThatFits(lightmorph::Size availableSize) const override;

    bool canBecomeFocused() const override {
        return false;
    }

    // MARK: ScrollViewDelegate

    void scrollViewDidScroll(ScrollView &scrollView) override;

    void scrollViewWillBeginDragging(ScrollView &scrollView) override;

    protected:
    // Its parts are.
    bool isAccessibilityElementByDefault() const override {
        return false;
    }

    void layoutSubviews() override;

    void didMoveToWindow() override;

    bool advanceAnimations(double timestamp) override;

    private:
    friend class ScrollView;

    // Called by the scroll view it is given to.
    void attach(ScrollView *scrollView);

    std::shared_ptr<ScrollView> scrollView() const;

    // How far the content is below its place without a refresh.
    double pulledDistance() const;

    double refreshDistance() const;

    void update();

    void turnSpinner(double angle, double scale);

    std::shared_ptr<ActivityIndicatorView> spinner_;
    std::shared_ptr<Label> label_;
    std::shared_ptr<ImpactFeedbackGenerator> feedback_;
    std::optional<AttributedString> title_;
    std::optional<Color> color_;
    std::weak_ptr<Responder> scrollView_;
    bool refreshing_ = false;
    // The spinner is shrinking after a refresh.
    bool leaving_ = false;
    std::optional<double> changedAt_;
    double turn_ = 0;
    double leavingTurn_ = 0;
    // The spokes as the refresh began.
    std::array<double, 8> pulled_{};
    // One drag refreshes once.
    bool armed_ = true;
};
} // namespace morphglass
