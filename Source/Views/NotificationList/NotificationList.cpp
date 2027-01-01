//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Morphglass/Views/NotificationList/NotificationList.h"
#include "Source/Glass/GlassGroupView/GlassGroupView.h"
#include "Source/Glass/ViewGlass/ViewGlass.h"
#include "Source/Views/NotificationList/NotificationListLayout.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Events/EventDispatcher.h"
#include "Morphglass/Events/Timer/Timer.h"
#include "Morphglass/Gestures/HoverGestureRecognizer/HoverGestureRecognizer.h"
#include "Morphglass/Gestures/PanGestureRecognizer/PanGestureRecognizer.h"
#include "Morphglass/Gestures/TapGestureRecognizer/TapGestureRecognizer.h"
#include "Morphglass/Images/Image.h"
#include "Morphglass/Text/Localization/Localization.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/GradientView/GradientView.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Scene/BlurFilter.h"
#include <algorithm>
#include <cmath>

namespace morphglass {
using namespace detail::notification;

namespace {
// Measured on macOS 27.
constexpr double cornerRadius = 20;
constexpr double iconSide = 38;
constexpr double iconMiddle = 30;
constexpr double textLeft = 58;
constexpr double textRight = 10;
constexpr double imageRight = 12;
constexpr double textTop = 12;
constexpr double textBottom = 13;
constexpr double titleGap = 1;
constexpr double textSize = 13;
constexpr double lineHeight = 16;
// How far under the top of its line a label puts its text, next to Apple's.
constexpr double textShift = 1;
constexpr double timeSize = 11;
constexpr double timeTop = 14;
constexpr float timeAlpha = 0.58F;
constexpr double timeRight = 14;
constexpr double timeGap = 8;
constexpr double imageSide = 32;
constexpr double imageMargin = 20;
// With the time over it.
constexpr double timedImageTop = 28;
constexpr double imageTimeTop = 10;
constexpr double imageRadius = 4;
constexpr double buttonSide = 20;
constexpr lightmorph::Point buttonPlace{-6, -4};
// Of a card, and of a heading.
constexpr double closeSymbolSizes[] = {8, 9};
constexpr double closeSymbolShifts[] = {0, 1};
constexpr float closeTextAlpha = 0.65F;
constexpr float buttonTextAlpha = 0.55F;
constexpr double clearTextSize = 11;
constexpr double clearInset = 10;
// Of a card's, which becomes a longer one under the pointer when it removes many.
constexpr double grownHeight = 24;
constexpr double growDuration = 0.3;
constexpr lightmorph::Color headingColor{1, 1, 1, 0.85F};
constexpr double headingLeft = 1;
// Half a point over Apple's, whose letters are wider.
constexpr double groupHeadingSize = 15.5;
constexpr double seenHeadingSize = 17.5;
constexpr double headingButtonGap = 8;
// Of a subtitle and what follows.
constexpr size_t maximumLines = 4;
// Of the cards, without a bounce.
constexpr double moveDuration = 0.31;
constexpr double contentBlur = 10;
constexpr double bannerWay = 372;
constexpr double arrivalScale = 0.2;
constexpr lightmorph::Size optionsSize{80, 22};
constexpr double optionsMargin = 10;
constexpr double optionsTextSize = 12;
constexpr double optionsInset = 6;
constexpr double optionsSymbol = 8;
constexpr float optionsShade = 0.1F;
// From where to where the text goes away beside the button.
constexpr double optionsFade[] = {50, 8};
constexpr double clockStep = 10;
constexpr double bannerTime = 5;
// How long it stays once the pointer leaves it, when its time is over.
constexpr double leftTime = 0.6;
// However fast it goes: Apple's stay after a short and quick one.
constexpr double throwWay = NotificationList::width / 2;

std::shared_ptr<Label> makeLabel(double size, FontWeight weight, Color color) {
    const auto label = std::make_shared<Label>();
    label->setFont(Font::systemFont(size, weight));
    label->setTextColor(color);
    return label;
}

// What a card says, which blurs as the card comes and goes. Its glass does not.
class CardContent final : public View {
    public:
    void setBlur(double radius) {
        setAnimatableData({radius});
    }

    protected:
    void animatableDataDidChange() override {
        const double radius = animatableData().front();
        if (radius < 0.01) {
            if (blur_) {
                blur_.reset();
                layer()->setFilters({});
            }
            return;
        }
        if (!blur_) {
            blur_ = std::make_shared<lightmorph::BlurFilter>();
            layer()->setFilters({blur_});
        }
        blur_->setRadius(radius);
    }

