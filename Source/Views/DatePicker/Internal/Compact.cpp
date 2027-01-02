//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Views/DatePicker/Internal/Element.h"
#include "Morphglass/Controllers/Presentation/PopoverPresentationController.h"
#include "Morphglass/Controllers/ViewController.h"
#include "Morphglass/Views/Label/Label.h"
#include <algorithm>
#include <cmath>

namespace morphglass::detail::datePicker {
namespace {
using namespace std::chrono;

// Around the text, when it is of this size.
constexpr double usualTextSize = 17;
constexpr double datePadding = 7;
constexpr double timePadding = 23.0 / 3;
constexpr double pillPadding = 12;
constexpr double pillSpacing = 4;

// A date or a time in a capsule, tinted while its popover is open.
class Pill final : public Control {
    public:
    explicit Pill(double textSize) : scale_(textSize / usualTextSize) {
        layer()->setName("DatePickerPill");
        layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
        label_->setFont(Font::systemFont(textSize));
        label_->setUserInteractionEnabled(false);
    }

    void install() {
        setBackgroundColor(Color::tertiarySystemFill());
        addSubview(label_);
    }

    void setText(const std::string &text) {
        label_->setText(text);
        setNeedsLayout();
    }

    double verticalPadding = datePadding;

    lightmorph::Size sizeThatFits(lightmorph::Size) const override {
        const auto text = label_->sizeThatFits({1000, 100});
        return {text.width + 2 * pillPadding * scale_, text.height + 2 * verticalPadding * scale_};
    }

    protected:
    void layoutSubviews() override {
        const auto size = bounds().size;
        layer()->setCornerRadius(size.height / 2);
        const double padding = pillPadding * scale_;
        label_->setFrame({padding, 0, std::max(0.0, size.width - 2 * padding), size.height});
    }

    void stateDidChange() override {
        Control::stateDidChange();
        label_->setAlpha(isHighlighted() ? 0.5F : 1);
        label_->setTextColor(isSelected() ? tintColor() : Color::label());
    }

    void tintColorDidChange() override {
        Control::tintColorDidChange();
        stateDidChange();
    }

    private:
    const double scale_;
    std::shared_ptr<Label> label_ = std::make_shared<Label>();
};

// Measured from UIKit in iOS 27.
constexpr lightmorph::Size calendarPanel{320, 332};
constexpr lightmorph::Size wheelsPanel{232, 204};
constexpr lightmorph::Size wheelsMargin{7, 16};
// A month's name and its year are wider than a time.
constexpr double monthPanelWidth = 264;

// The picker inside the popover, which on a Mac has an arrow.
class PopoverController final : public ViewController {
    public:
    std::shared_ptr<DatePicker> picker = std::make_shared<DatePicker>();
    std::function<void()> closed;

    void fit(bool panel) {
        const bool calendar = picker->style() == DatePickerStyle::Inline;
        if (panel) {
            margin_ = calendar ? lightmorph::Size{} : wheelsMargin;
            auto size = calendar ? calendarPanel : wheelsPanel;
            if (picker->mode() == DatePickerMode::YearAndMonth) {
                size.width = monthPanelWidth;
            }
            setPreferredContentSize(size);
            return;
        }
        margin_ = {calendar ? 16.0 : 0.0, 0};
        const double width = calendar ? 320 : 200;
        const auto size = picker->sizeThatFits({width, 0});
        setPreferredContentSize({width + 2 * margin_.width, size.height});
    }

    protected:
    void viewDidLoad() override {
        ViewController::viewDidLoad();
        view()->addSubview(picker);
    }

    void viewDidLayoutSubviews() override {
        const auto size = view()->bounds().size;
        picker->setFrame(
            {margin_.width,
             margin_.height,
             std::max(0.0, size.width - 2 * margin_.width),
             std::max(0.0, size.height - 2 * margin_.height)}
        );
    }

    void viewWillDisappear(bool animated) override {
        ViewController::viewWillDisappear(animated);
        if (closed) {
            closed();
        }
    }

    private:
    lightmorph::Size margin_;
};

class Compact final : public Element {
    public:
    Compact(const std::shared_ptr<DatePicker> &picker, bool onlyTime)
        : Element(picker), onlyTime_(onlyTime) {}

    void install() override {
        const auto mode = onlyTime_ ? DatePickerMode::Time : picker()->mode();
        if (mode != DatePickerMode::Time) {
            date_ = addPill(mode == DatePickerMode::YearAndMonth ? mode : DatePickerMode::Date);
        }
        if (mode == DatePickerMode::Time || mode == DatePickerMode::DateAndTime) {
            time_ = addPill(DatePickerMode::Time);
            time_->verticalPadding = timePadding;
            if (date_) {
                date_->verticalPadding = timePadding;
            }
        }
        update(false);
    }

