//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/Widget/WidgetDemo.h"
#include "KitGallery/Darwin/KitGallery/Components/Dock/DockDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Stage/GalleryStage.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/GradientView/GradientView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/NotificationList/NotificationList.h"
#include "Morphglass/Views/SegmentedControl/SegmentedControl.h"
#include "Morphglass/Views/Widget/WidgetBoard.h"
#include <ctime>
#include <map>
#include <utility>

using namespace morphglass;
using namespace std::chrono_literals;

namespace {
using Clock = std::chrono::system_clock;

std::tm localTime(Clock::time_point date) {
    const auto time = Clock::to_time_t(date);
    std::tm result{};
#ifdef _WIN32
    localtime_s(&result, &time);
#else
    localtime_r(&time, &result);
#endif
    return result;
}

std::shared_ptr<Label>
addText(View &view, std::string text, double size, FontWeight weight, Color color, lightmorph::Rect frame) {
    const auto label = std::make_shared<Label>();
    label->setText(std::move(text));
    label->setFont(Font::systemFont(size, weight));
    label->setTextColor(std::move(color));
    label->setContentTransition(ContentTransition::numericText());
    label->setFrame(frame);
    view.addSubview(label);
    return label;
}

std::function<std::shared_ptr<View>(const WidgetContext &)>
gradient(lightmorph::Color top, lightmorph::Color bottom) {
    return [=](const WidgetContext &) {
        return GradientView::create(
            Gradient::linear({{Color(top), 0}, {Color(bottom), 1}}, {0.5, 0}, {0.5, 1})
        );
    };
}

// A new entry for each minute of the next hour.
Widget makeClock() {
    Widget result;
    result.kind = "clock";
    result.application = "Clock";
    result.name = "Digital";
    result.description = "The time, to the minute.";
    result.families = {WidgetFamily::Small, WidgetFamily::Medium};
    result.makeBackground = gradient({0.35F, 0.4F, 0.95F, 1}, {0.2F, 0.16F, 0.6F, 1});
    result.timeline = [](const WidgetContext &, const auto &answer) {
        WidgetTimeline timeline;
        const auto first = std::chrono::floor<std::chrono::minutes>(Clock::now());
        for (int minute = 0; minute < 60; ++minute) {
            const Clock::time_point date = first + minute * 1min;
            timeline.entries.push_back({date, [date](const WidgetContext &context) {
                                            const auto view = std::make_shared<View>();
                                            const auto time = localTime(date);
                                            const double width = context.size.width;
                                            char day[32];
                                            std::strftime(day, sizeof day, "%A %d", &time);
                                            addText(
                                                *view,
                                                day,
                                                13,
                                                FontWeight::Semibold,
                                                Color(lightmorph::Color{1, 1, 1, 0.7F}),
                                                {0, 0, width, 16}
                                            );
                                            char hour[8];
                                            std::strftime(hour, sizeof hour, "%H:%M", &time);
                                            const auto figure = addText(
                                                *view,
                                                hour,
                                                46,
                                                FontWeight::Light,
                                                Color::white(),
                                                {0, context.size.height - 54, width, 54}
                                            );
                                            setWidgetAccentable(*figure);
                                            return view;
                                        }});
        }
        answer(std::move(timeline));
    };
    return result;
}

std::shared_ptr<View> makeMonth(const WidgetContext &context, Clock::time_point date) {
    const auto view = std::make_shared<View>();
    const auto today = localTime(date);
    const std::chrono::year_month_day first{
        std::chrono::year(today.tm_year + 1900),
        std::chrono::month(unsigned(today.tm_mon + 1)),
        std::chrono::day(1)
    };
    const auto last = std::chrono::year_month_day_last(first.year(), first.month() / std::chrono::last);
    const auto start = std::chrono::weekday(std::chrono::sys_days(first)).c_encoding();
    char month[32];
    std::strftime(month, sizeof month, "%B", &today);
    const double column = context.size.width / 7;
    const double row = context.size.height / 7;
    const double text = std::min(column, row) * 0.58;
    addText(*view, month, text, FontWeight::Semibold, Color::systemRed(), {0, 0, context.size.width, row});
    for (unsigned day = 1; day <= unsigned(last.day()); ++day) {
        const unsigned cell = start + day - 1;
        const lightmorph::Point middle{(cell % 7 + 0.5) * column, (cell / 7 + 1.5) * row};
        const bool isToday = int(day) == today.tm_mday;
        if (isToday) {
            const double side = std::min(column, row);
            const auto circle = std::make_shared<View>();
            circle->setBackgroundColor(Color::systemRed());
            // In one white, a whole circle would hide the day.
            circle->setAlpha(context.renderingMode == WidgetRenderingMode::Accented ? 0.35 : 1);
            circle->layer()->setCornerRadius(side / 2);
            circle->setFrame({middle.x - side / 2, middle.y - side / 2, side, side});
            view->addSubview(circle);
        }
        const auto label = std::make_shared<Label>();
        label->setText(std::to_string(day));
        label->setFont(Font::systemFont(text, FontWeight::Medium));
        label->setTextAlignment(TextAlignment::Center);
        label->setTextColor(
            isToday                          ? Color::white()
            : cell % 7 == 0 || cell % 7 == 6 ? Color::secondaryLabel()
                                             : Color::label()
        );
        label->setFrame({middle.x - column / 2, middle.y - row / 2, column, row});
        view->addSubview(label);
    }
    return view;
}

Widget makeCalendar() {
    Widget result;
    result.kind = "month";
    result.application = "Calendar";
    result.name = "Month";
    result.description = "The days of this month.";
    result.families = {WidgetFamily::Small, WidgetFamily::Large};
    result.timeline = [](const WidgetContext &, const auto &answer) {
        const auto now = Clock::now();
        answer(
            {.entries = {{now, [now](const WidgetContext &context) { return makeMonth(context, now); }}},
             .reloadDate = now + 1h}
        );
    };
    return result;
}

// Its button changes what it shows.
Widget makeWater(const std::shared_ptr<int> &glasses, std::function<void()> changes) {
    Widget result;
    result.kind = "water";
    result.application = "Health";
    result.name = "Water";
    result.description = "Count the glasses of today.";
    result.families = {WidgetFamily::Small, WidgetFamily::Medium};
    result.makeBackground = gradient({0.25F, 0.75F, 0.95F, 1}, {0.05F, 0.45F, 0.85F, 1});
    result.timeline = [glasses, changes = std::move(changes)](const WidgetContext &, const auto &answer) {
        const auto make = [glasses, changes](const WidgetContext &context) {
            const auto view = std::make_shared<View>();
            const auto [width, height] = context.size;
            addText(*view, "Glasses", 13, FontWeight::Semibold, Color::white(), {0, 0, width, 16});
            addText(
                *view, std::to_string(*glasses), 46, FontWeight::Bold, Color::white(), {0, 22, width, 54}
            );
            ButtonConfiguration configuration;
            configuration.style = ButtonConfiguration::Style::Filled;
            configuration.cornerRadius = ButtonConfiguration::capsule;
            configuration.title = "Add";
            configuration.titleFont = Font::systemFont(13, FontWeight::Semibold);
            configuration.contentInsets = {};
            configuration.backgroundColor = Color(lightmorph::Color{1, 1, 1, 0.25F});
            configuration.foregroundColor = Color::white();
            const auto button = std::make_shared<Button>(ButtonType::System);
            button->setConfiguration(configuration);
            button->setFrame({0, height - 28, 72, 28});
            button->addAction(
                [glasses, changes](const auto &) {
                    ++*glasses;
                    changes();
                },
                ControlEvent::TouchUpInside
            );
            view->addSubview(button);
            return view;
        };
        answer({.entries = {{Clock::now(), make}}, .reloads = false});
    };
    return result;
}

// Its color is chosen for each one.
Widget makeNote(const std::shared_ptr<std::map<std::string, size_t>> &colors) {
    static constexpr lightmorph::Color papers[]{
        {1, 0.85F, 0.35F, 1}, {0.65F, 0.9F, 0.55F, 1}, {1, 0.7F, 0.75F, 1}
    };
    Widget result;
    result.kind = "note";
    result.application = "Notes";
    result.name = "Note";
    result.description = "A note, on the paper that you choose.";
    result.families = {WidgetFamily::Small, WidgetFamily::Medium};
    result.hasMargins = false;
    result.timeline = [colors](const WidgetContext &, const auto &answer) {
        answer(
            {.entries =
                 {{Clock::now(),
                   [colors](const WidgetContext &context) {
                       const auto view = std::make_shared<View>();
                       if (context.renderingMode == WidgetRenderingMode::FullColor) {
                           view->setBackgroundColor(Color(papers[(*colors)[context.identifier]]));
                       }
                       addText(
                           *view,
                           "Buy milk",
                           15,
                           FontWeight::Semibold,
                           Color(lightmorph::Color{0, 0, 0, 0.8F}),
                           {18, 18, context.size.width - 36, 20}
                       );
                       return view;
                   }}},
             .reloads = false}
        );
    };
    result.makeConfiguration = [colors](const std::string &identifier) -> std::shared_ptr<View> {
        const auto choice = std::make_shared<SegmentedControl>();
        choice->setSegments({{.title = "Yellow"}, {.title = "Green"}, {.title = "Pink"}});
        choice->setSelectedSegmentIndex((*colors)[identifier]);
        choice->addAction(
            [colors, identifier, weak = std::weak_ptr(choice)](const auto &) {
                if (const auto choice = weak.lock()) {
                    (*colors)[identifier] = choice->selectedSegmentIndex().value_or(0);
                }
            },
            ControlEvent::ValueChanged
        );
        return choice;
    };
    return result;
}

NotificationItem makeNotification(int number, std::chrono::minutes ago) {
    static const auto mail = makeAppIcon("envelope.fill", {0.35, 0.78, 1, 1}, {0.05, 0.45, 0.95, 1});
    static const auto calendar = makeAppIcon("calendar", {1, 0.45, 0.4, 1}, {0.9, 0.2, 0.2, 1});
    const bool isMail = number % 3 != 0;
    return {
        .identifier = std::to_string(number),
        .group = isMail ? "mail" : "calendar",
        .groupTitle = isMail ? "Mail" : "Calendar",
        .icon = isMail ? mail : calendar,
        .title = isMail ? "Ana" : "Lunch",
        .body = isMail ? "The photos of the coast are ready. Do you want them all, or only the best ones?"
                       : "In half an hour, at the harbor.",
        .date = Clock::now() - ago,
        .actions = isMail ? Menu::create(
                                {Action::create("Reply", [](const auto &) {}),
                                 Action::create("Mark as Read", [](const auto &) {})}
                            )
                          : nullptr
    };
}

// Fills the stage, and puts its first widgets in place once it has a size.
class Desktop final : public View, public NotificationListDelegate {
    public:
    void install(bool isDimmed, bool showsCenter) {
        const auto weak = weak_from_this();
        board_ = WidgetBoard::create(
            {makeClock(),
             makeCalendar(),
             makeNote(std::make_shared<std::map<std::string, size_t>>()),
             makeWater(std::make_shared<int>(3), [weak] {
                 if (const auto self = std::static_pointer_cast<Desktop>(weak.lock())) {
                     self->board_->reloadWidgets("water");
                 }
             })}
        );
        board_->setSuggestions(
            {{"clock", WidgetFamily::Small}, {"water", WidgetFamily::Small}, {"month", WidgetFamily::Large}}
        );
        board_->setDimmed(isDimmed);
        if (showsCenter) {
            board_->setCenterWidgets(
                {{"first", "clock", WidgetFamily::Small, {}},
                 {"second", "note", WidgetFamily::Small, {}},
                 {"third", "water", WidgetFamily::Medium, {}}}
            );
            board_->showCenter();
        }
        addSubview(board_);
        if (!showsCenter) {
            return;
        }
        const auto delegate = std::static_pointer_cast<Desktop>(shared_from_this());
        banners_ = NotificationList::create({}, NotificationListStyle::Banners);
        for (const auto &list : {board_->notifications(), banners_}) {
            list->setDelegate(delegate);
        }
        std::vector<NotificationItem> items;
        for (int number = 1; number < next_; ++number) {
            items.push_back(makeNotification(number, 3min * number));
        }
        board_->notifications()->setItems(std::move(items));
        addSubview(banners_);
        const auto add = [&](const char *title, void (Desktop::*perform)()) {
            auto configuration = ButtonConfiguration::glass();
            configuration.title = title;
            const auto button = std::make_shared<Button>(ButtonType::System);
            button->setConfiguration(configuration);
            button->addAction(
                [weak, perform](const auto &) {
                    if (const auto self = std::static_pointer_cast<Desktop>(weak.lock())) {
                        (self.get()->*perform)();
                    }
                },
                ControlEvent::TouchUpInside
            );
            addSubview(button);
            buttons_.push_back(button);
        };
        add("Notify", &Desktop::notify);
        add("Notification Center", &Desktop::showCenter);
    }

