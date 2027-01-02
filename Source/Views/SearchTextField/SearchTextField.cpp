//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Views/SearchTextField/SearchTextField.h"
#include "Source/Application/Internal/TelevisionMeasures.h"
#include "Morphglass/Text/Localization/Localization.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include "Morphglass/VisualEffects/GlassEffect.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace morphglass {
namespace {
constexpr double fieldHeight = 44;
// The room within the capsule, to the magnifying glass and to the clear button.
constexpr double leadingInset = 12;
constexpr double trailingInset = 10;
constexpr double fontSize = 17;
constexpr double iconGap = 7;
// Those of a television, in its search bar.
constexpr double televisionFontSize = 57;
constexpr double televisionIconSize = 50;
constexpr double televisionLeadingInset = 22;
constexpr double televisionIconGap = 36;
// The large scale of a symbol, that of a button's, against the medium one.
constexpr double largeSymbolScale = 1.28;
constexpr double floatingIconGap = 8;
constexpr double tokenRadius = 4;
constexpr double tokenPadding = 4;
constexpr double tokenGap = 4;
// Beyond its text above and below.
constexpr double tokenMargin = 2;
// Of the room that a token has among the text.
constexpr double tokenLeading = 5.0 / 3;
constexpr double tokenTrailing = 4.0 / 3;
constexpr double tokenIconSide = 15;

class TokenView final : public Control {
    public:
    explicit TokenView(const SearchToken &token) {
        layer()->setCornerRadius(tokenRadius);
        layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
        label_ = std::make_shared<Label>();
        label_->setText(token.text);
        label_->setFont(Font::systemFont(fontSize));
        label_->setTextColor(Color::white());
        icon_ = std::make_shared<ImageView>(token.icon);
        icon_->setContentGravity(lightmorph::ContentGravity::ResizeAspect);
        icon_->setTintColor(Color::white());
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
        setBackgroundColor(chosen ? tintColor() : color.value_or(Color::systemGray()));
    }