    private:
    std::shared_ptr<lightmorph::BlurFilter> blur_;
};

// "Clear", which is as high as the round button.
std::shared_ptr<Button> makePill(const std::string &title, std::function<void()> perform) {
    auto configuration = ButtonConfiguration::glass();
    configuration.contentInsets = {2 * textShift, clearInset, 0, clearInset};
    configuration.foregroundColor = Color::label().withAlphaComponent(buttonTextAlpha);
    configuration.titleFont = Font::systemFont(clearTextSize);
    configuration.title = title;
    const auto result = std::make_shared<Button>(ButtonType::System);
    result->setConfiguration(configuration);
    result->addAction(
        [perform = std::move(perform)](const auto &) { perform(); }, ControlEvent::TouchUpInside
    );
    return result;
}

// A round button with a symbol that grows into one with words: at the corner of a card or at the end of a
// heading. Its glass is over what the cards are over, and not over the card.
class CloseButton final : public Button {
    public:
    void install(const std::string &backdropGroup, const char *symbol, bool isInHeading) {
        grownHeight_ = isInHeading ? buttonSide : grownHeight;
        symbolShift_ = closeSymbolShifts[isInHeading];
        glass_ = std::make_shared<detail::glass::GlassGroupView>(backdropGroup);
        glass_->setPrefersWindowBackdropGroup(true);
        symbol_ = std::make_shared<ImageView>(Image::systemNamed(
            symbol,
            ImageSymbolConfiguration::withPointSize(closeSymbolSizes[isInHeading], ImageSymbolWeight::Medium)
        ));
        symbol_->setTintColor(Color::label().withAlphaComponent(closeTextAlpha));
        symbol_->setContentGravity(lightmorph::ContentGravity::Center);
        words_ = std::make_shared<View>();
        words_->setClipsToBounds(true);
        title_ =
            makeLabel(clearTextSize, FontWeight::Regular, Color::label().withAlphaComponent(closeTextAlpha));
        words_->addSubview(title_);
        for (const auto &view : std::initializer_list<std::shared_ptr<View>>{glass_, symbol_, words_}) {
            view->setUserInteractionEnabled(false);
            addSubview(view);
        }
        const auto hover = std::make_shared<HoverGestureRecognizer>();
        hover->addTarget(std::static_pointer_cast<CloseButton>(shared_from_this()), &CloseButton::hovered);
        addGestureRecognizer(hover);
    }

    // What it grows into under the pointer, or nothing to stay round.
    void setWords(const std::string &words) {
        title_->setText(words);
        setAccessibilityLabel(words.empty() ? Localization::text("Close") : words);
    }

    // While it is round. It grows to the right, or to the left at the end of a heading.
    void setPlace(lightmorph::Point corner, bool growsLeft) {
        corner_ = corner;
        growsLeft_ = growsLeft;
        updateFrame();
    }

    void setGrown(bool isGrown) {
        isGrown_ = isGrown;
        updateFrame();
        setNeedsLayout();
        layoutIfNeeded();
    }

    // Called as it grows and shrinks under the pointer, for others to move with it.
    void setGrowHandler(std::function<void(bool)> handler) {
        growHandler_ = std::move(handler);
    }

    void setShown(bool shows) {
        setHidden(!shows);
        if (!shows) {
            isOver_ = isGrown_ = false;
            updateFrame();
        }
    }

    protected:
    void layoutSubviews() override {
        Button::layoutSubviews();
        glass_->setFrame(bounds());
        glass_->setResolvedGlass(detail::glass::ViewGlass{}.resolve(bounds().size, traitCollection()));
        const auto size = bounds().size;
        glass_->setShapes({{.rect = bounds(), .cornerRadius = size.height / 2}});
        symbol_->setFrame({0, (size.height - buttonSide) / 2 + symbolShift_, buttonSide, buttonSide});
        symbol_->setAlpha(isGrown_ ? 0 : 1);
        words_->setFrame(bounds());
        words_->setAlpha(isGrown_ ? 1 : 0);
        const auto text = title_->sizeThatFits({});
        title_->setFrame(
            {clearInset, (size.height - text.height) / 2 + textShift / 2, std::ceil(text.width), text.height}
        );
    }

    void traitCollectionDidChange(const TraitCollection &previous) override {
        Button::traitCollectionDidChange(previous);
        setNeedsLayout();
    }

    private:
    void updateFrame() {
        lightmorph::Rect frame{corner_.x, corner_.y, buttonSide, buttonSide};
        if (isGrown_) {
            const double more = std::ceil(title_->sizeThatFits({}).width) + 2 * clearInset - buttonSide;
            frame.origin.x -= growsLeft_ ? more : 0;
            frame.origin.y -= (grownHeight_ - buttonSide) / 2;
            frame.size = {buttonSide + more, grownHeight_};
        }
        setFrame(frame);
    }

