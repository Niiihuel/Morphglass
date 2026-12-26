//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "UiUi/Views/DatePicker/DatePicker.h"

namespace uiui::detail::datePicker {
// What a style shows of a date picker.
class Element : public View {
    public:
    explicit Element(const std::shared_ptr<DatePicker> &picker) : picker_(picker) {}

    // Adds the subviews, once the element is owned.
    virtual void install() = 0;

    // Shows the picker's date again.
    virtual void update(bool animated) = 0;

    protected:
    std::shared_ptr<DatePicker> picker() const {
        return picker_.lock();
    }

    void change(DatePicker::Date date) const {
        if (const auto owner = picker()) {
            owner->change(date);
        }
    }

    void changeCountDown(std::chrono::minutes duration) const {
        if (const auto owner = picker()) {
            owner->changeCountDown(duration);
        }
    }

    private:
    std::weak_ptr<DatePicker> picker_;
};

std::shared_ptr<Element> makeWheels(const std::shared_ptr<DatePicker> &picker);

// Capsules at the trailing edge that open the others in a popover.
std::shared_ptr<Element> makeCompact(const std::shared_ptr<DatePicker> &picker, bool onlyTime = false);

// A calendar, the time's capsule in a row of its own, or both.
std::shared_ptr<Element> makeInline(const std::shared_ptr<DatePicker> &picker);
} // namespace uiui::detail::datePicker
