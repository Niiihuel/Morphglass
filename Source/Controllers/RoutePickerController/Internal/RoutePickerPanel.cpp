//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Controllers/RoutePickerController/Internal/RoutePickerPanel.h"
#include "Morphglass/Controllers/RoutePickerController/RoutePickerController.h"
#include "Morphglass/Gestures/HoverGestureRecognizer/HoverGestureRecognizer.h"
#include "Morphglass/Text/Localization/Localization.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include "Morphglass/Views/Slider/Slider.h"
#include <algorithm>
#include <cmath>
#include <string>

namespace morphglass::detail::routePicker {
namespace {
constexpr double panelWidth = 280;
constexpr double rowMargin = 8;
constexpr double rowHeight = 40;
constexpr double rowRadius = 10;
constexpr double iconCenterX = 22;
constexpr lightmorph::Size iconSize{23, 20.7};
constexpr double textX = 46;
constexpr double checkmarkWidth = 30;
constexpr double trailing = 6;
constexpr double batteryWidth = 40;
constexpr double textSize = 15;
constexpr double batterySize = 13;
constexpr double symbolSize = 14;
// The volume, and the line between it and the outputs.
constexpr double volumeMargin = 16;
constexpr double volumeY = 9;
constexpr double volumeHeight = 34;
constexpr double lineY = 52;
constexpr double lineHeight = 0.5;
constexpr double listY = 58;

std::shared_ptr<const Image> symbol(const char *name) {
    return Image::systemNamed(name, ImageSymbolConfiguration::withPointSize(symbolSize));
}
} // namespace

// An output: its icon, its name and its battery, with a mark on the one in use.
class RoutePickerPanel::Row final : public Control {
    public:
    void install() {
        layer()->setCornerRadius(rowRadius);
        layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
        icon_->setContentGravity(lightmorph::ContentGravity::ResizeAspect);
        checkmark_->setImage(symbol("checkmark"));
        checkmark_->setContentGravity(lightmorph::ContentGravity::Center);
        name_->setFont(Font::systemFont(textSize));
        battery_->setFont(Font::systemFont(batterySize));
        battery_->setTextColor(Color::secondaryLabel());
        battery_->setTextAlignment(TextAlignment::Right);
        for (const auto &image : {icon_, checkmark_}) {
            image->setTintColor(Color::label());
        }
        const std::vector<std::shared_ptr<View>> views{icon_, name_, battery_, checkmark_};
        for (const auto &view : views) {
            view->setUserInteractionEnabled(false);
            addSubview(view);
        }
        const auto hover = std::make_shared<HoverGestureRecognizer>();
        hover->addTarget(std::static_pointer_cast<Row>(shared_from_this()), &Row::hover);
        addGestureRecognizer(hover);
        stateDidChange();
    }

    void setRoute(const AudioRoute &route) {
        icon_->setImage(
            route.image ? route.image->withRenderingMode(ImageRenderingMode::AlwaysTemplate) : nullptr
        );
        name_->setText(route.name);
        battery_->setText(
            route.batteryLevel
                ? std::to_string(std::lround(std::clamp(*route.batteryLevel, 0.0, 1.0) * 100)) + "%"
                : std::string()
        );
        setNeedsLayout();
    }

    protected:
    void stateDidChange() override {
        Control::stateDidChange();
        checkmark_->setHidden(!isSelected());
        setBackgroundColor(
            isHighlighted() ? Color::secondarySystemFill()
            : hovered_      ? Color::tertiarySystemFill()
                            : Color::clear()
        );
    }

    void layoutSubviews() override {
        Control::layoutSubviews();
        const auto size = bounds().size;
        const bool rtl = effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
        const auto place = [&](View &view, double x, double width, double height) {
            width = std::max(0.0, width);
            view.setFrame({rtl ? size.width - x - width : x, (size.height - height) / 2, width, height});
        };
        const double end = size.width - trailing - checkmarkWidth;
        const double battery = battery_->text().empty() ? 0 : batteryWidth;
        place(*icon_, iconCenterX - iconSize.width / 2, iconSize.width, iconSize.height);
        place(*name_, textX, end - battery - textX, size.height);
        place(*battery_, end - battery, battery, size.height);
        place(*checkmark_, end, checkmarkWidth, size.height);
    }

    private:
    void hover(HoverGestureRecognizer &gesture) {
        hovered_ = gesture.state() == GestureState::Began || gesture.state() == GestureState::Changed;
        stateDidChange();
    }

