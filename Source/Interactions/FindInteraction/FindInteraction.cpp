//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Interactions/FindInteraction/FindInteraction.h"
#include "Morphglass/Text/Localization/Localization.h"
#include "Source/Animation/ViewAnimation/Internal/ViewAnimationState.h"
#include "Source/Text/TextEditing/TextEditor.h"
#include "Source/Text/TextEditing/TextSearch.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/TextField/TextField.h"
#include "Morphglass/Views/TextView/TextView.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include "Morphglass/VisualEffects/GlassEffect.h"
#include <algorithm>
#include <limits>

namespace morphglass {
namespace {
constexpr double rowHeight = 44;
constexpr double gap = 8;
constexpr double margin = 16;
constexpr double maximumWidth = 640;
constexpr double iconWidth = 40;

// The bar of a phone, measured in iOS 27, above the keyboard: a circle to close it and two capsules of glass,
// which turn into one card of glass to make room for the row that replaces.
namespace phone {
constexpr double rowHeight = 32;
constexpr double gap = 9;
constexpr double trailingPadding = 10;
constexpr double margin = 17;
constexpr double bottomMargin = 13;
constexpr double cornerRadius = 25;
constexpr double closeSide = 48;
constexpr double stepWidth = 80;
constexpr double optionsWidth = 51;
constexpr double iconX = 16;
constexpr double textX = 62;

constexpr double height(bool replacing) {
    return replacing ? rowHeight * 2 + gap * 3 : closeSide;
}
} // namespace phone

// The bar of a tablet, measured there: one row above the keyboard, in the middle, each part in its own glass.
namespace tablet {
constexpr double rowHeight = 43;
constexpr double widthShare = 0.68;
constexpr double bottomMargin = 12;
constexpr double applyWidth = 86;
constexpr double iconX = 16;
constexpr double textX = 62;
} // namespace tablet

class TextFindSession final : public FindSession {
    public:
    explicit TextFindSession(const std::shared_ptr<TextView> &view) : view_(view) {}

    void search(const std::string &text, const Options &options) override {
        const auto view = view_.lock();
        if (!view) {
            return;
        }
        const auto content = detail::utf16FromUTF8(view->text());
        ranges_ = detail::rangesOfText(
            content, detail::utf16FromUTF8(text), options.matchesCase, options.wholeWords
        );
        // From the caret on.
        const auto next =
            std::ranges::lower_bound(ranges_, view->selectedTextRange().location, {}, &TextRange::location);
        current_.reset();
        if (!ranges_.empty()) {
            current_ = next == ranges_.end() ? 0 : static_cast<size_t>(next - ranges_.begin());
        }
        show();
    }

    size_t resultCount() const override {
        return ranges_.size();
    }

    std::optional<size_t> currentResult() const override {
        return current_;
    }

    void highlightNext(bool backwards) override {
        if (current_) {
            current_ = (*current_ + (backwards ? ranges_.size() - 1 : 1)) % ranges_.size();
            show();
        }
    }

    bool supportsReplacement() const override {
        const auto view = view_.lock();
        return view && view->isEditable();
    }

    void replaceCurrent(const std::string &text) override {
        const auto view = view_.lock();
        if (view && current_) {
            // The caret stays after the new text, where the next search begins.
            view->replaceRange(ranges_[*current_], text);
        }
    }

    void replaceAll(const std::string &text) override {
        const auto view = view_.lock();
        if (!view || ranges_.empty()) {
            return;
        }
        const auto undo = view->undoManager();
        undo->beginUndoGrouping();
        // From the end, so that the ones before stay where they were found.
        for (auto ranges = ranges_; !ranges.empty(); ranges.pop_back()) {
            view->replaceRange(ranges.back(), text);
        }
        undo->endUndoGrouping();
    }

    void end() override {
        if (const auto view = view_.lock()) {
            if (current_) {
                view->setSelectedTextRange(ranges_[*current_]);
            }
            view->setHighlightedRanges({});
        }
        ranges_.clear();
        current_.reset();
    }

    private:
    void show() {
        if (const auto view = view_.lock()) {
            view->setHighlightedRanges(ranges_, current_);
            if (current_) {
                view->scrollRangeToVisible(ranges_[*current_]);
            }
        }
    }