    void notificationListDidSelect(NotificationList &list, const NotificationItem &item) override {
        list.removeItems({item.identifier});
    }

    void notificationListDidHide(NotificationList &, const NotificationItem &item) override {
        keep({item});
    }

    protected:
    void layoutSubviews() override {
        // Under the control that chooses the pane.
        const double top = safeAreaInsets().top + 48;
        board_->setFrame({0, top, bounds().size.width, bounds().size.height - top});
        if (board_->placements().empty() && !std::exchange(isFilled_, bounds().size.width > 0)) {
            board_->addWidget("clock", WidgetFamily::Small);
            board_->addWidget("month", WidgetFamily::Small);
            board_->addWidget(board_->showsCenter() ? "note" : "water", WidgetFamily::Medium);
        }
        if (banners_) {
            banners_->setFrame(
                {bounds().size.width - NotificationList::width - 16,
                 top + 16,
                 NotificationList::width,
                 banners_->sizeThatFits({}).height}
            );
        }
        const auto safe = safeAreaInsets();
        double left = safe.left + 16;
        for (const auto &button : buttons_) {
            const auto size = button->sizeThatFits({});
            button->setFrame(
                {left, bounds().size.height - safe.bottom - 16 - size.height, size.width, size.height}
            );
            left += size.width + 8;
        }
    }