    void hovered(HoverGestureRecognizer &gesture) {
        const bool isOver =
            gesture.state() == GestureState::Began || gesture.state() == GestureState::Changed;
        if (isOver == isOver_ || title_->text().empty()) {
            return;
        }
        isOver_ = isOver;
        if (growHandler_) {
            View::animate(growDuration, [this] { growHandler_(isOver_); });
        }
    }

    std::shared_ptr<detail::glass::GlassGroupView> glass_;
    std::shared_ptr<ImageView> symbol_;
    std::shared_ptr<View> words_;
    std::shared_ptr<Label> title_;
    lightmorph::Point corner_;
    double grownHeight_ = 0;
    double symbolShift_ = 0;
    std::function<void(bool)> growHandler_;
    bool growsLeft_ = false;
    bool isOver_ = false;
    bool isGrown_ = false;
};

// All are over the same: one does not show those of its list that are under it.
std::string backdropGroup(const NotificationList &list) {
    return "NotificationList " + std::to_string(reinterpret_cast<std::uintptr_t>(&list));
}
} // namespace

// Over a group that is spread, or over those seen before.
class NotificationList::Heading final : public View {
    public:
    explicit Heading(HeadingPlace place) : place_(std::move(place)) {}

    void install(NotificationList &list) {
        title_ = makeLabel(
            place_.group ? groupHeadingSize : seenHeadingSize, FontWeight::Bold, Color(headingColor)
        );
        title_->setText(place_.title);
        title_->setAccessibilityTraits(AccessibilityTraits::Header);
        title_->layer()->setShadowOpacity(0.3F);
        title_->layer()->setShadowRadius(2);
        title_->layer()->setShadowOffset({0, 1});
        title_->setAlpha(0);
        addSubview(title_);
        clear_ = std::make_shared<CloseButton>();
        clear_->install(backdropGroup(list), "xmark", true);
        clear_->setWords(Localization::text(place_.group ? "Clear" : "Clear All"));
        // The two trade their shapes.
        clear_->setGrowHandler([this](bool isOver) {
            clear_->setGrown(isOver);
            if (less_) {
                less_->setGrown(!isOver);
            }
            setNeedsLayout();
            layoutIfNeeded();
        });
        // The list has it, and is there as long as it is.
        clear_->addAction(
            [&list, place = place_](const auto &) {
                const auto seen = list.seen_;
                list.dismiss([&](const auto &item) {
                    return isSeen(item, seen) == place.isSeen && (!place.group || item.group == place.group);
                });
            },
            ControlEvent::TouchUpInside
        );
        if (place_.group) {
            less_ = std::make_shared<CloseButton>();
            less_->install(backdropGroup(list), "chevron.up", true);
            less_->setWords(Localization::text("Show less"));
            less_->setGrown(true);
            less_->addAction(
                [&list](const auto &) { list.setExpandedGroup({}); }, ControlEvent::TouchUpInside
            );
            addSubview(less_);
        }
        addSubview(clear_);
    }

    const HeadingPlace &place() const {
        return place_;
    }

    void setTop(double y) {
        setFrame({0, y, width, buttonSide});
        title_->setAlpha(1);
    }

    void leave() {
        const auto self = shared_from_this();
        setUserInteractionEnabled(false);
        clear_->setHidden(true);
        if (less_) {
            less_->setHidden(true);
        }
        View::animateSpring(
            moveDuration,
            0,
            0,
            0,
            {},
            [this] { title_->setAlpha(0); },
            [self](bool) { self->removeFromSuperview(); }
        );
    }

    protected:
    void layoutSubviews() override {
        clear_->setPlace({width - buttonSide, 0}, true);
        double right = clear_->frame().origin.x - headingButtonGap;
        if (less_) {
            less_->setPlace({right - buttonSide, 0}, true);
            right = less_->frame().origin.x - headingButtonGap;
        }
        const double height = std::ceil(title_->sizeThatFits({}).height);
        title_->setFrame({headingLeft, std::ceil((buttonSide - height) / 2), right - headingLeft, height});
    }

    private:
    HeadingPlace place_;
    std::shared_ptr<Label> title_;
    std::shared_ptr<CloseButton> less_;
    std::shared_ptr<CloseButton> clear_;
};

class NotificationList::Card final : public View {
    public:
    Card(NotificationList &list, NotificationItem item) : list_(list), item_(std::move(item)) {}