    std::weak_ptr<TextView> view_;
    std::vector<TextRange> ranges_;
    std::optional<size_t> current_;
};

std::shared_ptr<VisualEffectView> makeGlass(double cornerRadius) {
    auto effect = GlassEffect::effectWithStyle(GlassEffectStyle::Regular);
    effect->setInteractive(true);
    auto view = std::make_shared<VisualEffectView>(effect);
    view->setContinuousCornerRadius(cornerRadius);
    return view;
}

// What holds some of the controls: a capsule of glass, or one that is filled, on a card of glass.
struct Capsule {
    std::shared_ptr<View> view;
    std::shared_ptr<View> content;

    static Capsule glass(double height) {
        const auto view = makeGlass(height / 2);
        return {view, view->contentView()};
    }

    static Capsule filled() {
        const auto view = std::make_shared<View>();
        view->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
        return {view, view};
    }
};

std::shared_ptr<Button> plainButton(
    std::string title,
    const char *symbol,
    std::function<void()> action,
    const ImageSymbolConfiguration &size =
        ImageSymbolConfiguration::withPointSize(17, ImageSymbolWeight::Medium)
) {
    auto button = std::make_shared<Button>(ButtonType::System);
    ButtonConfiguration configuration;
    if (symbol) {
        configuration.image = Image::systemNamed(symbol, size);
        configuration.contentInsets = {};
    } else {
        configuration.title = std::move(title);
    }
    configuration.foregroundColor = Color::label();
    button->setConfiguration(std::move(configuration));
    button->setAction([action = std::move(action)](const auto &) { action(); });
    return button;
}
} // namespace

// The bar: what to find, how many there are, the buttons that go through them, and the row that replaces
// them.
class FindInteraction::Navigator final : public View {
    public:
    void install(FindInteraction &interaction) {
        const auto weak =
            std::weak_ptr(std::static_pointer_cast<FindInteraction>(interaction.shared_from_this()));
        owner_ = weak;
        phone_ = traitCollection().userInterfaceIdiom == UserInterfaceIdiom::Phone;
        docked_ = docks(*this);
        const auto perform = [weak](auto action) {
            return [weak, action] {
                if (const auto owner = weak.lock()) {
                    action(*owner);
                }
            };
        };
        find_ = makeField(Localization::text("Find"));
        find_->setText(interaction.text_);
        find_->addAction(
            [weak](const std::shared_ptr<Control> &sender) {
                if (const auto owner = weak.lock()) {
                    owner->setSearchText(std::string(static_cast<const TextField &>(*sender).text()));
                }
            },
            ControlEvent::EditingChanged
        );
        find_->addAction(
            [weak](const auto &) {
                if (const auto owner = weak.lock()) {
                    owner->findNext();
                }
            },
            ControlEvent::EditingDidEndOnExit
        );
        const auto symbolSize = [this](double size, ImageSymbolScale scale) {
            return docked_ ? ImageSymbolConfiguration::withPointSize(size, ImageSymbolWeight::Regular, scale)
                           : ImageSymbolConfiguration::withPointSize(17, ImageSymbolWeight::Medium);
        };
        options_ = plainButton(
            {},
            docked_ ? "magnifyingglass.and.chevron.down" : "magnifyingglass",
            [] {},
            symbolSize(17, ImageSymbolScale::Medium)
        );
        options_->setShowsMenuAsPrimaryAction(true);
        count_ = std::make_shared<Label>();
        count_->setFont(Font::systemFont(13));
        count_->setTextColor(Color::secondaryLabel());
        const double row = docked_ ? tablet::rowHeight : rowHeight;
        const auto makeCapsule = [&] { return phone_ ? Capsule::filled() : Capsule::glass(row); };
        findCapsule_ = makeCapsule();
        for (const std::shared_ptr<View> &view :
             std::initializer_list<std::shared_ptr<View>>{options_, find_, count_}) {
            findCapsule_.content->addSubview(view);
        }
        const auto chevron = symbolSize(18, ImageSymbolScale::Medium);
        previous_ = plainButton(
            {}, "chevron.up", perform([](FindInteraction &owner) { owner.findPrevious(); }), chevron
        );
        next_ = plainButton(
            {}, "chevron.down", perform([](FindInteraction &owner) { owner.findNext(); }), chevron
        );
        previous_->setAccessibilityLabel(Localization::text("Previous"));
        next_->setAccessibilityLabel(Localization::text("Next"));
        stepCapsule_ = makeCapsule();
        stepCapsule_.content->addSubview(previous_);
        stepCapsule_.content->addSubview(next_);
        close_ = plainButton(
            {},
            "xmark",
            perform([](FindInteraction &owner) { owner.dismissFindNavigator(); }),
            symbolSize(17, ImageSymbolScale::Large)
        );
        closeGlass_ = makeGlass((phone_ ? phone::closeSide : row) / 2);
        closeGlass_->contentView()->addSubview(close_);

        replace_ = makeField(Localization::text("Replace"));
        replaceCapsule_ = makeCapsule();
        replaceCapsule_.content->addSubview(replace_);
        const auto replacement = [this](bool all) {
            return [this, all] {
                const auto owner = owner_.lock();
                if (!owner) {
                    return;
                }
                const std::string text(replace_->text());
                if (all) {
                    owner->session_->replaceAll(text);
                } else {
                    owner->session_->replaceCurrent(text);
                }
            };
        };
        if (docked_) {
            const double radius = (phone_ ? phone::rowHeight : tablet::rowHeight) / 2;
            pencil_ = std::make_shared<ImageView>(Image::systemNamed("pencil"));
            pencil_->setTintColor(Color::tertiaryLabel());
            replaceCapsule_.content->addSubview(pencil_);
            replaceOne_ = std::make_shared<Button>(ButtonType::System);
            ButtonConfiguration configuration;
            configuration.title = Localization::text("Replace");
            configuration.foregroundColor = Color::label();
            configuration.titleFont = Font::systemFont(15, FontWeight::Semibold);
            configuration.contentInsets = {};
            replaceOne_->setConfiguration(std::move(configuration));
            replaceOne_->setAction([replace = replacement(false)](const auto &) { replace(); });
            // Held, as there is no room for another button.
            replaceOne_->setMenu(
                Menu::create({morphglass::Action::create(
                    Localization::text("Replace All"),
                    [replace = replacement(true)](morphglass::Action &) { replace(); }
                )})
            );
            const auto applyGlass = makeGlass(radius);
            applyCapsule_ = {applyGlass, applyGlass->contentView()};
            applyFill_ = std::make_shared<View>();
            applyFill_->setBackgroundColor(Color::tertiarySystemFill());
            applyFill_->layer()->setCornerRadius(radius);
            applyFill_->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
            applyCapsule_.content->addSubview(applyFill_);
            applyCapsule_.content->addSubview(replaceOne_);
        } else {
            replaceOne_ = plainButton(Localization::text("Replace"), nullptr, replacement(false));
            replaceAll_ = plainButton(Localization::text("All"), nullptr, replacement(true));
            applyCapsule_ = makeCapsule();
            applyCapsule_.content->addSubview(replaceOne_);
            applyCapsule_.content->addSubview(replaceAll_);
        }
        if (phone_) {
            card_ = makeGlass(phone::cornerRadius);
            findGlass_ = makeGlass(phone::closeSide / 2);
            stepGlass_ = makeGlass(phone::closeSide / 2);
            replaceCapsule_.view->setBackgroundColor(Color::tertiarySystemFill());
            replaceCapsule_.view->layer()->setCornerRadius(phone::rowHeight / 2);
            for (const auto &glass : {card_, findGlass_, stepGlass_}) {
                addSubview(glass);
            }
            showCard(false);
        }
        for (const std::shared_ptr<View> &view : std::initializer_list<std::shared_ptr<View>>{
                 closeGlass_, findCapsule_.view, stepCapsule_.view, replaceCapsule_.view, applyCapsule_.view
             }) {
            addSubview(view);
        }
        update();
    }