    private:
    void keep(const std::vector<NotificationItem> &items) {
        auto all = board_->notifications()->items();
        all.insert(all.end(), items.begin(), items.end());
        board_->notifications()->setItems(std::move(all));
    }

    void notify() {
        const auto item = makeNotification(next_++, 0min);
        if (board_->showsCenter()) {
            keep({item});
            return;
        }
        auto items = banners_->items();
        items.push_back(item);
        banners_->setItems(std::move(items));
        setNeedsLayout();
    }

    void showCenter() {
        // What was still a banner goes to the center.
        keep(banners_->items());
        banners_->setItems({});
        board_->showCenter();
    }

    std::shared_ptr<WidgetBoard> board_;
    std::shared_ptr<NotificationList> banners_;
    std::vector<std::shared_ptr<Button>> buttons_;
    int next_ = 5;
    bool isFilled_ = false;
};

GalleryStagePane pane(const char *title, const char *caption, bool isDimmed, bool showsCenter = false) {
    const auto desktop = std::make_shared<Desktop>();
    desktop->install(isDimmed, showsCenter);
    return {
        .title = title,
        .content = desktop,
        .photograph = GalleryWallpaper::Coast,
        .caption = makeStageCaption(caption)
    };
}
} // namespace

std::shared_ptr<ViewController> makeWidgetDemo() {
    return makeGalleryStage(
        {pane("Desktop", "Drag a widget to move it, and press the other button to edit them", false),
         pane("Behind Windows", "They step back while an app is in use", true),
         pane(
             "Notification Center",
             "Press a group to spread it, and beside the center to put it away",
             false,
             true
         )}
    );
}