    void install() {
        const auto self = std::static_pointer_cast<Card>(shared_from_this());
        const auto group = backdropGroup(list_);
        glass_ = std::make_shared<detail::glass::GlassGroupView>(group);
        glass_->setPrefersWindowBackdropGroup(true);
        addSubview(glass_);
        content_ = std::make_shared<CardContent>();
        content_->setBlur(0);
        content_->setUserInteractionEnabled(false);
        addSubview(content_);
        icon_ = std::make_shared<ImageView>();
        image_ = std::make_shared<ImageView>();
        image_->setContentGravity(lightmorph::ContentGravity::ResizeAspectFill);
        image_->setClipsToBounds(true);
        image_->layer()->setCornerRadius(imageRadius);
        title_ = makeLabel(textSize, FontWeight::Semibold, Color::label());
        subtitle_ = makeLabel(textSize, FontWeight::Semibold, Color::label());
        body_ = makeLabel(textSize, FontWeight::Regular, Color::label());
        time_ = makeLabel(timeSize, FontWeight::Regular, Color::label().withAlphaComponent(timeAlpha));
        for (const auto &view :
             std::initializer_list<std::shared_ptr<View>>{icon_, image_, title_, subtitle_, body_, time_}) {
            content_->addSubview(view);
        }
        close_ = std::make_shared<CloseButton>();
        close_->install(group, "xmark", false);
        close_->setWords({});
        close_->setGrowHandler([this](bool isOver) { close_->setGrown(isOver); });
        close_->addAction(
            [weak = std::weak_ptr(self)](const auto &) {
                if (const auto card = weak.lock()) {
                    card->list_.dismiss([&](const NotificationItem &item) {
                        const auto &own = card->item_;
                        const bool isUnder =
                            card->coversOthers() && item.group == own.group &&
                            isSeen(item, card->list_.seen_) == isSeen(own, card->list_.seen_);
                        return isUnder || item.identifier == own.identifier;
                    });
                }
            },
            ControlEvent::TouchUpInside
        );
        close_->setPlace(buttonPlace, false);
        close_->setShown(false);
        addSubview(close_);
        auto configuration = ButtonConfiguration();
        configuration.title = Localization::text("Options");
        configuration.titleFont = Font::systemFont(optionsTextSize);
        configuration.image = Image::systemNamed(
            "chevron.down",
            ImageSymbolConfiguration::withPointSize(optionsSymbol, ImageSymbolWeight::Semibold)
        );
        configuration.imagePlacement = ButtonImagePlacement::Trailing;
        configuration.imagePadding = 3;
        configuration.indicator = ButtonConfiguration::Indicator::None;
        configuration.contentInsets = {0, optionsInset, 0, optionsInset};
        configuration.cornerRadius = ButtonConfiguration::capsule;
        configuration.foregroundColor = Color::label();
        configuration.backgroundColor = Color::label().withAlphaComponent(optionsShade);
        options_ = std::make_shared<Button>(ButtonType::System);
        options_->setConfiguration(configuration);
        options_->setShowsMenuAsPrimaryAction(true);
        options_->setHidden(true);
        addSubview(options_);
        fade_ = GradientView::create(Gradient::linear(Gradient::evenly({Color::black(), Color::black()})));
        if (list_.style_ == NotificationListStyle::Banners) {
            const auto pan = std::make_shared<PanGestureRecognizer>();
            pan->addTarget(self, &Card::dragged);
            addGestureRecognizer(pan);
        }
        const auto tap = std::make_shared<TapGestureRecognizer>();
        tap->addTarget(self, &Card::tapped);
        addGestureRecognizer(tap);
        const auto hover = std::make_shared<HoverGestureRecognizer>();
        hover->addTarget(self, &Card::hovered);
        addGestureRecognizer(hover);
        setIsAccessibilityElement(true);
        setAccessibilityTraits(AccessibilityTraits::Button);
        setFocusable(true);
        update();
    }

    const NotificationItem &item() const {
        return item_;
    }

    void setItem(NotificationItem item) {
        if (item_ != item) {
            item_ = std::move(item);
            update();
        }
    }

    double height() const {
        const double textWidth = bodyWidth();
        double text = textTop + lineHeight + textBottom;
        text += item_.subtitle.empty() ? 0 : titleGap + lineHeight;
        text += item_.body.empty() ? 0 : titleGap + bodyHeight(textWidth);
        return std::max(
            {text, iconSide + iconMiddle - iconSide / 2 - 1, item_.image ? imageSide + 2 * imageMargin : 0}
        );
    }

    void place(const CardPlace &place) {
        place_ = place;
        // One that is not seen under its group goes away where it is.
        if (place.isShown || !place.isCovered) {
            setBounds({0, 0, place.frame.size.width, place.frame.size.height});
            // Around its lower edge, which is what comes out of a group.
            setCenter(
                {place.frame.size.width / 2,
                 place.frame.origin.y + place.frame.size.height / 2 +
                     (place.isCovered ? place.frame.size.height * (1 - place.scale) / 2 : 0)}
            );
            setTransform(
                lightmorph::concat(
                    lightmorph::Transform3D::scale(place.scale, place.scale),
                    lightmorph::Transform3D::translation(place.offset, 0)
                )
            );
        }
        setAlpha(place.isShown ? 1 : 0);
        content_->setBlur(place.isCovered ? contentBlur : place.blur);
        content_->setAlpha(place.isCovered ? 0 : 1);
        setUserInteractionEnabled(!place.isCovered);
        if (place.isCovered) {
            showButtons(false);
        }
        setAccessibilityElementsHidden(place.isCovered);
        under_ = place.under;
        close_->setWords(under_ > 0 ? Localization::text("Clear All") : std::string());
    }

