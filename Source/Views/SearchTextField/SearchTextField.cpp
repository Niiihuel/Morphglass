//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "UiUi/Views/SearchTextField/SearchTextField.h"
#include "UiUi/Views/ImageView/ImageView.h"
#include "UiUi/Views/Label/Label.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace uiui {
namespace {
constexpr double iconSide = 20;
constexpr double iconGap = 6;
constexpr double tokenHeight = 26;
constexpr double tokenPadding = 8;
constexpr double tokenGap = 4;
constexpr double tokenIconSide = 14;

class TokenView final : public Control {
    public:
    explicit TokenView(const SearchToken &token) {
        layer()->setCornerRadius(tokenHeight / 2);
        layer()->setCornerCurve(ipr::CornerCurve::Continuous);
        label_ = std::make_shared<Label>();
        label_->setText(token.text);
        label_->setFont(Font::systemFont(15));
        icon_ = std::make_shared<ImageView>(token.icon);
        icon_->setContentGravity(ipr::ContentGravity::ResizeAspect);
        hasIcon_ = token.icon != nullptr;
    }

    void install() {
        for (const std::shared_ptr<View> &view :
             {std::static_pointer_cast<View>(label_), std::static_pointer_cast<View>(icon_)}) {
            view->setUserInteractionEnabled(false);
            addSubview(view);
        }
    }

    void show(bool chosen, const std::optional<Color> &color) {
        const auto tint = color.value_or(tintColor());
        setBackgroundColor(chosen ? tint : tint.withAlphaComponent(0.18f));
        const auto text = chosen ? Color::white() : Color::label();
        label_->setTextColor(text);
        icon_->setTintColor(text);
    }

    ipr::Size sizeThatFits(ipr::Size) const override {
        const double text = std::ceil(label_->sizeThatFits({}).width);
        return {
            std::min(160.0, text + tokenPadding * 2 + (hasIcon_ ? tokenIconSide + tokenGap : 0)), tokenHeight
        };
    }

    protected:
    void layoutSubviews() override {
        Control::layoutSubviews();
        const auto size = bounds().size;
        const bool reversed =
            effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
        const double icon = hasIcon_ ? tokenIconSide + tokenGap : 0;
        const double width = std::max(0.0, size.width - tokenPadding * 2 - icon);
        icon_->setFrame(
            {reversed ? size.width - tokenPadding - tokenIconSide : tokenPadding,
             (size.height - tokenIconSide) / 2,
             tokenIconSide,
             tokenIconSide}
        );
        label_->setFrame({reversed ? tokenPadding : tokenPadding + icon, 0, width, size.height});
    }

    private:
    std::shared_ptr<Label> label_;
    std::shared_ptr<ImageView> icon_;
    bool hasIcon_ = false;
};
} // namespace

// The magnifying glass and the tokens, in place of the field's left view.
class SearchTextField::LeadingView final : public View {
    public:
    void install() {
        icon_ = std::make_shared<ImageView>(Image::systemNamed("magnifyingglass"));
        icon_->setContentGravity(ipr::ContentGravity::ResizeAspect);
        icon_->setTintColor(Color::secondaryLabel());
        icon_->setUserInteractionEnabled(false);
        addSubview(icon_);
    }

    void setTokens(const std::vector<SearchToken> &tokens, std::function<void(size_t)> choose) {
        for (const auto &view : views_) {
            view->removeFromSuperview();
        }
        views_.clear();
        for (size_t index = 0; index < tokens.size(); ++index) {
            auto view = std::make_shared<TokenView>(tokens[index]);
            view->install();
            view->addAction(
                [choose, index](const std::shared_ptr<Control> &) { choose(index); },
                ControlEvent::TouchUpInside
            );
            addSubview(view);
            views_.push_back(std::move(view));
        }
        setNeedsLayout();
    }

    void show(const std::optional<size_t> &selected, const std::optional<Color> &color) {
        for (size_t index = 0; index < views_.size(); ++index) {
            views_[index]->show(selected == index, color);
        }
    }

