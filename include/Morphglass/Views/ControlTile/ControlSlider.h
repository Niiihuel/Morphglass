//
//  ControlSlider.h
//
//  Created by niihuel on 2027/1/1.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Images/Image.h"
#include "Morphglass/Views/Control/Control.h"
#include <memory>
#include <optional>
#include <string>

namespace morphglass {
class ImageView;
class VisualEffectView;

// A tall slider on its own piece of glass that fills from below, as those of the volume and the brightness
// in the Control Center of iOS. It goes from 0 to 1, and sends ValueChanged while it is dragged, from
// wherever it is held: it does not jump to the finger. A press that does not move goes to its place. It is
// as large as `sizeThatFits` says, two places of a grid of `ControlTile`s, or as its frame.
class ControlSlider final : public Control {
    public:
    static std::shared_ptr<ControlSlider> create(std::string symbol, std::string title);

    float value() const {
        return value_;
    }

    // One that is held stays under the finger.
    void setValue(float value, bool animated = false);

    const std::string &symbol() const {
        return symbol_;
    }

    void setSymbol(std::string symbol);

    // In place of the symbol, with its own colors, as the icon of an app.
    void setImage(std::shared_ptr<const Image> image);

    // Only said to assistive technologies.
    const std::string &title() const {
        return title_;
    }

    void setTitle(std::string title) {
        title_ = std::move(title);
    }

    // Without glass it is a shade of what is behind, for a panel that is of glass already.
    bool showsGlass() const {
        return showsGlass_;
    }

    void setShowsGlass(bool shows);

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override;

    std::shared_ptr<View> hitTest(lightmorph::Point point) override;

    std::optional<AccessibilityRange> accessibilityRange() const override;

    void adjustAccessibilityValue(double value) override;

    // While it is focused the arrows change the value, by a twentieth.
    bool handleKeyEvent(const KeyEvent &event) override;

    std::optional<FocusEffect> focusEffect() const override;

    ControlEvent controlEventsForActionTriggered() const override {
        return ControlEvent::ValueChanged;
    }

    protected:
    std::string defaultAccessibilityLabel() const override {
        return title_;
    }

    std::string defaultAccessibilityValue() const override;

    AccessibilityTraits accessibilityRole() const override {
        return AccessibilityTraits::Adjustable;
    }

    void layoutSubviews() override;

    void stateDidChange() override;

    bool beginTracking(const std::shared_ptr<Touch> &touch, const Event &event) override;

    bool continueTracking(const std::shared_ptr<Touch> &touch, const Event &event) override;

    void endTracking(const std::shared_ptr<Touch> &touch, const Event &event) override;

    void cancelTracking(const Event *event) override;

    private:
    struct Hold {
        double y = 0;
        float value = 0;
        bool moves = false;
    };

    void install();

    void updateMark();

    void change(float value);

    // How far beyond an end it is pulled, which it stretches a little with.
    void stretch(double beyond);

    void letGo();

    std::string symbol_;
    std::string title_;
    std::shared_ptr<const Image> image_;
    float value_ = 0;
    bool showsGlass_ = true;
    std::optional<Hold> hold_;
    std::shared_ptr<VisualEffectView> glass_;
    // What the shape of the glass cuts.
    std::shared_ptr<View> track_;
    std::shared_ptr<View> fill_;
    std::shared_ptr<ImageView> mark_;
    // The same one over what is filled, and dark.
    std::shared_ptr<ImageView> filledMark_;
};
} // namespace morphglass
