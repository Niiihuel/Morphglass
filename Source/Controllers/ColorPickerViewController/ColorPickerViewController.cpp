//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Controllers/ColorPickerViewController/ColorPickerViewController.h"
#include "Morphglass/Text/Localization/Localization.h"
#include "Source/Controllers/ColorPickerViewController/Internal/ColorViews.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Controllers/Presentation/SheetPresentationController.h"
#include "Morphglass/Images/Image.h"
#include "Morphglass/Interactions/ColorSampler/ColorSampler.h"
#include "Morphglass/Views/BarButtonItem/BarButtonItem.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/NavigationBar/NavigationBar.h"
#include "Morphglass/Views/NavigationItem/NavigationItem.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include "Morphglass/Views/SegmentedControl/SegmentedControl.h"
#include <algorithm>

namespace morphglass {
using namespace detail::colorPicker;

namespace {
constexpr double margin = 16;
constexpr double barTop = 16;
constexpr double barHeight = 54;
constexpr double headerHeight = 70;
constexpr double modesHeight = 32;
constexpr double gap = 15;
constexpr double opacityGap = 17;
constexpr double opacityHeight = 22 + 36;
constexpr double lineGap = 22;
constexpr double swatchHeight = 78;
constexpr double defaultWidth = 375;

double heightForWidth(double width, bool opacity) {
    const double area = (width - margin * 2) / 12 * 10;
    return headerHeight + modesHeight + gap + area + (opacity ? opacityGap + opacityHeight : 0) +
           lineGap * 2 + swatchHeight + margin;
}
} // namespace

ColorPickerViewController::ColorPickerViewController() {
    setTitle(Localization::text("Colors"));
    setPreferredContentSize({defaultWidth, heightForWidth(defaultWidth, true)});
}

ColorPickerViewController::~ColorPickerViewController() = default;

void ColorPickerViewController::setSupportsAlpha(bool supports) {
    if (std::exchange(supportsAlpha_, supports) == supports) {
        return;
    }
    setPreferredContentSize({defaultWidth, heightForWidth(defaultWidth, supports)});
    setSelectedColor(color_);
    if (isViewLoaded()) {
        view()->setNeedsLayout();
    }
}

void ColorPickerViewController::setSelectedColor(Color color) {
    color_ = std::move(color);
    if (isViewLoaded()) {
        showColor();
    }
}

void ColorPickerViewController::prepareSheet(SheetPresentationController &sheet) {
    using Detent = SheetPresentationController::Detent;
    // From what opens it, a sheet no taller than it needs; on its own, a whole one.
    if (modalPresentationStyle() != PresentationStyle::Popover) {
        return;
    }
    const auto weak = std::weak_ptr(std::static_pointer_cast<ColorPickerViewController>(shared_from_this()));
    sheet.setDetents({Detent::custom(
        "colors",
        [weak](const SheetPresentationController::DetentResolutionContext &) -> std::optional<double> {
            const auto self = weak.lock();
            if (!self || !self->view()) {
                return std::nullopt;
            }
            const auto window = self->view()->window();
            const double width = self->view()->bounds().size.width;
            // It ends at the safe area, which is added to a detent, or at a margin if there is none.
            return heightForWidth(
                       width > 0 || !window ? width : window->bounds().size.width, self->supportsAlpha()
                   ) -
                   std::min(margin, window ? window->safeAreaInsets().bottom : 0);
        }
    )});
}

void ColorPickerViewController::viewDidLoad() {
    ViewController::viewDidLoad();
    const auto weak = std::weak_ptr(std::static_pointer_cast<ColorPickerViewController>(shared_from_this()));
    if (modalPresentationStyle() != PresentationStyle::Popover) {
        view()->setBackgroundColor(Color::systemGroupedBackground());
    }
    scroll_ = std::make_shared<ScrollView>();
    scroll_->setContentInsetAdjustmentBehavior(ScrollViewContentInsetAdjustmentBehavior::Never);
    view()->addSubview(scroll_);

    auto item = std::make_shared<NavigationItem>();
    item->setTitle(title());
    item->setLeftBarButtonItem(BarButtonItem::systemItem(BarButtonSystemItem::Close, [weak] {
        if (const auto self = weak.lock()) {
            self->dismiss();
        }
    }));
    auto eyedropper = std::make_shared<BarButtonItem>("", [weak] {
        if (const auto self = weak.lock()) {
            self->sampleColor();
        }
    });
    eyedropper->setImage(Image::systemNamed("eyedropper"));
    item->setRightBarButtonItem(std::move(eyedropper));
    bar_ = std::make_shared<NavigationBar>();
    bar_->setItems({std::move(item)});
    scroll_->addSubview(bar_);

    modes_ = std::make_shared<SegmentedControl>();
    modes_->setSegments(
        {{Localization::text("Grid")}, {Localization::text("Spectrum")}, {Localization::text("Sliders")}}
    );
    modes_->setSelectedSegmentIndex(0);
    modes_->addAction(
        [weak](const std::shared_ptr<Control> &) {
            if (const auto self = weak.lock()) {
                self->showMode();
            }
        },
        ControlEvent::ValueChanged
    );
    scroll_->addSubview(modes_);

    grid_ = makeColorGrid();
    spectrum_ = makeColorSpectrum();
    for (const auto &shown : {grid_, spectrum_}) {
        shown->addAction(
            [weak](const std::shared_ptr<Control> &sender) {
                if (const auto self = weak.lock()) {
                    const auto &area = static_cast<const ColorArea &>(*sender);
                    self->chooseWithOpacity(area.color(), area.isContinuous());
                }
            },
            ControlEvent::ValueChanged
        );
        scroll_->addSubview(shown);
    }
    sliders_ = SlidersView::create();
    sliders_->addAction(
        [weak](const std::shared_ptr<Control> &sender) {
            if (const auto self = weak.lock()) {
                const auto &sliders = static_cast<const SlidersView &>(*sender);
                self->choose(Color(sliders.color()), sliders.isContinuous());
            }
        },
        ControlEvent::ValueChanged
    );
    scroll_->addSubview(sliders_);

    auto opacityTitle = std::make_shared<Label>();
    opacityTitle->setText(Localization::text("OPACITY"));
    opacityTitle->setFont(Font::systemFont(13, FontWeight::Semibold));
    opacityTitle->setTextColor(Color::secondaryLabel());
    opacityTitle_ = opacityTitle;
    scroll_->addSubview(opacityTitle_);
    opacity_ = ColorSlider::create(100, "%", true);
    opacity_->setAccessibilityLabel(Localization::text("Opacity"));
    opacity_->addAction(
        [weak](const std::shared_ptr<Control> &sender) {
            if (const auto self = weak.lock()) {
                const auto &slider = static_cast<const ColorSlider &>(*sender);
                auto color = self->color_.components(self->traitCollection());
                color.alpha = static_cast<float>(slider.value());
                self->choose(Color(color), slider.isContinuous());
            }
        },
        ControlEvent::ValueChanged
    );
    scroll_->addSubview(opacity_);
    line_ = std::make_shared<View>();
    line_->setBackgroundColor(Color::separator());
    scroll_->addSubview(line_);
    swatches_ = SwatchView::create();
    swatches_->addAction(
        [weak](const std::shared_ptr<Control> &sender) {
            if (const auto self = weak.lock()) {
                self->choose(Color(static_cast<const SwatchView &>(*sender).color()), false);
            }
        },
        ControlEvent::ValueChanged
    );
    scroll_->addSubview(swatches_);
    showMode();
    showColor();
}

void ColorPickerViewController::showMode() {
    const size_t mode = modes_->selectedSegmentIndex().value_or(0);
    grid_->setHidden(mode != 0);
    spectrum_->setHidden(mode != 1);
    sliders_->setHidden(mode != 2);
}

void ColorPickerViewController::showColor() {
    auto color = color_.components(traitCollection());
    if (!supportsAlpha_) {
        color.alpha = 1;
    }
    for (const auto &shown : {grid_, spectrum_}) {
        if (!shown->isTracking()) {
            shown->setColor(color);
        }
    }
    sliders_->setColor(color);
    auto clear = color;
    clear.alpha = 0;
    auto full = color;
    full.alpha = 1;
    opacity_->setValue(color.alpha);
    opacity_->setColors({clear, full});
    swatches_->setColor(color);
}

void ColorPickerViewController::choose(Color color, bool continuously) {
    setSelectedColor(std::move(color));
    if (const auto receiver = delegate_.lock()) {
        receiver->colorPickerViewControllerDidSelectColor(*this, color_, continuously);
    }
}

void ColorPickerViewController::chooseWithOpacity(lightmorph::Color color, bool continuously) {
    color.alpha = color_.components(traitCollection()).alpha;
    choose(Color(color), continuously);
}

void ColorPickerViewController::sampleColor() {
    // The whole presentation goes away, to see what is beneath, and comes back.
    const auto container = presentingViewController() ? presentationController()->containerView() : nullptr;
    const auto show = [container](bool shows) {
        if (container) {
            View::animate(0.2, [&] { container->setAlpha(shows ? 1 : 0); });
        }
    };
    show(false);
    const auto self = std::static_pointer_cast<ColorPickerViewController>(shared_from_this());
    ColorSampler::show(view()->window(), [show, weak = std::weak_ptr(self)](std::optional<Color> color) {
        show(true);
        if (const auto self = weak.lock(); self && color) {
            self->chooseWithOpacity(color->components(self->traitCollection()), false);
        }
    });
}

void ColorPickerViewController::viewDidLayoutSubviews() {
    ViewController::viewDidLayoutSubviews();
    const auto size = view()->bounds().size;
    scroll_->setFrame({0, 0, size.width, size.height});
    // A sheet can be wider than the picker needs.
    const double width = std::min(size.width, 500.0) - margin * 2;
    const double left = (size.width - width) / 2;
    bar_->setFrame({0, barTop, size.width, barHeight});
    double y = headerHeight;
    modes_->setFrame({left, y, width, modesHeight});
    y += modesHeight + gap;
    const lightmorph::Rect area{left, y, width, width / 12 * 10};
    grid_->setFrame(area);
    spectrum_->setFrame(area);
    sliders_->setFrame(area);
    y += area.size.height;
    opacityTitle_->setHidden(!supportsAlpha_);
    opacity_->setHidden(!supportsAlpha_);
    if (supportsAlpha_) {
        y += opacityGap;
        opacityTitle_->setFrame({left, y, width, 18});
        opacity_->setFrame({left, y + 22, width, 36});
        y += opacityHeight;
    }
    y += lineGap;
    line_->setFrame({left, y, width, 1 / std::max(1.0, traitCollection().displayScale)});
    y += lineGap;
    swatches_->setFrame({left, y, width, swatchHeight});
    scroll_->setContentSize({size.width, y + swatchHeight + margin});
}

void ColorPickerViewController::viewDidDisappear(bool animated) {
    ViewController::viewDidDisappear(animated);
    if (const auto receiver = delegate_.lock(); receiver && isBeingDismissed()) {
        receiver->colorPickerViewControllerDidFinish(*this);
    }
}
} // namespace morphglass