    // Shows the results and the options.
    void update() {
        const auto owner = owner_.lock();
        if (!owner) {
            return;
        }
        const size_t results = owner->session_->resultCount();
        const auto current = owner->session_->currentResult();
        count_->setText(
            owner->text_.empty() ? std::string()
            : results == 0
                ? Localization::text("Not Found")
                : Localization::text(
                      "%1 of %2", {std::to_string(current.value_or(0) + 1), std::to_string(results)}
                  )
        );
        for (const auto &button : {previous_, next_, replaceOne_, replaceAll_}) {
            if (button) {
                button->setEnabled(results > 0);
            }
        }
        if (docked_) {
            // Not what a disabled button is left with.
            for (const auto &button : {previous_, next_, replaceOne_}) {
                auto configuration = *button->configuration();
                configuration.foregroundColor = results > 0             ? Color::label()
                                                : button == replaceOne_ ? Color::tertiaryLabel()
                                                                        : Color::secondaryLabel();
                button->setAutomaticallyUpdatesConfiguration(results > 0);
                button->setConfiguration(std::move(configuration));
            }
        }
        const bool replacing = owner->replacing_;
        for (const auto &view : {replaceCapsule_.view, applyCapsule_.view}) {
            view->setHidden(!replacing);
        }
        if (phone_ && replacing != cardShown_) {
            cardShown_ = replacing;
            showCard(replacing);
        }
        const auto weak = owner_;
        const auto option = [weak](std::string title, bool on, auto change) {
            auto action = morphglass::Action::create(std::move(title), [weak, change](morphglass::Action &) {
                if (const auto interaction = weak.lock()) {
                    change(*interaction);
                }
            });
            action->setState(on ? MenuElementState::On : MenuElementState::Off);
            return action;
        };
        std::vector<std::shared_ptr<MenuElement>> elements;
        if (owner->session_->supportsReplacement()) {
            elements.push_back(
                Menu::create(
                    {},
                    nullptr,
                    {},
                    MenuOptions::DisplayInline,
                    {option(
                         Localization::text("Find"),
                         !replacing,
                         [](auto &find) { find.presentFindNavigator(false); }
                     ),
                     option(Localization::text("Find and Replace"), replacing, [](auto &find) {
                         find.presentFindNavigator(true);
                     })}
                )
            );
        }
        const auto options = owner->options_;
        elements.push_back(
            option(Localization::text("Match Case"), options.matchesCase, [options](auto &find) {
                find.setOptions({!options.matchesCase, options.wholeWords});
            })
        );
        elements.push_back(
            option(Localization::text("Whole Words"), options.wholeWords, [options](auto &find) {
                find.setOptions({options.matchesCase, !options.wholeWords});
            })
        );
        options_->setMenu(Menu::create(std::move(elements)));
        setNeedsLayout();
    }

