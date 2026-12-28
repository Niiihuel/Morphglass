//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Controllers/ActivityViewController/ActivityViewController.h"
#include "Morphglass/Application/Application.h"
#include "Morphglass/Application/Pasteboard.h"
#include "Morphglass/Controllers/Presentation/PopoverPresentationController.h"
#include "Morphglass/Controllers/Presentation/SheetPresentationController.h"
#include "Morphglass/Text/Localization/Localization.h"
#include "Morphglass/Views/Control/Control.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include <algorithm>

namespace morphglass {
const std::string Activity::copyIdentifier = "morphglass.activity.copy";
const std::string Activity::openIdentifier = "morphglass.activity.open";
const std::string Activity::mailIdentifier = "morphglass.activity.mail";

namespace {
constexpr double defaultWidth = 375;
// Measured from the share sheet of iOS 27.
constexpr double margin = 28;
constexpr double previewSide = 64;
constexpr double iconSide = 66;
constexpr double appLabelGap = 8;
constexpr double actionLabelGap = 6;
constexpr double labelSpacing = 4;
constexpr double rowGap = 16;
constexpr size_t columns = 4;
// On each side of a sheet that floats. What it shows is as large as in a popover, so it makes up for the
// sheet's scale.
constexpr double sheetInset = 8;

double tileRadius(double side) {
    return side * 0.2237;
}

// White in the dark too, over a soft shadow.
std::shared_ptr<View> makeTile(double side) {
    auto tile = std::make_shared<View>();
    tile->setUserInteractionEnabled(false);
    const auto &layer = tile->layer();
    layer->setCornerRadius(tileRadius(side));
    layer->setCornerCurve(lightmorph::CornerCurve::Continuous);
    layer->setShadowPathIsBounds(true);
    layer->setShadowColor(lightmorph::Color{0, 0, 0, 1});
    layer->setShadowRadius(5);
    layer->setShadowOpacity(0.056f);
    return tile;
}

Color actionFill() {
    return Color::dynamic([](const TraitCollection &traits) {
        return traits.userInterfaceStyle == UserInterfaceStyle::Dark ? Color(1, 1, 1, 0.134)
                                                                     : Color(0, 0, 0, 0.075);
    });
}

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
         .title = Localization::text("Copy"),
         .image = Image::systemNamed("doc.on.doc"),
         .perform = [](const auto &items) { Pasteboard::general().setString(textOf(items)); },
         .canPerform = hasText},
        {.identifier = Activity::openIdentifier,
         .title = Localization::text("Open in Browser"),
         .image = Image::systemNamed("safari"),
         .perform = [](const auto &items) { Application::openURL(firstURL(items)); },
         .canPerform = [](const auto &items) { return !firstURL(items).empty(); }},
        {.identifier = Activity::mailIdentifier,
         .title = Localization::text("Mail"),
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
        app_ = activity.category == Activity::Category::Share;
        if (app_) {
            icon_ = makeTile(iconSide);
        } else {
            icon_ = std::make_shared<View>();
            icon_->setUserInteractionEnabled(false);
            icon_->layer()->setCornerRadius(iconSide / 2);
        }
        icon_->setBackgroundColor(activity.color.value_or(app_ ? Color::white() : actionFill()));
        addSubview(icon_);
        image_ = std::make_shared<ImageView>();
        fills_ = app_ && !activity.color;
        if (fills_) {
            image_->setClipsToBounds(true);
            image_->layer()->setCornerRadius(tileRadius(iconSide));
            image_->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
        }
        image_->setImage(
            activity.image && !fills_
                ? activity.image->withConfiguration(ImageSymbolConfiguration::withPointSize(symbolSize))
                : activity.image
        );
        image_->setTintColor(activity.color ? Color::white() : Color::label());
        icon_->addSubview(image_);
        label_ = std::make_shared<Label>();
        label_->setText(activity.title);
        label_->setFont(Font::systemFont(12));
        label_->setTextAlignment(TextAlignment::Center);
        label_->setNumberOfLines(2);
        addSubview(label_);
    }

    // Of an action.
    static double heightWithOneLine() {
        return iconSide + actionLabelGap + Font::systemFont(12).lineHeight();
    }

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override {
        return {size.width, iconSide + labelGap() + label_->sizeThatFits({textWidth(size.width), 0}).height};
    }