    std::shared_ptr<ImageView> icon_ = std::make_shared<ImageView>();
    std::shared_ptr<Label> name_ = std::make_shared<Label>();
    std::shared_ptr<Label> battery_ = std::make_shared<Label>();
    std::shared_ptr<ImageView> checkmark_ = std::make_shared<ImageView>();
    bool hovered_ = false;
};

RoutePickerPanel::RoutePickerPanel(std::weak_ptr<RoutePickerController> controller)
    : controller_(std::move(controller)), volume_(std::make_shared<Slider>()),
      line_(std::make_shared<View>()), list_(std::make_shared<ScrollView>()) {
    layer()->setName("RoutePickerPanel");
    volume_->setSliderStyle(SliderStyle::Thumbless);
    volume_->setMinimumValueImage(symbol("speaker.fill"));
    volume_->setMaximumValueImage(symbol("speaker.wave.3.fill"));
    volume_->setTintColor(Color::secondaryLabel());
    volume_->setMinimumTrackTintColor(Color::label());
    volume_->setAccessibilityLabel(Localization::text("Volume"));
    line_->setBackgroundColor(Color::separator());
    list_->setShowsHorizontalScrollIndicator(false);
    list_->setContentInsetAdjustmentBehavior(ScrollViewContentInsetAdjustmentBehavior::Never);
}

RoutePickerPanel::~RoutePickerPanel() = default;

void RoutePickerPanel::install() {
    addSubview(volume_);
    addSubview(line_);
    addSubview(list_);
    volume_->addAction(
        [this](const auto &) {
            if (const auto controller = controller_.lock()) {
                dragged_ = controller->routes()[controller->selectedIndex()].name;
            }
        },
        ControlEvent::TouchDown
    );
    volume_->addAction(
        [this](const auto &) {
            const auto controller = controller_.lock();
            if (!controller) {
                return;
            }
            const size_t index = controller->selectedIndex();
            const auto &route = controller->routes()[index];
            if (dragged_.empty() || dragged_ == route.name) {
                controller->changeVolume(index, volume_->value());
            } else {
                volume_->setValue(static_cast<float>(route.volume));
            }
        },
        ControlEvent::ValueChanged
    );
    volume_->addAction(
        [this](const auto &) { dragged_.clear(); },
        ControlEvent::TouchUpInside | ControlEvent::TouchUpOutside | ControlEvent::TouchCancel
    );
}

void RoutePickerPanel::reloadRoutes() {
    const auto controller = controller_.lock();
    if (!controller) {
        return;
    }
    auto &routes = controller->routes_;
    while (rows_.size() > routes.size()) {
        rows_.back()->removeFromSuperview();
        rows_.pop_back();
    }
    while (rows_.size() < routes.size()) {
        const auto row = std::make_shared<Row>();
        row->install();
        row->addAction(
            [weak = controller_, index = rows_.size()](const auto &) {
                if (const auto controller = weak.lock(); controller && controller->selectedIndex() != index) {
                    controller->selectRoute(index);
                }
            },
            ControlEvent::TouchUpInside
        );
        list_->addSubview(row);
        rows_.push_back(row);
    }
    const size_t selected = controller->selectedIndex();
    for (size_t index = 0; index < routes.size(); ++index) {
        rows_[index]->setRoute(routes[index]);
        rows_[index]->setSelected(index == selected);
    }
    if (dragged_ == routes[selected].name) {
        // The finger is ahead of the volume the new list was made with.
        routes[selected].volume = volume_->value();
    } else {
        volume_->setValue(static_cast<float>(routes[selected].volume));
    }
    controller->setPreferredContentSize(
        {panelWidth, listY + rowHeight * static_cast<double>(routes.size()) + rowMargin}
    );
    setNeedsLayout();
}

void RoutePickerPanel::showSelection(size_t selectedIndex) {
    for (size_t index = 0; index < rows_.size(); ++index) {
        rows_[index]->setSelected(index == selectedIndex);
    }
    if (const auto controller = controller_.lock()) {
        volume_->setValue(static_cast<float>(controller->routes()[selectedIndex].volume), true);
    }
}

void RoutePickerPanel::layoutSubviews() {
    View::layoutSubviews();
    // The arrow is in the safe area.
    const auto safe = safeAreaInsets();
    const auto size = bounds().size;
    const double width = std::max(0.0, size.width - safe.left - safe.right);
    const double inner = std::max(0.0, width - 2 * volumeMargin);
    volume_->setFrame({safe.left + volumeMargin, safe.top + volumeY, inner, volumeHeight});
    line_->setFrame({safe.left + volumeMargin, safe.top + lineY, inner, lineHeight});
    const double top = safe.top + listY;
    list_->setFrame({safe.left, top, width, std::max(0.0, size.height - safe.bottom - top)});
    double y = 0;
    for (const auto &row : rows_) {
        row->setFrame({rowMargin, y, std::max(0.0, width - 2 * rowMargin), rowHeight});
        y += rowHeight;
    }
    list_->setContentSize({width, y + rowMargin});
}
} // namespace morphglass::detail::routePicker