    void focus() {
        if (find_->becomeFirstResponder()) {
            find_->setSelectedTextRange({0, std::numeric_limits<size_t>::max()});
        }
    }

    // Whether it goes with the keyboard, wherever the content is.
    static bool docks(const View &view) {
        const auto idiom = view.traitCollection().userInterfaceIdiom;
        return idiom == UserInterfaceIdiom::Phone || idiom == UserInterfaceIdiom::Pad;
    }

    // Comes and goes without fading, as on a phone.
    bool isWhole() const {
        return phone_;
    }

    double widthIn(double room) const {
        return phone_    ? std::max(0.0, room - phone::margin * 2)
               : docked_ ? std::round(room * tablet::widthShare)
                         : std::clamp(room - margin * 2, 0.0, maximumWidth);
    }

    bool isFocused() const {
        return find_->isFirstResponder() || replace_->isFirstResponder();
    }

    void setFindText(const std::string &text) {
        if (find_->text() != text) {
            find_->setText(text);
        }
    }

    double height() const {
        const auto owner = owner_.lock();
        const bool replacing = owner && owner->replacing_;
        if (phone_) {
            return phone::height(replacing);
        }
        if (docked_) {
            return tablet::rowHeight;
        }
        return replacing ? rowHeight * 2 + gap : rowHeight;
    }

    // Before it appears: on a phone it grows from the corner next to the keyboard.
    lightmorph::Transform3D hiddenTransform() const {
        if (!phone_) {
            return lightmorph::Transform3D::translation(0, rowHeight + margin);
        }
        const lightmorph::Size size{bounds().size.width, height()};
        const bool reversed =
            effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
        constexpr double scale = 0.01;
        const double x = (size.width / 2 + phone::margin) * (1 - scale);
        auto transform = lightmorph::Transform3D::scale(scale, scale, 1);
        transform.m41 = reversed ? x : -x;
        transform.m42 = (size.height + phone::bottomMargin - bounds().size.height / 2) * (1 - scale);
        return transform;
    }

    // On a phone it leaves with the keyboard, beyond the bottom of the window.
    lightmorph::Transform3D leavingTransform() const {
        return phone_ ? lightmorph::Transform3D::translation(0, bounds().size.height) : hiddenTransform();
    }

    double bottomMargin() const {
        return phone_ ? phone::bottomMargin : docked_ ? tablet::bottomMargin : margin;
    }

