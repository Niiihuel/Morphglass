//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Colors/Color.h"
#include "Morphglass/Text/Localization/Localization.h"
#include "Morphglass/Views/Control/Control.h"
#include <memory>
#include <optional>
#include <string>

namespace morphglass {
class ColorPickerViewController;

// A circle that shows a color and opens a color picker when touched. It sends ValueChanged as the person
// chooses.
class ColorWell : public Control {
    public:
    ColorWell();

    ~ColorWell() override;

    // The title of the picker it opens.
    const std::string &title() const {
        return title_;
    }

    void setTitle(std::string title) {
        title_ = std::move(title);
    }

    // None shows an empty well.
    const std::optional<Color> &selectedColor() const {
        return color_;
    }

    void setSelectedColor(std::optional<Color> color);

    bool supportsAlpha() const {
        return supportsAlpha_;
    }

    void setSupportsAlpha(bool supports) {
        supportsAlpha_ = supports;
    }

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override;

    void performPress() override {
        openPicker();
    }

    ControlEvent controlEventsForActionTriggered() const override {
        return ControlEvent::ValueChanged;
    }

    protected:
    // Its name is that of what it colors.
    std::string defaultAccessibilityValue() const override {
        return "Color";
    }

    void layoutSubviews() override;

    void stateDidChange() override;

    void endTracking(const std::shared_ptr<Touch> &touch, const Event &event) override;

    private:
    class Receiver;

    void install();

    void openPicker();

    std::string title_ = Localization::text("Colors");
    std::optional<Color> color_;
    bool supportsAlpha_ = true;
    std::shared_ptr<View> ring_;
    std::shared_ptr<View> swatch_;
    std::shared_ptr<Receiver> receiver_;
    std::weak_ptr<ColorPickerViewController> picker_;
};
} // namespace morphglass
