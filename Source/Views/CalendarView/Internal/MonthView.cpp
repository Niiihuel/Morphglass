//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Views/CalendarView/Internal/MonthView.h"
#include "UiUi/Views/ImageView/ImageView.h"
#include "UiUi/Views/Label/Label.h"
#include <algorithm>
#include <cmath>

namespace uiui::detail::calendar {
namespace {
constexpr double circleDiameter = 44;
constexpr double decorationHeight = 16;
constexpr float unavailableAlpha = 0.3F;
constexpr float highlightedAlpha = 0.5F;
} // namespace

std::shared_ptr<DayView> DayView::create() {
    auto view = std::make_shared<DayView>();
    view->circle_ = std::make_shared<View>();
    view->circle_->setUserInteractionEnabled(false);
    view->addSubview(view->circle_);
    view->number_ = std::make_shared<Label>();
    view->number_->setTextAlignment(TextAlignment::Center);
    view->addSubview(view->number_);
    return view;
}

void DayView::show(const State &state, const std::optional<CalendarDecoration> &decoration) {
    state_ = state;
    number_->setText(state.number);
    number_->setFont(
        Font::systemFont(state.selected ? 24 : 20, state.selected ? FontWeight::Medium : FontWeight::Regular)
    );
    circle_->setHidden(!state.selected);
    const auto tint = tintColor();
    circle_->setBackgroundColor(state.today ? tint : tint.withAlphaComponent(0.12F));
    if (state.selected) {
        number_->setTextColor(state.today ? Color::white() : tint);
    } else {
        number_->setTextColor(state.today ? tint : Color::label());
    }
    setEnabled(state.selectable);
    setUserInteractionEnabled(state.selectable);
    showDecoration(decoration);
    stateDidChange();
    setNeedsLayout();
}

void DayView::showDecoration(const std::optional<CalendarDecoration> &decoration) {
    if (decoration_) {
        decoration_->removeFromSuperview();
        decoration_.reset();
    }
    if (!decoration) {
        return;
    }
    const auto color = decoration->color.value_or(Color::systemGray3());
    const auto size = static_cast<size_t>(decoration->size);
    if (decoration->customView) {
        decoration_ = decoration->customView();
        decorationSize_ =
            decoration_ ? decoration_->sizeThatFits({bounds().size.width, decorationHeight}) : ipr::Size{};
    } else if (decoration->image) {
        const auto configuration = ImageSymbolConfiguration::withPointSize(
            std::array{10.0, 12.0, 14.0}[size], ImageSymbolWeight::Semibold
        );
        const auto *own = decoration->image->symbolConfiguration();
        const auto image =
            own ? decoration->image->withConfiguration(configuration.applying(*own)) : decoration->image;
        auto view = std::make_shared<ImageView>(image);
        view->setTintColor(color);
        decoration_ = view;
        decorationSize_ = image->size();
    } else {
        const double diameter = std::array{6.0, 8.0, 10.0}[size];
        decoration_ = std::make_shared<View>();
        decoration_->setBackgroundColor(color);
        decoration_->layer()->setCornerRadius(diameter / 2);
        decorationSize_ = {diameter, diameter};
    }
    if (decoration_) {
        decoration_->setUserInteractionEnabled(false);
        addSubview(decoration_);
    }
}

void DayView::layoutSubviews() {
    const auto size = bounds().size;
    const double diameter = std::min({circleDiameter, size.width, size.height});
    // The number and its decoration are centered together where both fit.
    const double below = size.height >= diameter + decorationHeight ? decorationHeight : 0;
    const double top = std::round((size.height - diameter - below) / 2);
    const ipr::Rect circle{std::round((size.width - diameter) / 2), top, diameter, diameter};
    circle_->setFrame(circle);
    circle_->layer()->setCornerRadius(diameter / 2);
    number_->setFrame({0, circle.origin.y, size.width, diameter});
    if (decoration_) {
        const double center = below > 0 ? top + diameter + below / 2 : size.height - 4;
        decoration_->setFrame(
            {std::round((size.width - decorationSize_.width) / 2),
             std::round(center - decorationSize_.height / 2),
             decorationSize_.width,
             decorationSize_.height}
        );
    }
}

void DayView::stateDidChange() {
    Control::stateDidChange();
    setAlpha(!state_.available ? unavailableAlpha : isHighlighted() ? highlightedAlpha : 1);
}

std::shared_ptr<MonthView> MonthView::create(const std::shared_ptr<CalendarView> &calendar) {
    auto view = std::make_shared<MonthView>();
    view->calendar_ = calendar;
    for (int index = 0; index < 31; ++index) {
        auto day = DayView::create();
        day->addAction(
            [weak = std::weak_ptr(calendar)](const std::shared_ptr<Control> &sender) {
                if (const auto calendar = weak.lock()) {
                    calendar->tapDay(std::static_pointer_cast<DayView>(sender)->day);
                }
            },
            ControlEvent::TouchUpInside
        );
        view->addSubview(day);
        view->days_.push_back(std::move(day));
    }
    return view;
}

void MonthView::show(std::optional<std::chrono::year_month> month) {
    setHidden(!month);
    if (month && month != month_) {
        month_ = month;
        reload();
    }
    month_ = month;
}

void MonthView::reload() {
    const auto calendar = calendar_.lock();
    if (!calendar || !month_) {
        return;
    }
    using namespace std::chrono;
    offset_ = static_cast<int>((weekday(sys_days(*month_ / 1)) - calendar->locale().firstWeekday).count());
    const auto last = static_cast<unsigned>((*month_ / std::chrono::last).day());
    for (unsigned index = 0; index < days_.size(); ++index) {
        days_[index]->setHidden(index >= last);
        if (index < last) {
            days_[index]->day = *month_ / day(index + 1);
            calendar->configureDay(*days_[index], days_[index]->day);
        }
    }
    setNeedsLayout();
}

std::shared_ptr<DayView> MonthView::dayView(CalendarDay day) const {
    return month_ == day.year() / day.month() ? days_.at(static_cast<unsigned>(day.day()) - 1) : nullptr;
}

void MonthView::layoutSubviews() {
    const auto size = bounds().size;
    const double width = size.width / columns;
    const double height = size.height / rows;
    const bool reversed =
        effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    for (size_t index = 0; index < days_.size(); ++index) {
        const int cell = offset_ + static_cast<int>(index);
        const int column = reversed ? columns - 1 - cell % columns : cell % columns;
        const double left = std::round(column * width);
        const double top = std::round(cell / columns * height);
        days_[index]->setFrame(
            {left,
             top,
             std::round((column + 1) * width) - left,
             std::round((cell / columns + 1) * height) - top}
        );
    }
}
} // namespace uiui::detail::calendar