    std::vector<KeyCommand> keyCommands() const override {
        const auto owner = owner_.lock();
        if (!owner) {
            return {};
        }
        auto commands = owner->keyCommands();
        commands.push_back({.key = Key::Escape, .modifiers = 0, .handler = [weak = owner_] {
                                if (const auto interaction = weak.lock()) {
                                    interaction->dismissFindNavigator();
                                }
                            }});
        commands.push_back(
            {.key = Key::Return,
             .modifiers = Shift,
             .handler =
                 [weak = owner_] {
                     if (const auto interaction = weak.lock()) {
                         interaction->findPrevious();
                     }
                 },
             .wantsPriorityOverSystemBehavior = true}
        );
        return commands;
    }

    std::shared_ptr<View> hitTest(lightmorph::Point point) override {
        // Between its parts the content is touched.
        const auto hit = View::hitTest(point);
        return hit.get() == this ? nullptr : hit;
    }

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        if (phone_) {
            layoutOnPhone();
        } else if (docked_) {
            layoutOnTablet();
        } else {
            layoutInRow();
        }
    }

    void safeAreaInsetsDidChange() override {
        View::safeAreaInsetsDidChange();
        if (const auto owner = owner_.lock(); owner && owner->navigator_.get() == this) {
            // The keyboard comes and goes below.
            View::animateSpring(0.4, 0, 0, 0, {}, [&] {
                owner->placeNavigator();
                layoutIfNeeded();
            });
        }
    }

    private:
    void place(const std::shared_ptr<View> &view, lightmorph::Rect frame, double whole) const {
        if (effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft) {
            frame.origin.x = whole - frame.origin.x - frame.size.width;
        }
        view->setFrame(frame);
    }

    // The glass is around the capsules or around the card, never both.
    void showCard(bool shown) {
        const auto fill = shown ? Color::tertiarySystemFill() : Color::clear();
        findCapsule_.view->setBackgroundColor(fill);
        stepCapsule_.view->setBackgroundColor(fill);
        card_->setAlpha(shown ? 1 : 0);
        findGlass_->setAlpha(shown ? 0 : 1);
        stepGlass_->setAlpha(shown ? 0 : 1);
    }

    void layoutOnPhone() {
        using namespace phone;
        using phone::gap;
        using phone::rowHeight;
        const lightmorph::Size size{bounds().size.width, height()};
        place(closeGlass_, {0, size.height - closeSide, closeSide, closeSide}, size.width);
        place(close_, {0, 0, closeSide, closeSide}, closeSide);
        const double cardX = closeSide + gap;
        const double cardWidth = std::max(0.0, size.width - cardX);
        place(card_, {cardX, 0, cardWidth, size.height}, size.width);
        const bool card = cardShown_;
        const double left = cardX + (card ? gap : 0);
        const double top = card ? gap : 0;
        const double line = card ? rowHeight : closeSide;
        const double stepX = size.width - stepWidth - (card ? trailingPadding : 0);
        const double fieldWidth = std::max(0.0, stepX - gap - left);
        const auto placeCapsule =
            [&](const Capsule &capsule, const std::shared_ptr<View> &glass, double x, double width) {
                place(capsule.view, {x, top, width, line}, size.width);
                capsule.view->layer()->setCornerRadius(line / 2);
                place(glass, {x, top, width, line}, size.width);
            };
        placeCapsule(findCapsule_, findGlass_, left, fieldWidth);
        placeCapsule(stepCapsule_, stepGlass_, stepX, stepWidth);
        place(options_, {4, 0, optionsWidth, line}, fieldWidth);
        const double countWidth = std::ceil(count_->sizeThatFits({fieldWidth, rowHeight}).width);
        const double after = countWidth > 0 ? countWidth + 12 + 4 : 8;
        place(find_, {textX, 0, std::max(0.0, fieldWidth - textX - after), line}, fieldWidth);
        place(count_, {fieldWidth - countWidth - 12, 0, countWidth, line}, fieldWidth);
        place(previous_, {0, 0, stepWidth / 2, line}, stepWidth);
        place(next_, {stepWidth / 2, 0, stepWidth / 2, line}, stepWidth);
        const double y = gap * 2 + rowHeight;
        place(replaceCapsule_.view, {left, y, fieldWidth, rowHeight}, size.width);
        const auto pencil = pencil_->sizeThatFits({});
        place(pencil_, {iconX, (rowHeight - pencil.height) / 2, pencil.width, pencil.height}, fieldWidth);
        place(replace_, {textX, 0, std::max(0.0, fieldWidth - textX - 8), rowHeight}, fieldWidth);
        place(applyCapsule_.view, {stepX, y, stepWidth, rowHeight}, size.width);
        for (const std::shared_ptr<View> &view :
             std::initializer_list<std::shared_ptr<View>>{applyFill_, replaceOne_}) {
            view->setFrame({0, 0, stepWidth, rowHeight});
        }
    }