    void update(bool animated) override {
        const auto owner = picker();
        if (!owner) {
            return;
        }
        const auto day = floor<days>(owner->date());
        const year_month_day date(day);
        const hh_mm_ss time(owner->date() - day);
        const auto &locale = owner->locale();
        if (date_) {
            date_->setText(
                owner->mode() == DatePickerMode::YearAndMonth
                    ? locale.monthAndYear(date.year() / date.month())
                    : locale.mediumDate(date)
            );
        }
        if (time_) {
            time_->setText(
                locale.time(static_cast<int>(time.hours().count()), static_cast<int>(time.minutes().count()))
            );
        }
        if (const auto opened = opened_.lock()) {
            opened->picker->setDate(owner->date(), animated);
        }
        owner->invalidateIntrinsicContentSize();
        setNeedsLayout();
    }

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override {
        lightmorph::Size result;
        for (const auto &pill : {date_, time_}) {
            if (pill) {
                const auto fitting = pill->sizeThatFits(size);
                result.width += fitting.width + (result.width > 0 ? pillSpacing : 0);
                result.height = std::max(result.height, fitting.height);
            }
        }
        return result;
    }

    protected:
    void layoutSubviews() override {
        const auto size = bounds().size;
        const bool rtl = effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
        double trailing = 0;
        for (const auto &pill : {time_, date_}) {
            if (pill) {
                const auto fitting = pill->sizeThatFits(size);
                pill->setFrame(
                    {rtl ? trailing : size.width - trailing - fitting.width,
                     (size.height - fitting.height) / 2,
                     fitting.width,
                     fitting.height}
                );
                trailing += fitting.width + pillSpacing;
            }
        }
    }

    private:
    std::shared_ptr<Pill> addPill(DatePickerMode mode) {
        auto pill = std::make_shared<Pill>(picker()->compactTextSize());
        pill->install();
        pill->addAction(
            [weak = weak_from_this(), mode](const std::shared_ptr<Control> &sender) {
                if (const auto self = std::static_pointer_cast<Compact>(weak.lock())) {
                    self->open(std::static_pointer_cast<Pill>(sender), mode);
                }
            },
            ControlEvent::TouchUpInside
        );
        addSubview(pill);
        return pill;
    }

    void open(const std::shared_ptr<Pill> &pill, DatePickerMode mode) {
        const auto owner = picker();
        std::shared_ptr<ViewController> presenter;
        for (auto next = nextResponder(); next && !presenter; next = next->nextResponder()) {
            presenter = std::dynamic_pointer_cast<ViewController>(next);
        }
        while (presenter && presenter->presentedViewController()) {
            presenter = presenter->presentedViewController();
        }
        if (!owner || !presenter || presenter->isTransitioning()) {
            return;
        }
        auto controller = std::make_shared<PopoverController>();
        const auto &inner = controller->picker;
        inner->setMode(mode);
        inner->setPreferredStyle(
            mode == DatePickerMode::Date ? DatePickerStyle::Inline : DatePickerStyle::Wheels
        );
        inner->setLocale(owner->locale());
        inner->setMinuteInterval(owner->minuteInterval());
        inner->setMinimumDate(owner->minimumDate());
        inner->setMaximumDate(owner->maximumDate());
        inner->setDate(owner->date());
        inner->addAction(
            [weak = weak_from_this()](const std::shared_ptr<Control> &sender) {
                if (const auto self = std::static_pointer_cast<Compact>(weak.lock())) {
                    self->change(static_cast<const DatePicker &>(*sender).date());
                    self->update(false);
                }
            },
            ControlEvent::ValueChanged
        );
        controller->closed = [weak = std::weak_ptr(pill)] {
            if (const auto shown = weak.lock()) {
                shown->setSelected(false);
            }
        };
        const bool panel = traitCollection().userInterfaceIdiom != UserInterfaceIdiom::Mac;
        if (panel) {
            setInPanel(*inner);
        }
        controller->fit(panel);
        controller->setModalPresentationStyle(PresentationStyle::Popover);
        const auto popover = controller->popoverPresentationController();
        popover->setSourceView(pill);
        popover->setPermittedArrowDirections(PopoverArrowDirection::Up | PopoverArrowDirection::Down);
        popover->setAdaptsToSheet(false);
        if (panel) {
            popover::openAsPanel(*popover);
        }
        opened_ = controller;
        pill->setSelected(true);
        presenter->present(controller);
    }

    bool onlyTime_;
    std::shared_ptr<Pill> date_;
    std::shared_ptr<Pill> time_;
    std::weak_ptr<PopoverController> opened_;
};
} // namespace

std::shared_ptr<Element> makeCompact(const std::shared_ptr<DatePicker> &picker, bool onlyTime) {
    auto element = std::make_shared<Compact>(picker, onlyTime);
    element->install();
    return element;
}
} // namespace morphglass::detail::datePicker
