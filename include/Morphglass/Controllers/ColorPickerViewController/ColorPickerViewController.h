//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Colors/Color.h"
#include "Morphglass/Controllers/ViewController.h"
#include <vector>

namespace morphglass {
class ColorPickerViewController;
class NavigationBar;
class ScrollView;
class SegmentedControl;

namespace detail::colorPicker {
class ColorArea;
class ColorSlider;
class SlidersView;
class SwatchView;
} // namespace detail::colorPicker

class ColorPickerViewControllerDelegate {
    public:
    virtual ~ColorPickerViewControllerDelegate() = default;

    // `continuously` while a touch is still choosing.
    virtual void colorPickerViewControllerDidSelectColor(
        ColorPickerViewController &, const Color &, [[maybe_unused]] bool continuously
    ) {}

    virtual void colorPickerViewControllerDidFinish(ColorPickerViewController &) {}
};

// Chooses a color from a grid, a spectrum, the values of its components or what the window shows, with its
// opacity and the colors kept below. Present it as a popover, which is a sheet where the width is compact, or
// as a sheet.
class ColorPickerViewController : public ViewController {
    public:
    ColorPickerViewController();

    ~ColorPickerViewController() override;

    std::shared_ptr<ColorPickerViewControllerDelegate> delegate() const {
        return delegate_.lock();
    }

    void setDelegate(const std::shared_ptr<ColorPickerViewControllerDelegate> &delegate) {
        delegate_ = delegate;
    }

    const Color &selectedColor() const {
        return color_;
    }

    void setSelectedColor(Color color);

    // Whether the opacity is offered. True by default; without it every color is opaque.
    bool supportsAlpha() const {
        return supportsAlpha_;
    }

    void setSupportsAlpha(bool supports);

    protected:
    // Presented as a popover, the sheet is as tall as the picker.
    void prepareSheet(SheetPresentationController &sheet) override;

    void viewDidLoad() override;

    void viewDidLayoutSubviews() override;

    void viewDidDisappear(bool animated) override;

    private:
    // Shows the color everywhere but in the view it came from.
    void showColor();

    void choose(Color color, bool continuously);

    // With the opacity there is.
    void chooseWithOpacity(lightmorph::Color color, bool continuously);

    void sampleColor();

    void showMode();

    Color color_ = Color::white();
    bool supportsAlpha_ = true;
    std::weak_ptr<ColorPickerViewControllerDelegate> delegate_;
    std::shared_ptr<ScrollView> scroll_;
    std::shared_ptr<NavigationBar> bar_;
    std::shared_ptr<SegmentedControl> modes_;
    std::shared_ptr<detail::colorPicker::ColorArea> grid_;
    std::shared_ptr<detail::colorPicker::ColorArea> spectrum_;
    std::shared_ptr<detail::colorPicker::SlidersView> sliders_;
    std::shared_ptr<View> opacityTitle_;
    std::shared_ptr<detail::colorPicker::ColorSlider> opacity_;
    std::shared_ptr<View> line_;
    std::shared_ptr<detail::colorPicker::SwatchView> swatches_;
};
} // namespace morphglass