    protected:
    void layoutSubviews() override {
        Control::layoutSubviews();
        const double width = bounds().size.width;
        icon_->setFrame({(width - iconSide) / 2, 0, iconSide, iconSide});
        const auto size =
            fills_ ? lightmorph::Size{iconSide, iconSide} : image_->sizeThatFits({iconSide, iconSide});
        image_->setFrame(
            {(iconSide - size.width) / 2, (iconSide - size.height) / 2, size.width, size.height}
        );
        const double text = textWidth(width);
        label_->setFrame(
            {labelSpacing / 2, iconSide + labelGap(), text, label_->sizeThatFits({text, 0}).height}
        );
    }

    void stateDidChange() override {
        Control::stateDidChange();
        icon_->setAlpha(isHighlighted() ? 0.5 : 1);
    }

    ControlEvent controlEventsForActionTriggered() const override {
        return ControlEvent::TouchUpInside;
    }

    private:
    static constexpr double symbolSize = 28;

    static double textWidth(double width) {
        return std::max(0.0, width - labelSpacing);
    }

    double labelGap() const {
        return app_ ? appLabelGap : actionLabelGap;
    }

    bool app_ = false;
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
    preview_ = makeTile(previewSide);
    preview_->setBackgroundColor(Color::white());
    previewImage_ = std::make_shared<ImageView>();
    previewImage_->setImage(
        item.image ? item.image
                   : Image::systemNamed(
                         item.url.empty() ? "character.cursor.ibeam" : "safari",
                         ImageSymbolConfiguration::withPointSize(28)
                     )
    );
    previewImage_->setContentGravity(
        item.image ? lightmorph::ContentGravity::ResizeAspectFill : lightmorph::ContentGravity::Center
    );
    previewImage_->setTintColor(Color(0.541, 0.541, 0.557, 1));
    previewImage_->setClipsToBounds(true);
    previewImage_->layer()->setCornerRadius(tileRadius(previewSide));
    previewImage_->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
    preview_->addSubview(previewImage_);
    title_ = std::make_shared<Label>();
    title_->setText(item.text.empty() ? hostOf(item.url) : item.text);
    // Only a title of something else stands out: a text, or the address of a link without one, is its
    // preview.
    const bool titled = !item.text.empty() && (!item.url.empty() || item.image);
    title_->setFont(Font::systemFont(15, titled ? FontWeight::Semibold : FontWeight::Regular));
    if (!titled) {
        title_->setTextColor(Color::secondaryLabel());
        title_->setAdjustsFontSizeToFitWidth(true);
        title_->setMinimumScaleFactor(0.85);
    }
    subtitle_ = std::make_shared<Label>();
    subtitle_->setText(
        items_.size() > 1 ? Localization::text("%1 Items", {std::to_string(items_.size())})
        : item.url.empty() || item.text.empty() ? std::string()
                                                : hostOf(item.url)
    );
    subtitle_->setFont(Font::systemFont(15));
    subtitle_->setTextColor(Color::secondaryLabel());
    // The preview is drawn as anywhere else, not within the glass.
    TraitCollection plain;
    plain.vibrancy = UserInterfaceVibrancy::None;
    title_->setTraitOverrides(plain);
    subtitle_->setTraitOverrides(plain);