    void layoutOnTablet() {
        using tablet::applyWidth;
        using tablet::iconX;
        using tablet::rowHeight;
        using tablet::textX;
        const double width = bounds().size.width;
        const bool replacing = !replaceCapsule_.view->isHidden();
        const double stepWidth = rowHeight * 2;
        place(closeGlass_, {0, 0, rowHeight, rowHeight}, width);
        place(close_, {0, 0, rowHeight, rowHeight}, rowHeight);
        place(stepCapsule_.view, {width - stepWidth, 0, stepWidth, rowHeight}, width);
        place(previous_, {0, 0, rowHeight, rowHeight}, stepWidth);
        place(next_, {rowHeight, 0, rowHeight, rowHeight}, stepWidth);
        // The two fields share what the buttons leave.
        const double left = rowHeight + gap;
        const double alone = std::max(0.0, width - stepWidth - gap - left);
        const double shared = std::max(0.0, (alone - applyWidth - gap * 2) / 2);
        const double fieldWidth = replacing ? shared : alone;
        place(findCapsule_.view, {left, 0, fieldWidth, rowHeight}, width);
        place(options_, {4, 0, phone::optionsWidth, rowHeight}, fieldWidth);
        const double countWidth = std::ceil(count_->sizeThatFits({fieldWidth, rowHeight}).width);
        const double after = countWidth > 0 ? countWidth + 12 + 4 : 8;
        place(find_, {textX, 0, std::max(0.0, fieldWidth - textX - after), rowHeight}, fieldWidth);
        place(count_, {fieldWidth - countWidth - 12, 0, countWidth, rowHeight}, fieldWidth);
        place(replaceCapsule_.view, {left + shared + gap, 0, shared, rowHeight}, width);
        const auto pencil = pencil_->sizeThatFits({});
        place(pencil_, {iconX, (rowHeight - pencil.height) / 2, pencil.width, pencil.height}, shared);
        place(replace_, {textX, 0, std::max(0.0, shared - textX - 8), rowHeight}, shared);
        place(applyCapsule_.view, {width - stepWidth - gap - applyWidth, 0, applyWidth, rowHeight}, width);
        for (const std::shared_ptr<View> &view :
             std::initializer_list<std::shared_ptr<View>>{applyFill_, replaceOne_}) {
            view->setFrame({0, 0, applyWidth, rowHeight});
        }
    }

    void layoutInRow() {
        const double width = bounds().size.width;
        const double fieldWidth = std::max(0.0, width - iconWidth * 2 - 8 - rowHeight - gap * 2);
        const double stepWidth = iconWidth * 2 + 8;
        place(findCapsule_.view, {0, 0, fieldWidth, rowHeight}, width);
        const double countWidth = std::ceil(count_->sizeThatFits({fieldWidth, rowHeight}).width);
        place(options_, {4, 0, iconWidth, rowHeight}, fieldWidth);
        const double textX = 4 + iconWidth;
        const double textWidth =
            std::max(0.0, fieldWidth - textX - countWidth - 16 - (countWidth > 0 ? gap : 0));
        place(find_, {textX, 0, textWidth, rowHeight}, fieldWidth);
        place(count_, {fieldWidth - countWidth - 16, 0, countWidth, rowHeight}, fieldWidth);
        place(stepCapsule_.view, {fieldWidth + gap, 0, stepWidth, rowHeight}, width);
        place(previous_, {4, 0, iconWidth, rowHeight}, stepWidth);
        place(next_, {4 + iconWidth, 0, iconWidth, rowHeight}, stepWidth);
        place(closeGlass_, {width - rowHeight, 0, rowHeight, rowHeight}, width);
        place(close_, {0, 0, rowHeight, rowHeight}, rowHeight);

        const double oneWidth = replaceOne_->sizeThatFits({width, rowHeight}).width;
        const double allWidth = replaceAll_->sizeThatFits({width, rowHeight}).width;
        const double applyWidth = oneWidth + allWidth + 8;
        const double replaceWidth = std::max(0.0, width - applyWidth - gap);
        const double y = rowHeight + gap;
        place(replaceCapsule_.view, {0, y, replaceWidth, rowHeight}, width);
        place(replace_, {16, 0, std::max(0.0, replaceWidth - 32), rowHeight}, replaceWidth);
        place(applyCapsule_.view, {width - applyWidth, y, applyWidth, rowHeight}, width);
        place(replaceOne_, {4, 0, oneWidth, rowHeight}, applyWidth);
        place(replaceAll_, {4 + oneWidth, 0, allWidth, rowHeight}, applyWidth);
    }

