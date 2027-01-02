//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Views/DatePicker/DatePicker.h"
#include "Source/Views/DatePicker/Internal/Element.h"
#include <algorithm>
#include <stdexcept>

namespace morphglass {
using namespace std::chrono;

DatePicker::DatePicker() : date_(currentCalendarDate()) {
    layer()->setName("DatePicker");
}

DatePicker::~DatePicker() = default;

DatePickerStyle DatePicker::style() const {
    if (preferredStyle_ != DatePickerStyle::Automatic) {
        return preferredStyle_;
    }
    return mode_ == DatePickerMode::CountDownTimer || mode_ == DatePickerMode::YearAndMonth
               ? DatePickerStyle::Wheels
               : DatePickerStyle::Compact;
}

void DatePicker::setMode(DatePickerMode mode) {
    if (mode != mode_) {
        mode_ = mode;
        rebuild();
    }
}

void DatePicker::setPreferredStyle(DatePickerStyle style) {
    if (style != preferredStyle_) {
        preferredStyle_ = style;
        rebuild();
    }
}

DatePicker::Date DatePicker::clamped(Date date) const {
    // The minimum wins over a smaller maximum.
    if (maximum_) {
        date = std::min(date, *maximum_);
    }
    return minimum_ ? std::max(date, *minimum_) : date;
}

void DatePicker::setDate(Date date, bool animated) {
    date = clamped(date);
    if (date != date_) {
        date_ = date;
        if (element_) {
            element_->update(animated && window());
        }
    }
}

void DatePicker::setMinimumDate(std::optional<Date> date) {
    minimum_ = date;
    date_ = clamped(date_);
    rebuild();
}

void DatePicker::setMaximumDate(std::optional<Date> date) {
    maximum_ = date;
    date_ = clamped(date_);
    rebuild();
}

void DatePicker::setMinuteInterval(int interval) {
    if (interval < 1 || interval > 30 || 60 % interval != 0) {
        throw std::invalid_argument("The minute interval divides an hour");
    }
    minuteInterval_ = interval;
    rebuild();
}

void DatePicker::setCountDownDuration(minutes duration) {
    countDown_ = std::clamp(duration, minutes(1), minutes(24 * 60 - 1));
    if (element_) {
        element_->update(false);
    }
}

void DatePicker::setLocale(CalendarLocale locale) {
    locale_ = std::move(locale);
    rebuild();
}

void DatePicker::setCompactTextSize(double size) {
    if (size <= 0) {
        throw std::invalid_argument("The text of a picker has a size");
    }
    if (size != compactTextSize_) {
        compactTextSize_ = size;
        rebuild();
    }
}

void DatePicker::change(Date date) {
    date = clamped(date);
    if (date != date_) {
        date_ = date;
        sendActionsForControlEvents(ControlEvent::ValueChanged);
    }
}

void DatePicker::changeCountDown(minutes duration) {
    if (duration != countDown_) {
        countDown_ = duration;
        sendActionsForControlEvents(ControlEvent::ValueChanged);
    }
}

void DatePicker::rebuild() {
    if (element_) {
        element_->removeFromSuperview();
        element_.reset();
        ensureElement();
    }
    invalidateIntrinsicContentSize();
    setNeedsLayout();
}

void DatePicker::ensureElement() {
    if (element_) {
        return;
    }
    const auto self = std::static_pointer_cast<DatePicker>(shared_from_this());
    // A count down only fits on wheels, and so do a month and its year unless they are compact.
    if (mode_ == DatePickerMode::CountDownTimer || style() == DatePickerStyle::Wheels ||
        (mode_ == DatePickerMode::YearAndMonth && style() == DatePickerStyle::Inline)) {
        element_ = detail::datePicker::makeWheels(self);
    } else if (style() == DatePickerStyle::Compact) {
        element_ = detail::datePicker::makeCompact(self);
    } else {
        element_ = detail::datePicker::makeInline(self);
    }
    addSubview(element_);
    stateDidChange();
}

void DatePicker::didMoveToWindow() {
    Control::didMoveToWindow();
    ensureElement();
}

void DatePicker::stateDidChange() {
    Control::stateDidChange();
    if (element_) {
        element_->setUserInteractionEnabled(isEnabled());
        element_->setAlpha(isEnabled() ? 1 : 0.4F);
    }
}

lightmorph::Size DatePicker::sizeThatFits(lightmorph::Size available) const {
    if (element_) {
        return element_->sizeThatFits(available);
    }
    // Measured with an element of its own, as nothing shows this one yet.
    auto copy = std::make_shared<DatePicker>();
    copy->mode_ = mode_;
    copy->preferredStyle_ = preferredStyle_;
    copy->locale_ = locale_;
    copy->date_ = date_;
    copy->compactTextSize_ = compactTextSize_;
    copy->ensureElement();
    return copy->element_->sizeThatFits(available);
}

void DatePicker::layoutSubviews() {
    ensureElement();
    element_->setFrame(bounds());
}
} // namespace morphglass