    for (auto &line : lines_) {
        line = std::make_shared<View>();
        line->setBackgroundColor(Color::separator());
        scroll_->addSubview(line);
    }
    for (const std::shared_ptr<View> &shown :
         std::initializer_list<std::shared_ptr<View>>{preview_, title_, subtitle_}) {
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
        more_ = ActivityCell::create(
            {.title = Localization::text("View More"), .image = Image::systemNamed("chevron.down")}
        );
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
    updatePreferredSize();
}

double ActivityViewController::layoutContent(double width) {
    const double contentWidth = std::max(0.0, width - margin * 2);
    preview_->setFrame({margin, margin, previewSide, previewSide});
    previewImage_->setFrame({0, 0, previewSide, previewSide});
    const double textX = margin + previewSide + 15;
    const double textWidth = std::max(0.0, width - margin - textX);
    const double titleHeight = title_->sizeThatFits({textWidth, 0}).height;
    const double subtitleHeight =
        subtitle_->text().empty() ? 0 : subtitle_->sizeThatFits({textWidth, 0}).height;
    const double textY = margin + (previewSide - titleHeight - subtitleHeight) / 2;
    title_->setFrame({textX, textY, textWidth, titleHeight});
    subtitle_->setFrame({textX, textY + titleHeight, textWidth, subtitleHeight});

    // The icons of a row go from one margin to the other, with their titles centered below.
    const double pitch = std::max(iconSide, (contentWidth - iconSide) / (columns - 1));
    const double start = margin - (pitch - iconSide) / 2;
    const auto heightOf = [&](const auto &cells) {
        double height = 0;
        for (const auto &cell : cells) {
            height = std::max(height, cell->sizeThatFits({pitch, 0}).height);
        }
        return height;
    };
    double y = margin + previewSide + rowGap;
    lines_[0]->setFrame({margin, y, contentWidth, 1});
    lines_[1]->setHidden(appCells_.empty());
    if (!appCells_.empty()) {
        y += rowGap;
        const double height = heightOf(appCells_);
        // Their shadows show around them.
        apps_->setFrame({0, y - rowGap / 2, width, height + rowGap});
        double x = start;
        for (const auto &cell : appCells_) {
            cell->setFrame({x, rowGap / 2, pitch, height});
            x += pitch;
        }
        apps_->setContentSize({x + start, height + rowGap});
        y += std::ceil(height) + rowGap;
        lines_[1]->setFrame({margin, y, contentWidth, 1});
    }
    y += 1 + rowGap;
    const double height = heightOf(actionCells_);
    const auto place = [&](const std::shared_ptr<Control> &cell, size_t index) {
        cell->setFrame(
            {start + pitch * static_cast<double>(index % columns),
             y + (height + rowGap) * static_cast<double>(index / columns),
             pitch,
             height}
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
    // The second line of a title reaches into the margin below the sheet's content.
    const double below = inSheet_ && height > 0 ? height - ActivityCell::heightWithOneLine() : 0;
    return y + (height + rowGap) * static_cast<double>((shown + columns - 1) / columns) - rowGap - below;
}

double ActivityViewController::contentScale() {
    const double width = isViewLoaded() ? view()->bounds().size.width : 0;
    return inSheet_ && width > 2 * sheetInset ? width / (width - 2 * sheetInset) : 1;
}

void ActivityViewController::updatePreferredSize() {
    const double width = view()->bounds().size.width / contentScale();
    contentHeight_ = layoutContent(width > 0 ? width : defaultWidth);
    setPreferredContentSize({defaultWidth, contentHeight_ + margin});
}

void ActivityViewController::viewDidLayoutSubviews() {
    ViewController::viewDidLayoutSubviews();
    const auto size = view()->bounds().size;
    const double scale = contentScale();
    const lightmorph::Size shown{size.width / scale, size.height / scale};
    scroll_->setBounds({0, scroll_->bounds().origin.y, shown.width, shown.height});
    scroll_->setCenter({size.width / 2, size.height / 2});
    scroll_->setTransform(lightmorph::Transform3D::scale(scale, scale, 1));
    scroll_->setContentSize({shown.width, layoutContent(shown.width)});
}

void ActivityViewController::showAll() {
    showsAll_ = true;
    updatePreferredSize();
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

void ActivityViewController::prepareSheet(SheetPresentationController &sheet) {
    inSheet_ = true;
    if (isViewLoaded()) {
        // It was measured for a popover.
        updatePreferredSize();
    }
    using Detent = SheetPresentationController::Detent;
    const auto weak = std::weak_ptr(std::static_pointer_cast<ActivityViewController>(shared_from_this()));
    sheet.setDetents({Detent::custom("content", [weak](const auto &context) -> std::optional<double> {
        const auto self = weak.lock();
        if (!self) {
            return std::nullopt;
        }
        // The sheet adds the safe area, which is enough of a margin. The content is measured as the view
        // loads.
        self->view();
        return std::min(self->contentHeight_ * self->contentScale(), context.maximumDetentValue);
    })});
    sheet.setDimsPresentingView(false);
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
    presenter->present(controller);
}
} // namespace morphglass
