//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "UiUi/Controllers/ActivityViewController/ActivityViewController.h"
#include "UiUi/Application/Application.h"
#include "UiUi/Application/Pasteboard.h"
#include "UiUi/Controllers/Presentation/PopoverPresentationController.h"
#include "UiUi/Controllers/Presentation/SheetPresentationController.h"
#include "UiUi/Views/Button/Button.h"
#include "UiUi/Views/ImageView/ImageView.h"
#include "UiUi/Views/Label/Label.h"
#include "UiUi/Views/ScrollView/ScrollView.h"
#include <algorithm>

namespace uiui {
const std::string Activity::copyIdentifier = "uiui.activity.copy";
const std::string Activity::openIdentifier = "uiui.activity.open";
const std::string Activity::mailIdentifier = "uiui.activity.mail";

namespace {
constexpr double defaultWidth = 375;
constexpr double margin = 20;
constexpr double previewSide = 44;
constexpr double headerHeight = 76;
constexpr double closeSide = 44;
constexpr double iconSide = 60;
constexpr double appRadius = 14;
constexpr double appWidth = 76;
constexpr double labelGap = 8;
constexpr double labelHeight = 30;
constexpr double cellHeight = iconSide + labelGap + labelHeight;
constexpr double rowGap = 16;
constexpr size_t columns = 4;

std::string textOf(const std::vector<SharedItem> &items) {
    std::string text;
    for (const auto &item : items) {
        for (const auto &part : {item.text, item.url}) {
            if (!part.empty()) {
                text += (text.empty() ? "" : "\n") + part;
            }
        }
    }
    return text;
}

std::string firstURL(const std::vector<SharedItem> &items) {
    const auto found = std::ranges::find_if(items, [](const auto &item) { return !item.url.empty(); });
    return found == items.end() ? std::string() : found->url;
}

std::string percentEncoded(std::string_view text) {
    static constexpr char digits[] = "0123456789ABCDEF";
    std::string result;
    for (const char letter : text) {
        const auto byte = static_cast<unsigned char>(letter);
        const bool plain = (byte >= '0' && byte <= '9') || (byte >= 'A' && byte <= 'Z') ||
                           (byte >= 'a' && byte <= 'z') || byte == '-' || byte == '.' || byte == '_' ||
                           byte == '~';
        if (plain) {
            result += letter;
        } else {
            result += {'%', digits[byte >> 4], digits[byte & 15]};
        }
    }
    return result;
}

std::string hostOf(const std::string &url) {
    const auto scheme = url.find("://");
    const auto start = scheme == std::string::npos ? 0 : scheme + 3;
    return url.substr(start, url.find_first_of("/?#", start) - start);
}

std::vector<Activity> standardActivities() {
    const auto hasText = [](const Activity::Items &items) { return !textOf(items).empty(); };
    return {
        {.identifier = Activity::copyIdentifier,
         .title = "Copy",
         .image = Image::systemNamed("doc.on.doc"),
         .perform = [](const auto &items) { Pasteboard::general().setString(textOf(items)); },
         .canPerform = hasText},
        {.identifier = Activity::openIdentifier,
         .title = "Open in Browser",
         .image = Image::systemNamed("globe"),
         .perform = [](const auto &items) { Application::openURL(firstURL(items)); },
         .canPerform = [](const auto &items) { return !firstURL(items).empty(); }},
        {.identifier = Activity::mailIdentifier,
         .title = "Mail",
         .image = Image::systemNamed("envelope"),
         .perform =
             [](const auto &items) {
                 Application::openURL(
                     "mailto:?subject=" + percentEncoded(items.front().text) +
                     "&body=" + percentEncoded(textOf(items))
                 );
             },
         .canPerform = hasText}
    };
}

// An icon over a title.
class ActivityCell final : public Control {
    public:
    static std::shared_ptr<ActivityCell> create(const Activity &activity) {
        auto cell = std::make_shared<ActivityCell>();
        cell->install(activity);
        return cell;
    }

