//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Images/Image.h"
#include "Morphglass/Views/Control/Control.h"
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace morphglass {
struct PickerOption {
    std::string title;
    std::shared_ptr<const Image> image = nullptr;
};

enum class PickerStyle {
    // A button with the selected option, which opens a menu with all of them.
    Menu,
    // The same, with the images of the options in a line of the menu.
    Palette,
    Segmented,
    Wheel
};

// Chooses one of a few options, and looks as its style says. It sends ValueChanged.
class Picker : public Control {
    public:
    static std::shared_ptr<Picker>
    create(std::vector<PickerOption> options, PickerStyle style = PickerStyle::Menu);

    ~Picker() override;

    const std::vector<PickerOption> &options() const {
        return options_;
    }

    void setOptions(std::vector<PickerOption> options);

    PickerStyle pickerStyle() const {
        return style_;
    }

    void setPickerStyle(PickerStyle style);

    // Empty without a selection. A wheel always has one.
    std::optional<size_t> selectedIndex() const {
        return selected_;
    }

    void setSelectedIndex(std::optional<size_t> index, bool animated = false);

    // The control of the style: a Button, a SegmentedControl or a PickerView.
    const std::shared_ptr<View> &contentView() const {
        return content_;
    }

    ControlEvent controlEventsForActionTriggered() const override {
        return ControlEvent::ValueChanged;
    }

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override;

    // Its parts are.
    bool canBecomeFocused() const override {
        return false;
    }

    protected:
    // Its parts are.
    bool isAccessibilityElementByDefault() const override {
        return false;
    }

    void layoutSubviews() override;

    void subviewIntrinsicContentSizeDidChange(View &view) override;

    private:
    class Wheel;

    void rebuild();

    void updateMenu();

    void choose(size_t index);

    std::vector<PickerOption> options_;
    PickerStyle style_ = PickerStyle::Menu;
    std::optional<size_t> selected_;
    std::shared_ptr<View> content_;
    std::shared_ptr<Wheel> wheel_;
};
} // namespace morphglass
