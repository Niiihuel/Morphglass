//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Images/Image.h"
#include "Morphglass/Text/CalendarLocale/CalendarLocale.h"
#include "Morphglass/Views/PickerView/PickerView.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include "Morphglass/Views/View/View.h"
#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace morphglass {
class Button;
class CalendarView;
class Control;
class ImageView;
class Label;

namespace detail::calendar {
class DayView;
class MonthView;
} // namespace detail::calendar

namespace detail::datePicker {
class Element;
} // namespace detail::datePicker

enum class CalendarSelectionMode { None, SingleDay, MultipleDays };

enum class CalendarDecorationSize { Small, Medium, Large };

// A mark below a day's number: a dot, an image or a view.
struct CalendarDecoration {
    // The system's gray without a color.
    std::optional<Color> color;
    CalendarDecorationSize size = CalendarDecorationSize::Medium;
    std::shared_ptr<const Image> image;
    // Makes a view that replaces the dot and the image.
    std::function<std::shared_ptr<View>()> customView;
};

class CalendarViewDelegate {
    public:
    virtual ~CalendarViewDelegate() = default;

    virtual std::optional<CalendarDecoration> decorationForDay(CalendarView &calendar, CalendarDay day) {
        return std::nullopt;
    }

    // A day that cannot be selected is dimmed.
    virtual bool canSelectDay(CalendarView &calendar, CalendarDay day) {
        return true;
    }

    // Asked when the person taps a selected day.
    virtual bool canDeselectDay(CalendarView &calendar, CalendarDay day) {
        return true;
    }

    // The selection after the person changed it.
    virtual void didSelectDay(CalendarView &calendar, CalendarDay day) {}

    virtual void didDeselectDay(CalendarView &calendar, CalendarDay day) {}

    virtual void didChangeVisibleMonth(CalendarView &calendar, std::chrono::year_month previous) {}
};

// The months of the Gregorian calendar, one at a time, whose days can be selected and decorated.
class CalendarView : public View,
                     public ScrollViewDelegate,
                     public PickerViewDataSource,
                     public PickerViewDelegate {
    public:
    CalendarView();

    ~CalendarView() override;

    void setDelegate(const std::shared_ptr<CalendarViewDelegate> &delegate);

    std::shared_ptr<CalendarViewDelegate> delegate() const {
        return delegate_.lock();
    }

    // Whether days leave room for the decorations a delegate gives them. True by default.
    bool wantsDecorations() const {
        return wantsDecorations_;
    }

    void setWantsDecorations(bool wants);

    void setLocale(CalendarLocale locale);

    const CalendarLocale &locale() const {
        return locale_;
    }

    std::chrono::year_month visibleMonth() const {
        return month_;
    }

    // Kept within the available days.
    void setVisibleMonth(std::chrono::year_month month, bool animated = false);

    // Months outside the range cannot be shown, nor days outside it selected. No value leaves that end open.
    void setAvailableDays(std::optional<CalendarDay> first, std::optional<CalendarDay> last);

    std::optional<CalendarDay> firstAvailableDay() const {
        return first_;
    }

    std::optional<CalendarDay> lastAvailableDay() const {
        return last_;
    }

    CalendarSelectionMode selectionMode() const {
        return selectionMode_;
    }

    // Clears the selection.
    void setSelectionMode(CalendarSelectionMode mode);

    // In order.
    const std::vector<CalendarDay> &selectedDays() const {
        return selected_;
    }

    // Does not tell the delegate. Without a multiple selection only the first day is kept.
    void setSelectedDays(std::vector<CalendarDay> days);

    // Asks the delegate about the days again.
    void reloadDays();

    // Whether the wheels that choose a month and a year replace the days.
    bool showsMonthPicker() const {
        return showsMonthPicker_;
    }

    void setShowsMonthPicker(bool shows, bool animated = false);

    lightmorph::Size sizeThatFits(lightmorph::Size availableSize) const override;

    // MARK: ScrollViewDelegate

    void scrollViewDidScroll(ScrollView &scrollView) override;

    void scrollViewWillBeginDragging(ScrollView &scrollView) override;

    void scrollViewDidEndDragging(ScrollView &scrollView, bool willDecelerate) override;

    void scrollViewDidEndDecelerating(ScrollView &scrollView) override;

    void scrollViewDidEndScrollingAnimation(ScrollView &scrollView) override;

    // MARK: PickerViewDataSource and PickerViewDelegate

    int numberOfComponents(PickerView &) override;

    int numberOfRowsInComponent(PickerView &, int component) override;

    std::string titleForRow(PickerView &, int row, int component) override;

    void didSelectRow(PickerView &, int row, int component) override;

    protected:
    void layoutSubviews() override;

    void didMoveToWindow() override;

    void tintColorDidChange() override;

    private:
    friend class detail::calendar::MonthView;
    friend class detail::datePicker::Element;

    void ensureSubviews();

    bool isAvailable(std::chrono::year_month month) const;

    std::chrono::year_month clampedMonth(std::chrono::year_month month) const;

    void configureDay(detail::calendar::DayView &view, CalendarDay day);

    void tapDay(CalendarDay day);

    // The visible month, with its neighbors beside it.
    void loadMonths();

    void layoutMonths(double offset);

    // Makes the month at the scroll position the visible one.
    void settle();

    void monthChanged(std::chrono::year_month previous);

    // How far the days are scrolled past a month that is beside the visible one.
    double monthOffset(std::chrono::year_month month) const;

    std::chrono::year_month titleMonth() const;

    void updateHeader();

    void step(int months);

    CalendarLocale locale_ = CalendarLocale::current();
    CalendarDay today_;
    std::chrono::year_month month_;
    std::optional<CalendarDay> first_;
    std::optional<CalendarDay> last_;
    CalendarSelectionMode selectionMode_ = CalendarSelectionMode::None;
    std::vector<CalendarDay> selected_;
    std::weak_ptr<CalendarViewDelegate> delegate_;
    bool wantsDecorations_ = true;
    std::shared_ptr<Control> title_;
    std::shared_ptr<Label> titleLabel_;
    std::shared_ptr<ImageView> titleChevron_;
    std::shared_ptr<Button> previous_;
    std::shared_ptr<Button> next_;
    std::vector<std::shared_ptr<Label>> weekdays_;
    std::shared_ptr<ScrollView> scrollView_;
    std::shared_ptr<PickerView> monthPicker_;
    // The previous, the visible and the next month; a month that is not available is hidden.
    std::vector<std::shared_ptr<detail::calendar::MonthView>> months_;
    // The month an animated change goes to.
    std::optional<std::chrono::year_month> target_;
    // The month that the title names.
    std::chrono::year_month titled_;
    bool showsMonthPicker_ = false;
    bool placing_ = false;
    // With the margins of a compact date picker's panel.
    bool inPanel_ = false;
};
} // namespace morphglass
