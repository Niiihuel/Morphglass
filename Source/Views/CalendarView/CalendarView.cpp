//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Views/CalendarView/CalendarView.h"
#include "Morphglass/Text/Localization/Localization.h"
#include "Source/Animation/ViewAnimation/Internal/ViewAnimationState.h"
#include "Source/Views/CalendarView/Internal/MonthView.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>
#include <utility>

namespace morphglass {
using detail::calendar::DayView;
using detail::calendar::MonthView;

namespace {
constexpr double topMargin = 16;
constexpr double headerHeight = 37.0 + 2.0 / 3;
constexpr double weekdaysTop = 69.0 + 2.0 / 3;
constexpr double weekdayHeight = 15.0 + 2.0 / 3;
constexpr double daysTop = 86.0 + 1.0 / 3;
constexpr double dayHeight = 44;
constexpr double bottomMargin = 16;
constexpr double titleMargin = 12;
// What a panel adds beside the title and the chevrons.
constexpr double panelHeaderMargin = 8;
// From the trailing edge to the centers of the chevrons.
constexpr double nextCenter = 47.0 / 3;
constexpr double previousCenter = 59;
constexpr int firstPickerYear = 1;
constexpr int lastPickerYear = 9999;

std::chrono::year_month monthOf(CalendarDay day) {
    return day.year() / day.month();
}

std::shared_ptr<const Image> chevron(std::string_view name, double size) {
    return Image::systemNamed(
        name, ImageSymbolConfiguration::withPointSize(size, ImageSymbolWeight::Semibold)
    );
}
} // namespace

CalendarView::CalendarView() : today_(currentCalendarDay()), month_(monthOf(today_)) {
    layer()->setName("CalendarView");
}

CalendarView::~CalendarView() = default;

void CalendarView::ensureSubviews() {
    if (scrollView_) {
        return;
    }
    const auto self = std::static_pointer_cast<CalendarView>(shared_from_this());
    const auto weak = std::weak_ptr(self);
    const auto on = [weak](void (*action)(CalendarView &)) {
        return [weak, action](const std::shared_ptr<Control> &) {
            if (const auto calendar = weak.lock()) {
                action(*calendar);
            }
        };
    };
    title_ = std::make_shared<Control>();
    titleLabel_ = std::make_shared<Label>();
    titleLabel_->setFont(Font::systemFont(17, FontWeight::Semibold));
    titleChevron_ = std::make_shared<ImageView>(chevron("chevron.forward", 13));
    title_->addSubview(titleLabel_);
    title_->addSubview(titleChevron_);
    title_->addAction(
        on([](CalendarView &calendar) { calendar.setShowsMonthPicker(!calendar.showsMonthPicker(), true); }),
        ControlEvent::TouchUpInside
    );
    addSubview(title_);
    previous_ = std::make_shared<Button>(ButtonType::System);
    previous_->setImage(chevron("chevron.backward", 20));
    previous_->addAction(on([](CalendarView &calendar) { calendar.step(-1); }), ControlEvent::TouchUpInside);
    previous_->setAccessibilityLabel(Localization::text("Previous Month"));
    addSubview(previous_);
    next_ = std::make_shared<Button>(ButtonType::System);
    next_->setImage(chevron("chevron.forward", 20));
    next_->addAction(on([](CalendarView &calendar) { calendar.step(1); }), ControlEvent::TouchUpInside);
    next_->setAccessibilityLabel(Localization::text("Next Month"));
    addSubview(next_);
    for (int column = 0; column < detail::calendar::columns; ++column) {
        auto label = std::make_shared<Label>();
        label->setFont(Font::systemFont(13, FontWeight::Semibold));
        label->setTextColor(Color::secondaryLabel());
        label->setTextAlignment(TextAlignment::Center);
        addSubview(label);
        weekdays_.push_back(std::move(label));
    }
    scrollView_ = std::make_shared<ScrollView>();
    scrollView_->setPagingEnabled(true);
    scrollView_->setShowsHorizontalScrollIndicator(false);
    scrollView_->setShowsVerticalScrollIndicator(false);
    scrollView_->setContentInsetAdjustmentBehavior(ScrollViewContentInsetAdjustmentBehavior::Never);
    scrollView_->setScrollsToTop(false);
    scrollView_->setAlwaysBounceHorizontal(true);
    scrollView_->setDelegate(std::shared_ptr<ScrollViewDelegate>(self, this));
    addSubview(scrollView_);
    for (int index = 0; index < 3; ++index) {
        months_.push_back(MonthView::create(self));
        scrollView_->addSubview(months_.back());
    }
    loadMonths();
    updateHeader();
}

void CalendarView::didMoveToWindow() {
    View::didMoveToWindow();
    ensureSubviews();
}

void CalendarView::setDelegate(const std::shared_ptr<CalendarViewDelegate> &delegate) {
    delegate_ = delegate;
    reloadDays();
}

void CalendarView::setWantsDecorations(bool wants) {
    if (wants != wantsDecorations_) {
        wantsDecorations_ = wants;
        reloadDays();
    }
}

void CalendarView::setLocale(CalendarLocale locale) {
    locale_ = std::move(locale);
    updateHeader();
    reloadDays();
    if (monthPicker_) {
        monthPicker_->reloadAllComponents();
    }
    setNeedsLayout();
}

void CalendarView::reloadDays() {
    for (const auto &month : months_) {
        month->reload();
    }
}

void CalendarView::tintColorDidChange() {
    View::tintColorDidChange();
    reloadDays();
    updateHeader();
}

bool CalendarView::isAvailable(std::chrono::year_month month) const {
    return month.ok() && clampedMonth(month) == month;
}

std::chrono::year_month CalendarView::clampedMonth(std::chrono::year_month month) const {
    if (first_ && month < monthOf(*first_)) {
        return monthOf(*first_);
    }
    return last_ && month > monthOf(*last_) ? monthOf(*last_) : month;
}

void CalendarView::setAvailableDays(std::optional<CalendarDay> first, std::optional<CalendarDay> last) {
    if ((first && !first->ok()) || (last && !last->ok()) || (first && last && *last < *first)) {
        throw std::invalid_argument("The available days are a range");
    }
    first_ = first;
    last_ = last;
    std::erase_if(selected_, [&](CalendarDay day) {
        return (first && day < *first) || (last && day > *last);
    });
    setVisibleMonth(month_);
    if (scrollView_) {
        loadMonths();
        layoutMonths(0);
        updateHeader();
    }
    reloadDays();
}

void CalendarView::setSelectionMode(CalendarSelectionMode mode) {
    selectionMode_ = mode;
    selected_.clear();
    reloadDays();
}

void CalendarView::setSelectedDays(std::vector<CalendarDay> days) {
    if (std::ranges::any_of(days, [](CalendarDay day) { return !day.ok(); })) {
        throw std::invalid_argument("A selected day exists");
    }
    if (selectionMode_ != CalendarSelectionMode::MultipleDays && !days.empty()) {
        days.resize(selectionMode_ == CalendarSelectionMode::None ? 0 : 1);
    }
    std::ranges::sort(days);
    days.erase(std::ranges::unique(days).begin(), days.end());
    if (days != selected_) {
        selected_ = std::move(days);
        reloadDays();
    }
}

void CalendarView::configureDay(DayView &view, CalendarDay day) {
    const auto delegate = delegate_.lock();
    DayView::State state;
    state.number = std::to_string(static_cast<unsigned>(day.day()));
    state.today = day == today_;
    state.marked = selectionMode_ == CalendarSelectionMode::SingleDay;
    state.selected = std::ranges::binary_search(selected_, day);
    const bool inRange = (!first_ || day >= *first_) && (!last_ || day <= *last_);
    const bool selects = selectionMode_ != CalendarSelectionMode::None;
    state.available =
        inRange && (!selects || !delegate || state.selected || delegate->canSelectDay(*this, day));
    state.selectable = state.available && selects;
    const bool decorated = wantsDecorations_ && delegate;
    view.setAccessibilityLabel(
        (state.today ? locale_.today + ", " : std::string()) + locale_.mediumDate(day)
    );
    view.show(state, decorated, decorated ? delegate->decorationForDay(*this, day) : std::nullopt);
}

void CalendarView::tapDay(CalendarDay day) {
    const auto lifetime = shared_from_this();
    const auto delegate = delegate_.lock();
    const auto found = std::ranges::lower_bound(selected_, day);
    if (found != selected_.end() && *found == day) {
        if (delegate && !delegate->canDeselectDay(*this, day)) {
            return;
        }
        selected_.erase(found);
        reloadDays();
        if (delegate) {
            delegate->didDeselectDay(*this, day);
        }
        return;
    }
    if (selectionMode_ == CalendarSelectionMode::SingleDay) {
        selected_ = {day};
    } else {
        selected_.insert(found, day);
    }
    reloadDays();
    if (delegate) {
        delegate->didSelectDay(*this, day);
    }
}

void CalendarView::setVisibleMonth(std::chrono::year_month month, bool animated) {
    if (!month.ok()) {
        throw std::invalid_argument("The visible month exists");
    }
    month = clampedMonth(month);
    // Where the days are, from the visible month.
    double offset = 0;
    if (target_) {
        // The animation stops where it is, on the way to the month that is now the visible one.
        placing_ = true;
        scrollView_->setContentOffset(scrollView_->contentOffset());
        placing_ = false;
        const double width = scrollView_->bounds().size.width;
        const auto previous = std::exchange(month_, *target_);
        offset = monthOffset(previous) + (month_ > previous ? -width : width);
        target_.reset();
        // shortcut: only the months beside it have views, so more than a page away the days jump, until they
        // are cells.
        offset = std::clamp(offset, -width, width);
        loadMonths();
        layoutMonths(offset);
        monthChanged(previous);
    }
    if (month == month_ && offset == 0) {
        return;
    }
    if (!animated || !window() || bounds().size.width <= 0) {
        const auto previous = std::exchange(month_, month);
        if (scrollView_) {
            loadMonths();
            layoutMonths(0);
        }
        monthChanged(previous);
        return;
    }
    target_ = month;
    if (month != month_) {
        const bool forward = month > month_;
        months_[forward ? 2 : 0]->show(month);
        if (offset == 0) {
            months_[forward ? 0 : 2]->show(std::nullopt);
        }
        layoutMonths(offset);
    }
    updateHeader();
    scrollView_->setContentOffset({scrollView_->contentOffset().x - monthOffset(month), 0}, true);
}

double CalendarView::monthOffset(std::chrono::year_month month) const {
    const auto &view = *std::ranges::find(months_, std::optional(month), &MonthView::month);
    return scrollView_->contentOffset().x - (view->center().x - view->bounds().size.width / 2);
}

void CalendarView::step(int months) {
    setVisibleMonth((target_ ? *target_ : month_) + std::chrono::months(months), true);
}

void CalendarView::monthChanged(std::chrono::year_month previous) {
    updateHeader();
    if (const auto delegate = delegate_.lock()) {
        delegate->didChangeVisibleMonth(*this, previous);
    }
}

void CalendarView::loadMonths() {
    // The view of the visible month moves to the middle, so its days are not made again.
    const auto found = std::ranges::find(months_, std::optional(month_), &MonthView::month);
    if (found != months_.end()) {
        std::iter_swap(found, months_.begin() + 1);
    }
    for (int index = 0; index < 3; ++index) {
        const auto month = month_ + std::chrono::months(index - 1);
        months_[static_cast<size_t>(index)]->show(isAvailable(month) ? std::optional(month) : std::nullopt);
    }
}

// shortcut: later months are at the right in every language, until a right-to-left calendar is needed.
void CalendarView::layoutMonths(double offset) {
    if (!scrollView_) {
        return;
    }
    // The size it goes to: what an animation shows between two sizes may be a hair below zero.
    const auto size = detail::ViewAnimationState::finalBounds(*scrollView_).size;
    const bool placing = std::exchange(placing_, true);
    double origin = 0;
    double resting = 0;
    for (size_t index = 0; index < months_.size(); ++index) {
        if (!months_[index]->month()) {
            continue;
        }
        if (index == 1) {
            resting = origin;
        }
        months_[index]->setFrame({origin, 0, size.width, size.height});
        origin += size.width;
    }
    scrollView_->setContentSize({origin, size.height});
    // Unlike a new content offset, a new bounds origin carries a drag along.
    scrollView_->setBounds({resting + offset, 0, size.width, size.height});
    placing_ = placing;
}

void CalendarView::settle() {
    const double width = scrollView_->bounds().size.width;
    if (placing_ || width <= 0) {
        return;
    }
    const double offset = monthOffset(month_);
    const auto previous = month_;
    target_.reset();
    if (std::abs(offset) <= width / 2) {
        loadMonths();
        layoutMonths(offset);
        return;
    }
    month_ = *months_[offset > 0 ? 2 : 0]->month();
    loadMonths();
    layoutMonths(offset > 0 ? offset - width : offset + width);
    monthChanged(previous);
}

void CalendarView::scrollViewDidScroll(ScrollView &) {
    // The title names the month that takes most of the page.
    if (!placing_ && titled_ != titleMonth()) {
        updateHeader();
    }
}

std::chrono::year_month CalendarView::titleMonth() const {
    if (target_) {
        return *target_;
    }
    const double width = scrollView_->bounds().size.width;
    const double offset = monthOffset(month_);
    const auto &nearest = months_[offset > width / 2 ? 2 : (offset < -width / 2 ? 0 : 1)]->month();
    return nearest.value_or(month_);
}

void CalendarView::scrollViewWillBeginDragging(ScrollView &) {
    settle();
}

void CalendarView::scrollViewDidEndDragging(ScrollView &, bool willDecelerate) {
    if (!willDecelerate) {
        settle();
    }
}

void CalendarView::scrollViewDidEndDecelerating(ScrollView &) {
    settle();
}

void CalendarView::scrollViewDidEndScrollingAnimation(ScrollView &) {
    settle();
}

void CalendarView::updateHeader() {
    if (!scrollView_) {
        return;
    }
    titled_ = titleMonth();
    titleLabel_->setText(locale_.monthAndYear(titled_));
    titleLabel_->setTextColor(showsMonthPicker_ ? tintColor() : Color::label());
    previous_->setEnabled(isAvailable(titled_ - std::chrono::months(1)));
    next_->setEnabled(isAvailable(titled_ + std::chrono::months(1)));
    for (int column = 0; column < detail::calendar::columns; ++column) {
        auto name = locale_.shortWeekdays[(locale_.firstWeekday + std::chrono::days(column)).c_encoding()];
        // Only Latin letters, those with an accent too, which are in the block of two bytes that begins with
        // 0xC3: names in other alphabets come as they are to be shown.
        unsigned char before = 0;
        for (char &letter : name) {
            const auto byte = static_cast<unsigned char>(letter);
            const bool hasAccent = before == 0xC3 && byte >= 0xA0 && byte <= 0xBE && byte != 0xB7;
            if ((letter >= 'a' && letter <= 'z') || hasAccent) {
                letter = static_cast<char>(byte - 0x20);
            }
            before = byte;
        }
        weekdays_[static_cast<size_t>(column)]->setText(name);
    }
    setNeedsLayout();
}

void CalendarView::setShowsMonthPicker(bool shows, bool animated) {
    if (shows == showsMonthPicker_) {
        return;
    }
    ensureSubviews();
    showsMonthPicker_ = shows;
    if (shows && !monthPicker_) {
        const auto self = shared_from_this();
        monthPicker_ = std::make_shared<PickerView>();
        monthPicker_->setDataSource(std::shared_ptr<PickerViewDataSource>(self, this));
        monthPicker_->setDelegate(std::shared_ptr<PickerViewDelegate>(self, this));
        monthPicker_->setAlpha(0);
        addSubview(monthPicker_);
        setNeedsLayout();
        layoutIfNeeded();
    }
    if (shows) {
        monthPicker_->selectRow(static_cast<int>(static_cast<unsigned>(month_.month())) - 1, 0);
        monthPicker_->selectRow(static_cast<int>(month_.year()) - firstPickerYear, 1);
    }
    updateHeader();
    const auto change = [this, shows] {
        const float days = shows ? 0 : 1;
        titleChevron_->setTransform(
            shows ? lightmorph::Transform3D::rotation(std::numbers::pi / 2, 0, 0, 1)
                  : lightmorph::Transform3D{}
        );
        for (const auto &label : weekdays_) {
            label->setAlpha(days);
        }
        previous_->setAlpha(days);
        next_->setAlpha(days);
        scrollView_->setAlpha(days);
        monthPicker_->setAlpha(1 - days);
    };
    if (animated) {
        View::animate(0.25, change);
    } else {
        change();
    }
}

int CalendarView::numberOfComponents(PickerView &) {
    return 2;
}

int CalendarView::numberOfRowsInComponent(PickerView &, int component) {
    return component == 0 ? 12 : lastPickerYear - firstPickerYear + 1;
}

std::string CalendarView::titleForRow(PickerView &, int row, int component) {
    return component == 0 ? locale_.months.at(static_cast<size_t>(row))
                          : std::to_string(row + firstPickerYear);
}

void CalendarView::didSelectRow(PickerView &picker, int, int) {
    const auto wanted = std::chrono::year(picker.selectedRowInComponent(1) + firstPickerYear) /
                        std::chrono::month(static_cast<unsigned>(picker.selectedRowInComponent(0) + 1));
    setVisibleMonth(wanted);
    if (month_ != wanted) {
        // The wheels return to the nearest available month.
        picker.selectRow(static_cast<int>(static_cast<unsigned>(month_.month())) - 1, 0, true);
        picker.selectRow(static_cast<int>(month_.year()) - firstPickerYear, 1, true);
    }
}

lightmorph::Size CalendarView::sizeThatFits(lightmorph::Size available) const {
    const double day =
        dayHeight + (wantsDecorations_ && !delegate_.expired() ? detail::calendar::decorationHeight : 0);
    const double height = daysTop + detail::calendar::rows * day + bottomMargin;
    return {available.width > 0 && std::isfinite(available.width) ? available.width : 320, height};
}

void CalendarView::layoutSubviews() {
    ensureSubviews();
    const auto size = bounds().size;
    const bool reversed =
        effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    const auto place = [&](const std::shared_ptr<View> &view, lightmorph::Rect frame) {
        if (reversed) {
            frame.origin.x = size.width - frame.origin.x - frame.size.width;
        }
        // The chevron of the title turns, so its frame is not its bounds.
        view->setBounds({0, 0, frame.size.width, frame.size.height});
        view->setCenter({frame.origin.x + frame.size.width / 2, frame.origin.y + frame.size.height / 2});
    };
    if (inPanel_) {
        previous_->setTintColor(Color::label());
        next_->setTintColor(Color::label());
    }
    const double header = inPanel_ ? panelHeaderMargin : 0;
    const double margin = inPanel_ ? detail::calendar::panelMargin : 0;
    const auto label = titleLabel_->sizeThatFits({size.width - 2 * titleMargin - 100, headerHeight});
    const double titleWidth = std::ceil(label.width);
    place(title_, {header + titleMargin, topMargin, titleWidth + 24, headerHeight});
    const double inner = titleWidth + 24;
    titleLabel_->setFrame({reversed ? inner - titleWidth : 0, 0, titleWidth, headerHeight});
    const auto mark = titleChevron_->sizeThatFits({24, 24});
    titleChevron_->setBounds({0, 0, mark.width, mark.height});
    const double markCenter = titleWidth + 4 + mark.width / 2;
    titleChevron_->setCenter({reversed ? inner - markCenter : markCenter, headerHeight / 2});
    const double button = previousCenter - nextCenter;
    place(previous_, {size.width - header - previousCenter - button / 2, topMargin, button, headerHeight});
    place(next_, {size.width - header - nextCenter - button / 2, topMargin, button, headerHeight});
    const double column = (size.width - 2 * margin) / detail::calendar::columns;
    for (size_t index = 0; index < weekdays_.size(); ++index) {
        place(weekdays_[index], {margin + index * column, weekdaysTop, column, weekdayHeight});
    }
    const lightmorph::Rect days{0, daysTop, size.width, std::max(0.0, size.height - daysTop - bottomMargin)};
    if (detail::ViewAnimationState::finalBounds(*scrollView_).size != days.size) {
        scrollView_->setFrame(days);
        layoutMonths(0);
    }
    if (monthPicker_) {
        const double top = topMargin + headerHeight;
        const double height = std::min(216.0, size.height - top);
        monthPicker_->setFrame({0, top + (size.height - top - height) / 2, size.width, height});
    }
}
} // namespace morphglass