    std::shared_ptr<TextField> makeField(std::string placeholder) const {
        auto field = std::make_shared<TextField>();
        if (docked_) {
            field->setTintColor(Color::label());
        }
        field->setPlaceholder(std::move(placeholder));
        field->setFont(Font::systemFont(17));
        field->setClearButtonMode(TextFieldViewMode::WhileEditing);
        return field;
    }

    std::weak_ptr<FindInteraction> owner_;
    bool phone_ = false;
    bool docked_ = false;
    bool cardShown_ = false;
    // Below the controls on a phone.
    std::shared_ptr<VisualEffectView> card_;
    std::shared_ptr<VisualEffectView> findGlass_;
    std::shared_ptr<VisualEffectView> stepGlass_;
    std::shared_ptr<VisualEffectView> closeGlass_;
    Capsule findCapsule_;
    Capsule stepCapsule_;
    Capsule replaceCapsule_;
    Capsule applyCapsule_;
    std::shared_ptr<View> applyFill_;
    std::shared_ptr<ImageView> pencil_;
    std::shared_ptr<Button> options_;
    std::shared_ptr<TextField> find_;
    std::shared_ptr<Label> count_;
    std::shared_ptr<Button> previous_;
    std::shared_ptr<Button> next_;
    std::shared_ptr<Button> close_;
    std::shared_ptr<TextField> replace_;
    std::shared_ptr<Button> replaceOne_;
    std::shared_ptr<Button> replaceAll_;
};

FindInteraction::FindInteraction(std::shared_ptr<FindSession> session) : session_(std::move(session)) {}

FindInteraction::~FindInteraction() {
    if (navigator_) {
        navigator_->removeFromSuperview();
    }
}

std::shared_ptr<FindInteraction> FindInteraction::forTextView(const std::shared_ptr<TextView> &view) {
    return std::make_shared<FindInteraction>(std::make_shared<TextFindSession>(view));
}

bool FindInteraction::isFindNavigatorVisible() const {
    return navigator_ != nullptr;
}

void FindInteraction::presentFindNavigator(bool showingReplace) {
    const auto content = view();
    const auto host = !content                     ? nullptr
                      : Navigator::docks(*content) ? std::shared_ptr<View>(content->window())
                                                   : content->superview();
    if (!host) {
        return;
    }
    replacing_ = showingReplace && session_->supportsReplacement();
    const bool appears = !navigator_;
    if (appears) {
        navigator_ = std::make_shared<Navigator>();
        host->addSubview(navigator_);
        navigator_->install(*this);
        placeNavigator();
        navigator_->layoutIfNeeded();
        navigator_->setTransform(navigator_->hiddenTransform());
        navigator_->setAlpha(navigator_->isWhole() ? 1 : 0);
        search();
    }
    View::animateSpring(appears && navigator_->isWhole() ? 0.28 : 0.4, 0, 0, 0, {}, [this] {
        navigator_->update();
        placeNavigator();
        navigator_->layoutIfNeeded();
        navigator_->setTransform(lightmorph::Transform3D());
        navigator_->setAlpha(1);
    });
    navigator_->focus();
}