    // Before it moves there. One that was not seen under its group is at once in its place, and those that go
    // under it grow there.
    void prepare(const CardPlace &next, bool folds) {
        auto start = place_;
        if (place_.isCovered && !place_.isShown && next.isShown) {
            start = next;
            start.isShown = !next.isCovered;
        } else if (folds && next.isCovered && next.isShown) {
            start.scale = arrivalScale;
            start.blur = contentBlur;
        } else {
            return;
        }
        View::performWithoutAnimation([&] {
            place(start);
            layoutIfNeeded();
        });
    }

    // Where it is before it comes and after it goes.
    void placeAway(CardPlace place) {
        const bool isBanner = list_.style_ == NotificationListStyle::Banners;
        place.isShown = false;
        place.blur = isThrown_ ? 0 : contentBlur;
        place.offset = isBanner ? bannerWay : 0;
        this->place(place);
    }

    // It comes: in the center it grows in its place.
    void placeBefore(CardPlace place) {
        if (list_.style_ == NotificationListStyle::Center) {
            place.scale = arrivalScale;
        }
        placeAway(place);
    }

    void leave() {
        const auto self = std::static_pointer_cast<Card>(shared_from_this());
        setUserInteractionEnabled(false);
        showButtons(false);
        stopTimer();
        const double left = bannerWay - place_.offset;
        View::animateSpring(
            moveDuration,
            0,
            isThrown_ && left > 0 ? speed_ / left : 0,
            0,
            {},
            [this] { placeAway(place_); },
            [self](bool) { self->removeFromSuperview(); }
        );
    }

    void startTimer() {
        const auto host = window();
        if (!host || timer_) {
            return;
        }
        timer_ = Timer::create(isDue_ ? leftTime : bannerTime, false, [weak = weak_from_this()](Timer &) {
            const auto self = std::static_pointer_cast<Card>(weak.lock());
            if (!self) {
                return;
            }
            self->timer_.reset();
            self->isDue_ = true;
            // Under the pointer they wait.
            if (!self->list_.isHovered_) {
                self->list_.hide(*self);
            }
        });
        host->eventDispatcher()->addTimer(timer_);
    }

    void stopTimer() {
        if (timer_) {
            timer_->invalidate();
            timer_.reset();
        }
    }

    // Whether others are under it.
    bool coversOthers() const {
        return under_ > 0;
    }

    void updateTime(NotificationItem::Date now) {
        if (auto text = timeSince(item_.date, now); text != time_->text()) {
            time_->setText(std::move(text));
            setNeedsLayout();
        }
    }

    bool pointInside(lightmorph::Point point) const override {
        return View::pointInside(point) || (!close_->isHidden() && close_->pointInside(
                                                                       {point.x - close_->frame().origin.x,
                                                                        point.y - close_->frame().origin.y}
                                                                   ));
    }

    std::optional<FocusEffect> focusEffect() const override {
        return FocusEffect{.rect = bounds(), .cornerRadius = cornerRadius};
    }

    void focusDidChange(bool focused) override {
        View::focusDidChange(focused);
        showButtons(focused);
    }

    // As a press, its round button and its menu.
    bool handleKeyEvent(const KeyEvent &event) override {
        if (!event.pressed || event.repeats) {
            return View::handleKeyEvent(event);
        }
        switch (event.key) {
            case Key::Return:
            case Key::Space: {
                const auto lifetime = shared_from_this();
                list_.pressed(*this);
                return true;
            }
            case Key::Delete:
            case Key::ForwardDelete:
                // For the next one to be a key away.
                window()->focusSystem().moveFocus(FocusHeading::Next);
                close_->sendActionsForControlEvents(ControlEvent::TouchUpInside);
                return true;
            case Key::Menu:
                return item_.actions && options_->showMenu();
            default:
                return View::handleKeyEvent(event);
        }
    }

