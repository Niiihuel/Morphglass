//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "UiUi/Interactions/FindInteraction/FindInteraction.h"
#include "Source/Animation/ViewAnimation/Internal/ViewAnimationState.h"
#include "Source/Text/TextEditing/TextEditor.h"
#include "Source/Text/TextEditing/TextSearch.h"
#include "UiUi/Menus/Action/Action.h"
#include "UiUi/Menus/Menu/Menu.h"
#include "UiUi/Views/Button/Button.h"
#include "UiUi/Views/Label/Label.h"
#include "UiUi/Views/TextField/TextField.h"
#include "UiUi/Views/TextView/TextView.h"
#include "UiUi/Views/VisualEffectView/VisualEffectView.h"
#include "UiUi/VisualEffects/GlassEffect.h"
#include <algorithm>
#include <limits>

namespace uiui {
namespace {
constexpr double rowHeight = 44;
constexpr double gap = 8;
constexpr double margin = 16;
constexpr double maximumWidth = 640;
constexpr double iconWidth = 40;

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

std::shared_ptr<VisualEffectView> glassCapsule() {
    auto effect = GlassEffect::effectWithStyle(GlassEffectStyle::Regular);
    effect->setInteractive(true);
    auto view = std::make_shared<VisualEffectView>(effect);
    view->setContinuousCornerRadius(rowHeight / 2);
    return view;
}

std::shared_ptr<Button> plainButton(std::string title, const char *symbol, std::function<void()> action) {
    auto button = std::make_shared<Button>(ButtonType::System);
    ButtonConfiguration configuration;
    if (symbol) {
        configuration.image = Image::systemNamed(
            symbol, ImageSymbolConfiguration::withPointSize(17, ImageSymbolWeight::Medium)
        );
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
        const auto perform = [weak](auto action) {
            return [weak, action] {
                if (const auto owner = weak.lock()) {
                    action(*owner);
                }
            };
        };
        find_ = makeField("Find");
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
        options_ = plainButton({}, "magnifyingglass", [] {});
        options_->setShowsMenuAsPrimaryAction(true);
        count_ = std::make_shared<Label>();
        count_->setFont(Font::systemFont(13));
        count_->setTextColor(Color::secondaryLabel());
        findGlass_ = glassCapsule();
        for (const std::shared_ptr<View> &view :
             std::initializer_list<std::shared_ptr<View>>{options_, find_, count_}) {
            findGlass_->contentView()->addSubview(view);
        }
        previous_ =
            plainButton({}, "chevron.up", perform([](FindInteraction &owner) { owner.findPrevious(); }));
        next_ = plainButton({}, "chevron.down", perform([](FindInteraction &owner) { owner.findNext(); }));
        stepGlass_ = glassCapsule();
        stepGlass_->contentView()->addSubview(previous_);
        stepGlass_->contentView()->addSubview(next_);
        close_ =
            plainButton({}, "xmark", perform([](FindInteraction &owner) { owner.dismissFindNavigator(); }));
        closeGlass_ = glassCapsule();
        closeGlass_->contentView()->addSubview(close_);

        replace_ = makeField("Replace");
        replaceGlass_ = glassCapsule();
        replaceGlass_->contentView()->addSubview(replace_);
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
        replaceOne_ = plainButton("Replace", nullptr, replacement(false));
        replaceAll_ = plainButton("All", nullptr, replacement(true));
        applyGlass_ = glassCapsule();
        applyGlass_->contentView()->addSubview(replaceOne_);
        applyGlass_->contentView()->addSubview(replaceAll_);
        for (const auto &glass : {findGlass_, stepGlass_, closeGlass_, replaceGlass_, applyGlass_}) {
            addSubview(glass);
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
            : results == 0       ? "Not Found"
                                 : std::to_string(current.value_or(0) + 1) + " of " + std::to_string(results)
        );
        for (const auto &button : {previous_, next_, replaceOne_, replaceAll_}) {
            button->setEnabled(results > 0);
        }
        const bool replacing = owner->replacing_;
        replaceGlass_->setHidden(!replacing);
        applyGlass_->setHidden(!replacing);
        const auto weak = owner_;
        const auto option = [weak](std::string title, bool on, auto change) {
            auto action = uiui::Action::create(std::move(title), [weak, change](uiui::Action &) {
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
                    {option("Find", !replacing, [](auto &find) { find.presentFindNavigator(false); }),
                     option("Find and Replace", replacing, [](auto &find) {
                         find.presentFindNavigator(true);
                     })}
                )
            );
        }
        const auto options = owner->options_;
        elements.push_back(option("Match Case", options.matchesCase, [options](auto &find) {
            find.setOptions({!options.matchesCase, options.wholeWords});
        }));
        elements.push_back(option("Whole Words", options.wholeWords, [options](auto &find) {
            find.setOptions({options.matchesCase, !options.wholeWords});
        }));
        options_->setMenu(Menu::create(std::move(elements)));
        setNeedsLayout();
    }

    void focus() {
        if (find_->becomeFirstResponder()) {
            find_->setSelectedTextRange({0, std::numeric_limits<size_t>::max()});
        }
    }

    bool isFocused() const {
        return find_->isFirstResponder() || replace_->isFirstResponder();
    }

    void setFindText(const std::string &text) {
        find_->setText(text);
    }

    double height() const {
        const auto owner = owner_.lock();
        return owner && owner->replacing_ ? rowHeight * 2 + gap : rowHeight;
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

    std::shared_ptr<View> hitTest(ipr::Point point) override {
        // Between its parts the content is touched.
        const auto hit = View::hitTest(point);
        return hit.get() == this ? nullptr : hit;
    }

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        const double width = bounds().size.width;
        const double fieldWidth = std::max(0.0, width - iconWidth * 2 - 8 - rowHeight - gap * 2);
        const double stepWidth = iconWidth * 2 + 8;
        const bool reversed =
            effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
        const auto place = [reversed](const std::shared_ptr<View> &view, ipr::Rect frame, double whole) {
            if (reversed) {
                frame.origin.x = whole - frame.origin.x - frame.size.width;
            }
            view->setFrame(frame);
        };
        place(findGlass_, {0, 0, fieldWidth, rowHeight}, width);
        const double countWidth = std::ceil(count_->sizeThatFits({fieldWidth, rowHeight}).width);
        place(options_, {4, 0, iconWidth, rowHeight}, fieldWidth);
        const double textX = 4 + iconWidth;
        const double textWidth =
            std::max(0.0, fieldWidth - textX - countWidth - 16 - (countWidth > 0 ? gap : 0));
        place(find_, {textX, 0, textWidth, rowHeight}, fieldWidth);
        place(count_, {fieldWidth - countWidth - 16, 0, countWidth, rowHeight}, fieldWidth);
        place(stepGlass_, {fieldWidth + gap, 0, stepWidth, rowHeight}, width);
        place(previous_, {4, 0, iconWidth, rowHeight}, stepWidth);
        place(next_, {4 + iconWidth, 0, iconWidth, rowHeight}, stepWidth);
        place(closeGlass_, {width - rowHeight, 0, rowHeight, rowHeight}, width);
        place(close_, {0, 0, rowHeight, rowHeight}, rowHeight);

        const double oneWidth = replaceOne_->sizeThatFits({width, rowHeight}).width;
        const double allWidth = replaceAll_->sizeThatFits({width, rowHeight}).width;
        const double applyWidth = oneWidth + allWidth + 8;
        const double replaceWidth = std::max(0.0, width - applyWidth - gap);
        const double y = rowHeight + gap;
        place(replaceGlass_, {0, y, replaceWidth, rowHeight}, width);
        place(replace_, {16, 0, std::max(0.0, replaceWidth - 32), rowHeight}, replaceWidth);
        place(applyGlass_, {width - applyWidth, y, applyWidth, rowHeight}, width);
        place(replaceOne_, {4, 0, oneWidth, rowHeight}, applyWidth);
        place(replaceAll_, {4 + oneWidth, 0, allWidth, rowHeight}, applyWidth);
    }

    private:
    static std::shared_ptr<TextField> makeField(std::string placeholder) {
        auto field = std::make_shared<TextField>();
        field->setPlaceholder(std::move(placeholder));
        field->setFont(Font::systemFont(17));
        field->setClearButtonMode(TextFieldViewMode::WhileEditing);
        return field;
    }

    std::weak_ptr<FindInteraction> owner_;
    std::shared_ptr<VisualEffectView> findGlass_;
    std::shared_ptr<VisualEffectView> stepGlass_;
    std::shared_ptr<VisualEffectView> closeGlass_;
    std::shared_ptr<VisualEffectView> replaceGlass_;
    std::shared_ptr<VisualEffectView> applyGlass_;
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
    const auto host = content ? content->superview() : nullptr;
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
        navigator_->setTransform(ipr::Transform3D::translation(0, rowHeight + margin));
        navigator_->setAlpha(0);
        search();
    }
    View::animateSpring(0.4, 0, 0, 0, {}, [this] {
        navigator_->update();
        placeNavigator();
        navigator_->layoutIfNeeded();
        navigator_->setTransform(ipr::Transform3D());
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
    const auto center = detail::ViewAnimationState::finalCenter(*content);
    const auto size = detail::ViewAnimationState::finalBounds(*content).size;
    const double left = std::max(center.x - size.width / 2, area.left);
    const double right = std::min(center.x + size.width / 2, frame.size.width - area.right);
    const double bottom = std::min(center.y + size.height / 2, frame.size.height - area.bottom);
    const double width = std::clamp(right - left - margin * 2, 0.0, maximumWidth);
    const double height = navigator_->height();
    navigator_->setBounds({0, 0, width, height});
    navigator_->setCenter({(left + right) / 2, bottom - margin - height / 2});
    if (const auto scroll = std::dynamic_pointer_cast<ScrollView>(content)) {
        // The end of the content can be scrolled over it.
        const double covered = height + margin * 2;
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
            navigator->setTransform(ipr::Transform3D::translation(0, rowHeight + margin));
            navigator->setAlpha(0);
        },
        [navigator](bool) { navigator->removeFromSuperview(); }
    );
}

void FindInteraction::setSearchText(std::string text) {
    text_ = std::move(text);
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
        command("f", KeyCommand::Primary, "Find", [](auto &find) { find.presentFindNavigator(false); }),
        command(
            "f",
            KeyCommand::Primary | Option,
            "Find and Replace",
            [](auto &find) { find.presentFindNavigator(true); }
        ),
        command("g", KeyCommand::Primary, "Find Next", [](auto &find) { find.findNext(); }),
        command("g", KeyCommand::Primary | Shift, "Find Previous", [](auto &find) { find.findPrevious(); })
    };
}

void FindInteraction::willMoveToView(const std::shared_ptr<View> &view) {
    Interaction::willMoveToView(view);
    if (!view) {
        dismissFindNavigator();
    }
}
} // namespace uiui