    lightmorph::Size sizeThatFits(lightmorph::Size) const override {
        const auto text = label_->sizeThatFits({});
        return {
            std::min(
                160.0, std::ceil(text.width) + tokenPadding * 2 + (hasIcon_ ? tokenIconSide + tokenGap : 0)
            ),
            text.height + 2 * tokenMargin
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
        icon_ = std::make_shared<ImageView>();
        setWeight(ImageSymbolWeight::Regular);
        icon_->setContentGravity(lightmorph::ContentGravity::Center);
        icon_->setTintColor(Color::label());
        icon_->setUserInteractionEnabled(false);
        addSubview(icon_);
    }

    void setWeight(ImageSymbolWeight weight) {
        weight_ = weight;
        updateImage();
    }

    void setPointSize(double size) {
        if (size == pointSize_) {
            return;
        }
        pointSize_ = size;
        updateImage();
        setNeedsLayout();
    }

    void setGap(double gap) {
        gap_ = gap;
        setNeedsLayout();
    }

    // The symbol of a button in the middle of a field of this side.
    void collapse(std::optional<double> side) {
        const double middle = side.value_or(collapsed_.value_or(0)) / 2 - leadingInset - iconSize().width / 2;
        collapsed_ = side;
        const auto transform = [&](double scale, double offset) {
            const bool reversed =
                effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
            icon_->setTransform(
                lightmorph::concat(
                    lightmorph::Transform3D::scale(scale, scale, 1),
                    lightmorph::Transform3D::translation(reversed ? -offset : offset, 0, 0)
                )
            );
        };
        // The other drawing begins as large as this one is, and goes to its own size.
        performWithoutAnimation([&] {
            updateImage();
            const auto drawn = icon_->sizeThatFits({});
            icon_->setBounds({0, 0, drawn.width, drawn.height});
            transform(side ? 1 / largeSymbolScale : largeSymbolScale, side ? 0 : middle);
        });
        transform(1, side ? middle : 0);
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
    std::shared_ptr<View> hitTest(lightmorph::Point point) override {
        const auto hit = View::hitTest(point);
        return hit.get() == this ? nullptr : hit;
    }

    lightmorph::Size sizeThatFits(lightmorph::Size) const override {
        const auto icon = iconSize();
        lightmorph::Size size{icon.width + gap_, icon.height};
        for (const auto &view : views_) {
            const auto token = view->sizeThatFits({});
            size.width += tokenLeading + token.width + tokenTrailing;
            size.height = std::max(size.height, token.height);
        }
        return size;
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
        // A larger one has the same middle, and is transformed.
        const auto image = iconSize();
        const auto drawn = icon_->sizeThatFits({});
        icon_->setBounds({0, 0, drawn.width, drawn.height});
        icon_->setCenter({reversed ? size.width - image.width / 2 : image.width / 2, size.height / 2});
        double x = image.width + gap_;
        for (const auto &view : views_) {
            const auto token = view->sizeThatFits({});
            x += tokenLeading;
            place(*view, x, token.width, token.height);
            x += token.width + tokenTrailing;
        }
    }

    private:
    void updateImage() {
        icon_->setImage(
            Image::systemNamed(
                "magnifyingglass",
                collapsed_ ? ImageSymbolConfiguration::withPointSize(
                                 pointSize_, ImageSymbolWeight::Medium, ImageSymbolScale::Large
                             )
                           : ImageSymbolConfiguration::withPointSize(pointSize_, weight_)
            )
        );
    }

    // That of the field's.
    lightmorph::Size iconSize() const {
        const auto size = icon_->sizeThatFits({});
        const double scale = collapsed_ ? largeSymbolScale : 1;
        return {size.width / scale, size.height / scale};
    }

    std::shared_ptr<ImageView> icon_;
    std::vector<std::shared_ptr<TokenView>> views_;
    ImageSymbolWeight weight_ = ImageSymbolWeight::Regular;
    std::optional<double> collapsed_;
    double gap_ = iconGap;
    double pointSize_ = fontSize;
};

SearchTextField::SearchTextField() : leading_(std::make_shared<LeadingView>()) {
    leading_->install();
    setPlaceholder(Localization::text("Search"));
    setTextInputTraits({.returnKeyType = ReturnKeyType::Search});
    setClearButtonMode(TextFieldViewMode::WhileEditing);
    setLeftView(leading_, TextFieldViewMode::Always);
    setContentInsets(leadingInset, trailingInset);
    setBorderStyle(TextFieldBorderStyle::RoundedRect);
}

void SearchTextField::traitCollectionDidChange(const TraitCollection &previous) {
    TextField::traitCollectionDidChange(previous);
    const bool television = inBar_ && detail::isTelevision(traitCollection());
    if (std::exchange(television_, television) == television) {
        return;
    }
    setFont(
        television ? Font::systemFont(televisionFontSize, FontWeight::Bold)
                   : Font::systemFont(fontSize, FontWeight::Medium)
    );
    setPlaceholderColor(television ? Color::tertiaryLabel() : Color::secondaryLabel());
    leading_->setPointSize(television ? televisionIconSize : fontSize);
    leading_->setGap(television ? televisionIconGap : iconGap);
    setContentInsets(television ? televisionLeadingInset : leadingInset, trailingInset);
}

std::optional<FocusEffect> SearchTextField::focusEffect() const {
    auto effect = TextField::focusEffect();
    if (effect && television_) {
        // It has the room around its text itself.
        const auto size = bounds().size;
        effect->rect = {0, 0, size.width, size.height};
        effect->cornerRadius = size.height / 2;
    }
    return effect;
}

void SearchTextField::joinBar() {
    inBar_ = true;
    setBorderStyle(TextFieldBorderStyle::None);
    setFont(Font::systemFont(fontSize, FontWeight::Medium));
    setPlaceholderColor(Color::secondaryLabel());
    setClearButtonColor(Color::label());
    leading_->setWeight(ImageSymbolWeight::Medium);
}

void SearchTextField::setBarPointSize(double size) {
    if (television_ || font().pointSize() == size) {
        return;
    }
    setFont(Font::systemFont(size, FontWeight::Medium));
    leading_->setPointSize(size);
}

void SearchTextField::setFloating(bool floating) {
    leading_->setGap(floating ? floatingIconGap : iconGap);
    setNeedsLayout();
}

void SearchTextField::setCollapsed(std::optional<double> side) {
    if (std::exchange(collapsed_, side) != side) {
        leading_->collapse(side);
        setNeedsLayout();
    }
}

bool SearchTextField::hasGlass() const {
    return borderStyle() == TextFieldBorderStyle::RoundedRect &&
           traitCollection().userInterfaceIdiom != UserInterfaceIdiom::Mac &&
           !detail::isTelevision(traitCollection());
}

bool SearchTextField::drawsBorder() const {
    return TextField::drawsBorder() && !hasGlass();
}

lightmorph::Size SearchTextField::sizeThatFits(lightmorph::Size size) const {
    const auto fitted = TextField::sizeThatFits(size);
    return {fitted.width, hasGlass() ? fieldHeight : fitted.height};
}

void SearchTextField::layoutSubviews() {
    TextField::layoutSubviews();
    const bool glass = hasGlass();
    if (glass && !glass_) {
        glass_ = std::make_shared<VisualEffectView>(GlassEffect::effectWithStyle(GlassEffectStyle::Regular));
        glass_->setUserInteractionEnabled(false);
        insertSubview(glass_, 0);
    }
    if (glass_) {
        const auto size = bounds().size;
        glass_->setHidden(!glass);
        glass_->setContinuousCornerRadius(size.height / 2);
        glass_->setFrame({0, 0, size.width, size.height});
    }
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

void SearchTextField::setSymbolPointSize(double size) {
    leading_->setPointSize(size);
    leading_->setGap(iconGap * size / fontSize);
    setNeedsLayout();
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
} // namespace morphglass