    void install(const Activity &activity) {
        const bool app = activity.category == Activity::Category::Share;
        icon_ = std::make_shared<View>();
        icon_->setUserInteractionEnabled(false);
        icon_->setClipsToBounds(true);
        icon_->layer()->setCornerRadius(app ? appRadius : iconSide / 2);
        icon_->setBackgroundColor(
            activity.color.value_or(app ? Color::clear() : Color::tertiarySystemFill())
        );
        addSubview(icon_);
        image_ = std::make_shared<ImageView>();
        fills_ = app && !activity.color;
        image_->setImage(
            activity.image && !fills_
                ? activity.image->withConfiguration(ImageSymbolConfiguration::withPointSize(24))
                : activity.image
        );
        image_->setTintColor(activity.color ? Color::white() : Color::label());
        icon_->addSubview(image_);
        label_ = std::make_shared<Label>();
        label_->setText(activity.title);
        label_->setFont(Font::systemFont(11));
        label_->setTextAlignment(TextAlignment::Center);
        label_->setNumberOfLines(2);
        addSubview(label_);
    }

    ipr::Size sizeThatFits(ipr::Size size) const override {
        return {size.width, cellHeight};
    }

    protected:
    void layoutSubviews() override {
        Control::layoutSubviews();
        const double width = bounds().size.width;
        icon_->setFrame({(width - iconSide) / 2, 0, iconSide, iconSide});
        const auto size = fills_ ? ipr::Size{iconSide, iconSide} : image_->sizeThatFits({iconSide, iconSide});
        image_->setFrame(
            {(iconSide - size.width) / 2, (iconSide - size.height) / 2, size.width, size.height}
        );
        const auto text = label_->sizeThatFits({width, 0});
        label_->setFrame({0, iconSide + labelGap, width, std::min(text.height, labelHeight)});
    }

    void stateDidChange() override {
        Control::stateDidChange();
        icon_->setAlpha(isHighlighted() ? 0.5 : 1);
    }

    ControlEvent controlEventsForActionTriggered() const override {
        return ControlEvent::TouchUpInside;
    }