    protected:
    void layoutSubviews() override {
        const auto size = bounds().size;
        glass_->setFrame(bounds());
        glass_->setResolvedGlass(detail::glass::ViewGlass{}.resolve(size, traitCollection()));
        glass_->setShapes({{.rect = bounds(), .cornerRadius = cornerRadius}});
        content_->setFrame(bounds());
        icon_->setFrame({iconMiddle - iconSide / 2, (size.height - iconSide) / 2, iconSide, iconSide});
        const bool isTimed = item_.image && !time_->text().empty();
        const double imageTop = (size.height - imageSide) / 2 + (isTimed ? timedImageTop - imageMargin : 0);
        image_->setFrame({size.width - imageRight - imageSide, imageTop, imageSide, imageSide});
        const double textWidth = bodyWidth();
        const double left = textLeft;
        const auto time = time_->sizeThatFits({});
        const double timeWidth = std::ceil(time.width);
        time_->setFrame(
            {size.width - timeRight - timeWidth,
             isTimed ? imageTimeTop : timeTop,
             timeWidth,
             std::ceil(time.height)}
        );
        const double body = item_.body.empty() ? 0 : titleGap + bodyHeight(textWidth);
        const double text = lineHeight + (item_.subtitle.empty() ? 0 : titleGap + lineHeight) + body;
        // The text is half a point over the middle.
        double y = std::floor((size.height - text) / 2) + textShift;
        title_->setFrame({left, y, textWidth - timeWidth - timeGap, lineHeight});
        y += lineHeight;
        if (!item_.subtitle.empty()) {
            subtitle_->setFrame({left, y + titleGap, textWidth, lineHeight});
            y += titleGap + lineHeight;
        }
        body_->setFrame({left, y, textWidth, std::max(0.0, body - titleGap)});
        const double optionsLeft = size.width - optionsMargin - optionsSize.width;
        options_->setFrame(
            {optionsLeft,
             size.height - optionsMargin - optionsSize.height,
             optionsSize.width,
             optionsSize.height}
        );
        fade_->setFrame(body_->bounds());
        if (textWidth > 0) {
            const auto stop = [&](double way) {
                return std::clamp((optionsLeft - way - left) / textWidth, 0.0, 1.0);
            };
            const auto clear = Color(lightmorph::Color{0, 0, 0, 0});
            fade_->setGradient(
                Gradient::linear(
                    {{Color::black(), stop(optionsFade[0])}, {clear, stop(optionsFade[1])}},
                    {0, 0.5},
                    {1, 0.5}
                )
            );
        }
    }

    void traitCollectionDidChange(const TraitCollection &previous) override {
        View::traitCollectionDidChange(previous);
        setNeedsLayout();
    }

    private:
    double bodyWidth() const {
        return width - textLeft - textRight - (item_.image ? imageSide + imageRight : 0);
    }

    double bodyHeight(double textWidth) const {
        const double height = body_->sizeThatFits({textWidth, 0}).height;
        return std::round(height / lineHeight) * lineHeight;
    }

    void update() {
        icon_->setImage(item_.icon);
        image_->setImage(item_.image);
        image_->setHidden(!item_.image);
        title_->setText(item_.title);
        subtitle_->setText(item_.subtitle);
        subtitle_->setHidden(item_.subtitle.empty());
        body_->setNumberOfLines(maximumLines - (item_.subtitle.empty() ? 0 : 1));
        ParagraphStyle paragraph;
        paragraph.lineBreakMode = LineBreakMode::TruncatingTail;
        paragraph.minimumLineHeight = paragraph.maximumLineHeight = lineHeight;
        body_->setAttributedText(AttributedString(item_.body, {.paragraphStyle = paragraph}));
        std::string words = item_.title;
        for (const auto *part : {&item_.subtitle, &item_.body}) {
            words += part->empty() ? "" : ", " + *part;
        }
        setAccessibilityLabel(words);
        options_->setMenu(item_.actions);
        setNeedsLayout();
    }

    void tapped(TapGestureRecognizer &) {
        list_.pressed(*this);
    }

    void hovered(HoverGestureRecognizer &gesture) {
        const bool isOver =
            gesture.state() == GestureState::Began || gesture.state() == GestureState::Changed;
        showButtons(isOver);
        list_.isHovered_ = isOver;
        if (!isOver) {
            list_.startTimers();
        }
    }

    void showButtons(bool shows) {
        close_->setShown(shows);
        const bool showsOptions = shows && item_.actions;
        options_->setHidden(!showsOptions);
        body_->setMask(showsOptions ? fade_ : nullptr);
    }

    // It goes with the pointer, to the right.
    void dragged(PanGestureRecognizer &gesture) {
        const auto moved = gesture.translationInView(list_.shared_from_this());
        const auto speed = gesture.velocityInView(list_.shared_from_this());
        switch (gesture.state()) {
            case GestureState::Began:
            case GestureState::Changed:
                if (moved) {
                    place_.offset = std::max(0.0, moved->x);
                    place(place_);
                }
                break;
            case GestureState::Ended:
                speed_ = speed ? std::max(0.0, speed->x) : 0;
                if (place_.offset > throwWay) {
                    isThrown_ = true;
                    list_.hide(*this);
                    break;
                }
                [[fallthrough]];
            case GestureState::Cancelled:
            case GestureState::Failed:
                place_.offset = 0;
                View::animateSpring(moveDuration, 0, 0, 0, {}, [this] { place(place_); }, {});
                break;
            default:
                break;
        }
    }