void FindInteraction::placeNavigator() {
    const auto content = view();
    const auto host = navigator_->superview();
    if (!content || !host) {
        return;
    }
    // Over the bottom of the content, clear of the keyboard and of the bars.
    const auto frame = detail::ViewAnimationState::finalBounds(*host);
    const auto area = host->safeAreaInsets();
    auto center = detail::ViewAnimationState::finalCenter(*content);
    const auto size = detail::ViewAnimationState::finalBounds(*content).size;
    const bool docked = host != content->superview();
    if (docked && content->superview()) {
        center = content->superview()->convertPointToView(center, host).value_or(center);
    }
    const double left = std::max(docked ? 0 : center.x - size.width / 2, area.left);
    const double right =
        std::min(docked ? frame.size.width : center.x + size.width / 2, frame.size.width - area.right);
    const double visibleBottom = std::min(center.y + size.height / 2, frame.size.height - area.bottom);
    const double bottom = docked ? frame.size.height - area.bottom : visibleBottom;
    const double margin = navigator_->bottomMargin();
    const double width = navigator_->widthIn(std::max(0.0, right - left));
    const double height = navigator_->height();
    // It reaches the bottom of the window with a keyboard, to hear of it.
    const double top = bottom - margin - height;
    const double whole = docked ? frame.size.height - top : height;
    navigator_->setBounds({0, 0, width, whole});
    navigator_->setCenter({(left + right) / 2, top + whole / 2});
    if (const auto scroll = std::dynamic_pointer_cast<ScrollView>(content)) {
        // The end of the content can be scrolled over it.
        const double covered = std::max(0.0, height + margin * 2 - (bottom - visibleBottom));
        auto inset = scroll->contentInset();
        inset.bottom_ += covered - covered_;
        covered_ = covered;
        scroll->setContentInset(inset);
    }
}

void FindInteraction::dismissFindNavigator() {
    if (!navigator_) {
        return;
    }
    const auto navigator = std::exchange(navigator_, nullptr);
    const bool focused = navigator->isFocused();
    session_->end();
    if (const auto scroll = std::dynamic_pointer_cast<ScrollView>(view())) {
        auto inset = scroll->contentInset();
        inset.bottom_ -= covered_;
        scroll->setContentInset(inset);
    }
    covered_ = 0;
    if (focused && view()) {
        view()->becomeFirstResponder();
    }
    navigator->setUserInteractionEnabled(false);
    View::animateSpring(
        0.4,
        0,
        0,
        0,
        {},
        [&] {
            navigator->setTransform(navigator->leavingTransform());
            navigator->setAlpha(navigator->isWhole() ? 1 : 0);
        },
        [navigator](bool) { navigator->removeFromSuperview(); }
    );
}

void FindInteraction::setSearchText(std::string text) {
    text_ = std::move(text);
    if (navigator_) {
        navigator_->setFindText(text_);
    }
    search();
}

void FindInteraction::setOptions(FindSession::Options options) {
    options_ = options;
    search();
}

void FindInteraction::search() {
    if (navigator_) {
        session_->search(text_, options_);
        navigator_->update();
    }
}

void FindInteraction::contentDidChange() {
    search();
}

void FindInteraction::contentDidLayout() {
    if (navigator_) {
        placeNavigator();
    }
}

void FindInteraction::findNext() {
    session_->highlightNext(false);
    if (navigator_) {
        navigator_->update();
    }
}

void FindInteraction::findPrevious() {
    session_->highlightNext(true);
    if (navigator_) {
        navigator_->update();
    }
}

std::vector<KeyCommand> FindInteraction::keyCommands() const {
    const auto self = std::const_pointer_cast<Interaction>(shared_from_this());
    const auto weak = std::weak_ptr(std::static_pointer_cast<FindInteraction>(self));
    const auto command = [weak](std::string input, uint32_t modifiers, std::string title, auto action) {
        return KeyCommand{
            .input = std::move(input),
            .modifiers = modifiers,
            .title = std::move(title),
            .handler = [weak, action] {
                if (const auto interaction = weak.lock()) {
                    action(*interaction);
                }
            }
        };
    };
    return {
        command(
            "f",
            KeyCommand::Primary,
            Localization::text("Find"),
            [](auto &find) { find.presentFindNavigator(false); }
        ),
        command(
            "f",
            KeyCommand::Primary | Option,
            Localization::text("Find and Replace"),
            [](auto &find) { find.presentFindNavigator(true); }
        ),
        command(
            "g", KeyCommand::Primary, Localization::text("Find Next"), [](auto &find) { find.findNext(); }
        ),
        command("g", KeyCommand::Primary | Shift, Localization::text("Find Previous"), [](auto &find) {
            find.findPrevious();
        })
    };
}

void FindInteraction::willMoveToView(const std::shared_ptr<View> &view) {
    Interaction::willMoveToView(view);
    if (!view) {
        dismissFindNavigator();
    }
}
} // namespace morphglass