    private:
    std::shared_ptr<View> icon_;
    std::shared_ptr<ImageView> image_;
    std::shared_ptr<Label> label_;
    bool fills_ = false;
};
} // namespace

ActivityViewController::ActivityViewController(
    std::vector<SharedItem> items, std::vector<Activity> activities
)
    : items_(std::move(items)), activities_(std::move(activities)) {
    std::ranges::move(standardActivities(), std::back_inserter(activities_));
    const bool hasApps = !available(Activity::Category::Share).empty();
    setPreferredContentSize(
        {defaultWidth, headerHeight + 1 + (hasApps ? 2 : 1) * (rowGap + cellHeight) + margin}
    );
}

ActivityViewController::~ActivityViewController() = default;

std::vector<Activity> ActivityViewController::available(Activity::Category category) const {
    std::vector<Activity> result;
    std::ranges::copy_if(activities_, std::back_inserter(result), [&](const Activity &activity) {
        return activity.category == category &&
               std::ranges::find(excluded_, activity.identifier) == excluded_.end() && !items_.empty() &&
               (!activity.canPerform || activity.canPerform(items_));
    });
    return result;
}

std::shared_ptr<Control> ActivityViewController::makeCell(const Activity &activity) {
    auto cell = ActivityCell::create(activity);
    const auto weak = std::weak_ptr(std::static_pointer_cast<ActivityViewController>(shared_from_this()));
    cell->setAction([weak, activity](const auto &) {
        if (const auto self = weak.lock()) {
            self->finish(activity);
        }
    });
    return cell;
}

void ActivityViewController::viewDidLoad() {
    ViewController::viewDidLoad();
    const auto weak = std::weak_ptr(std::static_pointer_cast<ActivityViewController>(shared_from_this()));
    scroll_ = std::make_shared<ScrollView>();
    view()->addSubview(scroll_);

    const auto item = items_.empty() ? SharedItem() : items_.front();
    preview_ = std::make_shared<View>();
    preview_->setClipsToBounds(true);
    preview_->layer()->setCornerRadius(10);
    preview_->setBackgroundColor(Color::tertiarySystemFill());
    previewImage_ = std::make_shared<ImageView>();
    previewImage_->setImage(
        item.image ? item.image
                   : Image::systemNamed(
                         item.url.empty() ? "textformat" : "link", ImageSymbolConfiguration::withPointSize(20)
                     )
    );
    previewImage_->setContentGravity(
        item.image ? ipr::ContentGravity::ResizeAspectFill : ipr::ContentGravity::Center
    );
    previewImage_->setTintColor(Color::secondaryLabel());
    preview_->addSubview(previewImage_);
    title_ = std::make_shared<Label>();
    title_->setText(item.text.empty() ? hostOf(item.url) : item.text);
    title_->setFont(Font::systemFont(15, FontWeight::Semibold));
    subtitle_ = std::make_shared<Label>();
    subtitle_->setText(
        items_.size() > 1   ? std::to_string(items_.size()) + " Items"
        : item.url.empty()  ? std::string()
        : item.text.empty() ? item.url
                            : hostOf(item.url)
    );
    subtitle_->setFont(Font::systemFont(13));
    subtitle_->setTextColor(Color::secondaryLabel());

    auto close = std::make_shared<Button>(ButtonType::System);
    auto cross = ButtonConfiguration::glass();
    cross.image =
        Image::systemNamed("xmark", ImageSymbolConfiguration::withPointSize(17, ImageSymbolWeight::Medium));
    cross.foregroundColor = Color::label();
    cross.contentInsets = {};
    close->setConfiguration(std::move(cross));
    close->setAction([weak](const auto &) {
        if (const auto self = weak.lock()) {
            self->dismiss();
        }
    });
    close_ = close;
    line_ = std::make_shared<View>();
    line_->setBackgroundColor(Color::separator());
    for (const std::shared_ptr<View> &shown :
         std::initializer_list<std::shared_ptr<View>>{preview_, title_, subtitle_, close_, line_}) {
        scroll_->addSubview(shown);
    }

    apps_ = std::make_shared<ScrollView>();
    apps_->setShowsHorizontalScrollIndicator(false);
    scroll_->addSubview(apps_);
    for (const auto &activity : available(Activity::Category::Share)) {
        appCells_.push_back(makeCell(activity));
        apps_->addSubview(appCells_.back());
    }
    const auto actions = available(Activity::Category::Action);
    for (const auto &activity : actions) {
        actionCells_.push_back(makeCell(activity));
        scroll_->addSubview(actionCells_.back());
    }
    if (actions.size() > columns) {
        more_ = ActivityCell::create({.title = "View More", .image = Image::systemNamed("chevron.down")});
        more_->setAction([weak](const auto &) {
            if (const auto self = weak.lock()) {
                self->showAll();
            }
        });
        scroll_->addSubview(more_);
    }
    for (size_t index = columns - 1; more_ && index < actionCells_.size(); ++index) {
        actionCells_[index]->setAlpha(0);
        actionCells_[index]->setUserInteractionEnabled(false);
    }
}

double ActivityViewController::layoutContent(double width) {
    const double closeX = width - margin - closeSide;
    preview_->setFrame({margin, (headerHeight - previewSide) / 2, previewSide, previewSide});
    previewImage_->setFrame({0, 0, previewSide, previewSide});
    const double textX = margin + previewSide + 12;
    const double textWidth = std::max(0.0, closeX - 12 - textX);
    const double titleHeight = title_->sizeThatFits({textWidth, 0}).height;
    const double subtitleHeight =
        subtitle_->text().empty() ? 0 : subtitle_->sizeThatFits({textWidth, 0}).height;
    const double textY = (headerHeight - titleHeight - subtitleHeight) / 2;
    title_->setFrame({textX, textY, textWidth, titleHeight});
    subtitle_->setFrame({textX, textY + titleHeight, textWidth, subtitleHeight});
    close_->setFrame({closeX, (headerHeight - closeSide) / 2, closeSide, closeSide});
    line_->setFrame({0, headerHeight, width, 1 / std::max(1.0, traitCollection().displayScale)});
    double y = headerHeight + rowGap;
    if (!appCells_.empty()) {
        apps_->setFrame({0, y, width, cellHeight});
        const double inset = margin - (appWidth - iconSide) / 2;
        double x = inset;
        for (const auto &cell : appCells_) {
            cell->setFrame({x, 0, appWidth, cellHeight});
            x += appWidth;
        }
        apps_->setContentSize({x + inset, cellHeight});
        y += cellHeight + rowGap;
    }
    const double column = (width - margin * 2) / columns;
    const auto place = [&](const std::shared_ptr<Control> &cell, size_t index) {
        cell->setFrame(
            {margin + column * static_cast<double>(index % columns),
             y + (cellHeight + rowGap) * static_cast<double>(index / columns),
             column,
             cellHeight}
        );
    };
    for (size_t index = 0; index < actionCells_.size(); ++index) {
        // The hidden ones come out from under the button that shows them.
        place(actionCells_[index], showsAll_ || !more_ ? index : std::min(index, columns - 1));
    }
    if (more_) {
        place(more_, columns - 1);
    }
    const size_t shown = showsAll_ || !more_ ? actionCells_.size() : columns;
    return y + (cellHeight + rowGap) * static_cast<double>((shown + columns - 1) / columns) - rowGap + margin;
}

void ActivityViewController::viewDidLayoutSubviews() {
    ViewController::viewDidLayoutSubviews();
    const auto size = view()->bounds().size;
    scroll_->setFrame({0, 0, size.width, size.height});
    scroll_->setContentSize({size.width, layoutContent(size.width)});
}

void ActivityViewController::showAll() {
    showsAll_ = true;
    View::animateSpring(0.4, 0, 0, 0, {}, [this] {
        more_->setAlpha(0);
        more_->setUserInteractionEnabled(false);
        for (const auto &cell : actionCells_) {
            cell->setAlpha(1);
            cell->setUserInteractionEnabled(true);
        }
        view()->setNeedsLayout();
        view()->layoutIfNeeded();
    });
}

void ActivityViewController::finish(const Activity &activity) {
    if (std::exchange(completed_, true)) {
        return;
    }
    if (activity.perform) {
        activity.perform(items_);
    }
    dismiss(true, [handler = completion_, identifier = activity.identifier](bool) {
        if (handler) {
            handler(identifier);
        }
    });
}

void ActivityViewController::viewDidDisappear(bool animated) {
    ViewController::viewDidDisappear(animated);
    if (!std::exchange(completed_, true) && completion_) {
        completion_(std::nullopt);
    }
}

void ActivityViewController::presentFromView(
    const std::shared_ptr<ActivityViewController> &controller, View &source
) {
    std::shared_ptr<ViewController> presenter;
    for (std::shared_ptr<Responder> next = source.shared_from_this(); next && !presenter;
         next = next->nextResponder()) {
        presenter = std::dynamic_pointer_cast<ViewController>(next);
    }
    while (presenter && presenter->presentedViewController()) {
        presenter = presenter->presentedViewController();
    }
    if (!presenter || presenter->isTransitioning()) {
        return;
    }
    controller->setModalPresentationStyle(PresentationStyle::Popover);
    const auto popover = controller->popoverPresentationController();
    popover->setSourceView(std::static_pointer_cast<View>(source.shared_from_this()));
    popover->setSheetConfiguration([](SheetPresentationController &sheet) {
        sheet.setDetents(
            {SheetPresentationController::Detent::medium(), SheetPresentationController::Detent::large()}
        );
        sheet.setPrefersGrabberVisible(true);
    });
    presenter->present(controller);
}
} // namespace uiui