    NotificationList &list_;
    NotificationItem item_;
    size_t under_ = 0;
    CardPlace place_;
    bool isThrown_ = false;
    double speed_ = 0;
    bool isDue_ = false;
    std::shared_ptr<Timer> timer_;
    std::shared_ptr<detail::glass::GlassGroupView> glass_;
    std::shared_ptr<CardContent> content_;
    std::shared_ptr<ImageView> icon_;
    std::shared_ptr<ImageView> image_;
    std::shared_ptr<Label> title_;
    std::shared_ptr<Label> subtitle_;
    std::shared_ptr<Label> body_;
    std::shared_ptr<Label> time_;
    std::shared_ptr<CloseButton> close_;
    std::shared_ptr<Button> options_;
    std::shared_ptr<GradientView> fade_;
};

std::shared_ptr<NotificationList>
NotificationList::create(std::vector<NotificationItem> items, NotificationListStyle style) {
    const auto list = std::make_shared<NotificationList>();
    list->style_ = style;
    list->showsClear_ = style == NotificationListStyle::Center;
    list->install();
    list->setItems(std::move(items), false);
    return list;
}

NotificationList::~NotificationList() = default;

void NotificationList::install() {
    clear_ = makePill(Localization::text("Clear"), [this] { dismiss([](const auto &) { return true; }); });
    clear_->setAccessibilityLabel(Localization::text("Clear All Notifications"));
    const auto hover = std::make_shared<HoverGestureRecognizer>();
    hover->addTarget(
        std::static_pointer_cast<NotificationList>(shared_from_this()), &NotificationList::hoveredClear
    );
    clear_->addGestureRecognizer(hover);
    addSubview(clear_);
}

void NotificationList::setItems(std::vector<NotificationItem> items, bool animated) {
    arrange(std::move(items), animated, {});
}

void NotificationList::setSeenDate(std::optional<NotificationItem::Date> date) {
    if (seen_ != date) {
        seen_ = date;
        setItems(items_, false);
    }
}

void NotificationList::arrange(
    std::vector<NotificationItem> items, bool animated, const std::string &folded
) {
    items_ = inOrder(std::move(items), seen_);
    std::vector<std::shared_ptr<Card>> cards;
    for (const auto &item : items_) {
        const auto old = std::ranges::find_if(cards_, [&](const auto &card) {
            return card->item().identifier == item.identifier;
        });
        if (old != cards_.end()) {
            (*old)->setItem(item);
            cards.push_back(*old);
        } else {
            const auto card = std::make_shared<Card>(*this, item);
            card->install();
            cards.push_back(card);
        }
    }
    const bool moves = animated && window() && !traitCollection().accessibilityReduceMotion;
    for (const auto &card : std::exchange(cards_, std::move(cards))) {
        if (std::ranges::find(cards_, card) != cards_.end()) {
            continue;
        }
        if (moves) {
            card->leave();
        } else {
            card->removeFromSuperview();
        }
    }
    updateTimes();
    const auto places = placeCards(items_, heights(), expanded_, seen_);
    std::vector<std::shared_ptr<Heading>> headings;
    for (const auto &place : places.headings) {
        const auto old = std::ranges::find_if(headings_, [&](const auto &heading) {
            return heading && heading->place().isSame(place);
        });
        if (old != headings_.end()) {
            headings.push_back(std::exchange(*old, nullptr));
            continue;
        }
        const auto heading = std::make_shared<Heading>(place);
        heading->install(*this);
        View::performWithoutAnimation([&] {
            heading->setFrame({0, place.y, width, clearHeight});
            heading->layoutIfNeeded();
        });
        addSubview(heading);
        headings.push_back(heading);
    }
    for (const auto &heading : std::exchange(headings_, std::move(headings))) {
        if (heading && moves) {
            heading->leave();
        } else if (heading) {
            heading->removeFromSuperview();
        }
    }
    // The first ones over the others, and those that leave over all.
    for (size_t index = 0; index < cards_.size(); ++index) {
        const auto &card = cards_[index];
        const bool isNew = !card->superview();
        insertSubview(card, 0);
        if (isNew) {
            View::performWithoutAnimation([&] {
                card->placeBefore(places.cards[index]);
                card->layoutIfNeeded();
            });
        } else if (moves) {
            card->prepare(places.cards[index], !folded.empty() && card->item().group == folded);
        }
    }
    invalidateIntrinsicContentSize();
    setNeedsLayout();
    const auto settle = [this] {
        if (heightDidChange_) {
            heightDidChange_();
        }
        layoutIfNeeded();
    };
    if (moves) {
        View::animateSpring(moveDuration, 0, 0, 0, {}, settle, {});
    } else {
        settle();
    }
    startTimers();
}

void NotificationList::hoveredClear(HoverGestureRecognizer &gesture) {
    const bool isOver = gesture.state() == GestureState::Began || gesture.state() == GestureState::Changed;
    if (isClearGrown_ == isOver) {
        return;
    }
    isClearGrown_ = isOver;
    auto configuration = clear_->configuration();
    configuration->title = Localization::text(isOver ? "Clear All Notifications" : "Clear");
    clear_->setConfiguration(configuration);
    View::animate(growDuration, [this] {
        placeClear();
        clear_->layoutIfNeeded();
    });
}

void NotificationList::hide(Card &card) {
    const auto item = card.item();
    removeItems({item.identifier});
    if (const auto delegate = delegate_.lock()) {
        delegate->notificationListDidHide(*this, item);
    }
}

void NotificationList::startTimers() {
    if (style_ == NotificationListStyle::Banners && !isHovered_) {
        for (const auto &card : cards_) {
            card->startTimer();
        }
    }
}

void NotificationList::updateTimes() {
    const auto now = NotificationItem::Date::clock::now();
    for (const auto &card : cards_) {
        card->updateTime(now);
    }
}

void NotificationList::stopTimers() {
    for (const auto &card : cards_) {
        card->stopTimer();
    }
}

void NotificationList::didMoveToWindow() {
    View::didMoveToWindow();
    if (const auto host = window()) {
        startTimers();
        clock_ = Timer::create(clockStep, true, [weak = weak_from_this()](Timer &) {
            if (const auto self = std::static_pointer_cast<NotificationList>(weak.lock())) {
                self->updateTimes();
            }
        });
        updateTimes();
        host->eventDispatcher()->addTimer(clock_);
    } else {
        stopTimers();
        if (clock_) {
            std::exchange(clock_, nullptr)->invalidate();
        }
    }
}

void NotificationList::setShowsClearButton(bool shows) {
    if (showsClear_ != shows) {
        showsClear_ = shows;
        invalidateIntrinsicContentSize();
        setNeedsLayout();
    }
}

std::vector<double> NotificationList::heights() const {
    std::vector<double> result;
    std::ranges::transform(cards_, std::back_inserter(result), [](const auto &card) {
        return card->height();
    });
    return result;
}

void NotificationList::removeItems(const std::vector<std::string> &identifiers) {
    auto items = items_;
    std::erase_if(items, [&](const auto &item) {
        return std::ranges::find(identifiers, item.identifier) != identifiers.end();
    });
    setItems(std::move(items));
}

void NotificationList::setExpandedGroup(std::string group) {
    if (expanded_ != group) {
        const auto folded = std::exchange(expanded_, std::move(group));
        arrange(items_, true, folded);
    }
}

void NotificationList::pressed(const Card &card) {
    if (card.coversOthers()) {
        setExpandedGroup(card.item().group);
    } else if (const auto delegate = delegate_.lock()) {
        delegate->notificationListDidSelect(*this, NotificationItem(card.item()));
    }
}

void NotificationList::dismiss(const std::function<bool(const NotificationItem &)> &goes) {
    std::vector<NotificationItem> removed;
    std::ranges::copy_if(items_, std::back_inserter(removed), goes);
    std::vector<std::string> identifiers;
    std::ranges::transform(removed, std::back_inserter(identifiers), &NotificationItem::identifier);
    removeItems(identifiers);
    if (const auto delegate = delegate_.lock()) {
        delegate->notificationListDidRemove(*this, removed);
    }
}

lightmorph::Size NotificationList::sizeThatFits(lightmorph::Size) const {
    if (cards_.empty()) {
        return {width, 0};
    }
    const double clear = showsClear_ ? clearGap + clearHeight : 0;
    return {width, placeCards(items_, heights(), expanded_, seen_).bottom + clear};
}

void NotificationList::placeClear() {
    const double clearWidth = std::ceil(clear_->sizeThatFits({}).width);
    clear_->setFrame({(width - clearWidth) / 2, clearTop_, clearWidth, clearHeight});
}

void NotificationList::layoutSubviews() {
    const auto places = placeCards(items_, heights(), expanded_, seen_);
    for (size_t index = 0; index < cards_.size(); ++index) {
        cards_[index]->place(places.cards[index]);
    }
    for (size_t index = 0; index < headings_.size(); ++index) {
        headings_[index]->setTop(places.headings[index].y);
    }
    clearTop_ = places.bottom + clearGap;
    placeClear();
    clear_->setAlpha(cards_.empty() || !showsClear_ ? 0 : 1);
}
} // namespace morphglass