    // Only the tokens take touches; the rest is the field's.
    std::shared_ptr<View> hitTest(ipr::Point point) override {
        const auto hit = View::hitTest(point);
        return hit.get() == this ? nullptr : hit;
    }

    ipr::Size sizeThatFits(ipr::Size) const override {
        double width = iconSide + iconGap;
        for (const auto &view : views_) {
            width += view->sizeThatFits({}).width + tokenGap;
        }
        return {width, std::max(iconSide, tokenHeight)};
    }

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        const auto size = bounds().size;
        const bool reversed =
            effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
        const auto place = [&](View &view, double x, double width, double height) {
            view.setFrame({reversed ? size.width - x - width : x, (size.height - height) / 2, width, height});
        };
        place(*icon_, 0, iconSide, iconSide);
        double x = iconSide + iconGap;
        for (const auto &view : views_) {
            const double width = view->sizeThatFits({}).width;
            place(*view, x, width, tokenHeight);
            x += width + tokenGap;
        }
    }

    private:
    std::shared_ptr<ImageView> icon_;
    std::vector<std::shared_ptr<TokenView>> views_;
};

SearchTextField::SearchTextField() : leading_(std::make_shared<LeadingView>()) {
    leading_->install();
    setPlaceholder("Search");
    setClearButtonMode(TextFieldViewMode::WhileEditing);
    setLeftView(leading_, TextFieldViewMode::Always);
}

SearchTextField::~SearchTextField() = default;

void SearchTextField::setTokens(std::vector<SearchToken> tokens) {
    tokens_ = std::move(tokens);
    selected_.reset();
    tokensDidChange();
}

void SearchTextField::insertToken(SearchToken token, size_t index) {
    if (index > tokens_.size()) {
        throw std::out_of_range("A search token must follow the ones there are");
    }
    tokens_.insert(tokens_.begin() + static_cast<std::ptrdiff_t>(index), std::move(token));
    selected_.reset();
    tokensDidChange();
}

void SearchTextField::removeToken(size_t index) {
    if (index >= tokens_.size()) {
        throw std::out_of_range("The search has no such token");
    }
    tokens_.erase(tokens_.begin() + static_cast<std::ptrdiff_t>(index));
    selected_.reset();
    tokensDidChange();
}

void SearchTextField::setSelectedToken(std::optional<size_t> index) {
    if (index && *index >= tokens_.size()) {
        throw std::out_of_range("The search has no such token");
    }
    selected_ = index;
    leading_->show(selected_, tokenColor_);
}

void SearchTextField::setTokenBackgroundColor(std::optional<Color> color) {
    tokenColor_ = std::move(color);
    leading_->show(selected_, tokenColor_);
}

void SearchTextField::tokensDidChange() {
    leading_->setTokens(tokens_, [this](size_t index) {
        becomeFirstResponder();
        setSelectedToken(index);
    });
    leading_->show(selected_, tokenColor_);
    setNeedsLayout();
}

bool SearchTextField::handleKeyEvent(const KeyEvent &event) {
    if (event.pressed && !tokens_.empty() && !hasMarkedText()) {
        const auto range = selectedTextRange();
        const bool atStart = range.location == 0 && range.length == 0;
        if (event.key == Key::Delete && (selected_ || atStart)) {
            if (!selected_) {
                setSelectedToken(tokens_.size() - 1);
            } else {
                removeToken(*selected_);
                sendActionsForEvents(ControlEvent::EditingChanged, nullptr);
            }
            return true;
        }
        if (selected_ && event.key != Key::Unknown) {
            setSelectedToken(std::nullopt);
        }
    }
    return TextField::handleKeyEvent(event);
}

void SearchTextField::insertText(std::string_view text) {
    // Typing replaces the selected token, as it does the selected text.
    if (selected_) {
        removeToken(*selected_);
    }
    TextField::insertText(text);
}

void SearchTextField::firstResponderStatusDidChange(bool isFirstResponder) {
    TextField::firstResponderStatusDidChange(isFirstResponder);
    if (!isFirstResponder) {
        setSelectedToken(std::nullopt);
    }
}
} // namespace uiui
