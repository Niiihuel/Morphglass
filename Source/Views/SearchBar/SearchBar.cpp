//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "UiUi/Views/SearchBar/SearchBar.h"
#include "Source/Animation/ViewAnimation/Internal/ViewAnimationState.h"
#include "UiUi/Views/Button/Button.h"
#include "UiUi/Views/SegmentedControl/SegmentedControl.h"
#include "UiUi/Views/VisualEffectView/VisualEffectView.h"
#include "UiUi/VisualEffects/GlassEffect.h"
#include <algorithm>
#include <cmath>

namespace uiui {
namespace {
constexpr double fieldHeight = 44;
constexpr double sideMargin = 8;
constexpr double verticalMargin = 6;
// With the scopes, whose margin is below them.
constexpr double scopeTopMargin = 10;
constexpr double scopeBottomMargin = 8;
constexpr double scopeHeight = 32;
constexpr double scopeGap = 17;
constexpr double cancelGap = 11;
constexpr double bookmarkMargin = 6;
constexpr double symbolSize = 17;
} // namespace

SearchBar::SearchBar()
    : field_(std::make_shared<SearchTextField>()), cancel_(std::make_shared<Button>(ButtonType::System)),
      scope_(std::make_shared<SegmentedControl>()) {
    auto effect = GlassEffect::effectWithStyle(GlassEffectStyle::Regular);
    effect->setInteractive(true);
    background_ = std::make_shared<VisualEffectView>(effect);
    background_->contentView()->addSubview(field_);
    field_->joinBar();
    auto configuration = ButtonConfiguration::glass();
    configuration.image = Image::systemNamed(
        "xmark",
        ImageSymbolConfiguration::withPointSize(
            symbolSize, ImageSymbolWeight::Medium, ImageSymbolScale::Large
        )
    );
    configuration.contentInsets = {};
    configuration.foregroundColor = Color::label();
    cancel_->setConfiguration(std::move(configuration));
    cancel_->setKeyboardShortcut(KeyCommand{.key = Key::Escape, .modifiers = 0});
    cancel_->setAlpha(0);
    cancel_->setHidden(true);
    scope_->joinGlass();
    scopeGlass_ = std::make_shared<VisualEffectView>(GlassEffect::effectWithStyle(GlassEffectStyle::Regular));
    scopeGlass_->setContinuousCornerRadius(scopeHeight / 2);
    scopeGlass_->contentView()->addSubview(scope_);
    scopeGlass_->setHidden(true);
}

void SearchBar::embed() {
    embedded_ = true;
    setNeedsLayout();
}

void SearchBar::updateCancelButton() {
    cancel_->setEnabled(embedded_ || field_->isEditing());
}

void SearchBar::setShowsBookmarkButton(bool shows) {
    if (shows == showsBookmarkButton()) {
        return;
    }
    std::shared_ptr<Button> button;
    if (shows) {
        button = std::make_shared<Button>(ButtonType::System);
        ButtonConfiguration configuration;
        configuration.image = Image::systemNamed(
            "book", ImageSymbolConfiguration::withPointSize(symbolSize, ImageSymbolWeight::Medium)
        );
        configuration.foregroundColor = Color::label();
        configuration.contentInsets = {0, 0, 0, bookmarkMargin};
        button->setConfiguration(std::move(configuration));
        button->setAction([this](const auto &) {
            if (const auto observer = delegate()) {
                observer->searchBarBookmarkButtonClicked(*this);
            }
        });
    }
    field_->setRightView(std::move(button), TextFieldViewMode::Always);
}

void SearchBar::installActions() {
    const std::weak_ptr<SearchBar> weak = std::static_pointer_cast<SearchBar>(shared_from_this());
    const auto notify = [weak](auto method) {
        return [weak, method](const auto &) {
            if (const auto bar = weak.lock()) {
                if (const auto observer = bar->delegate()) {
                    (observer.get()->*method)(*bar);
                }
            }
        };
    };
    field_->addAction(
        [weak](const auto &) {
            if (const auto bar = weak.lock()) {
                bar->updateCancelButton();
            }
        },
        ControlEvent::EditingDidBegin | ControlEvent::EditingDidEnd
    );
    field_->addAction(
        notify(&SearchBarDelegate::searchBarTextDidBeginEditing), ControlEvent::EditingDidBegin
    );
    field_->addAction(notify(&SearchBarDelegate::searchBarTextDidEndEditing), ControlEvent::EditingDidEnd);
    field_->addAction(
        notify(&SearchBarDelegate::searchBarSearchButtonClicked), ControlEvent::EditingDidEndOnExit
    );
    field_->addAction(
        [weak](const auto &) {
            if (const auto bar = weak.lock()) {
                if (const auto observer = bar->delegate()) {
                    observer->searchBarTextDidChange(*bar, bar->text());
                }
            }
        },
        ControlEvent::EditingChanged
    );
    cancel_->setAction(notify(&SearchBarDelegate::searchBarCancelButtonClicked));
    scope_->addAction(
        [weak](const auto &) {
            if (const auto bar = weak.lock()) {
                if (const auto observer = bar->delegate()) {
                    observer->searchBarSelectedScopeButtonIndexDidChange(
                        *bar, bar->selectedScopeButtonIndex()
                    );
                }
            }
        },
        ControlEvent::ValueChanged
    );
}

bool SearchBar::showsCancelButton() const {
    return showsCancelButton_;
}

void SearchBar::setShowsCancelButton(bool shows, bool animated) {
    if (showsCancelButton_ == shows) {
        return;
    }
    showsCancelButton_ = shows;
    const auto change = [this] {
        cancel_->setAlpha(showsCancelButton_ ? 1 : 0);
        setNeedsLayout();
        layoutIfNeeded();
    };
    if (!animated || !window()) {
        cancel_->setHidden(!shows);
        change();
        return;
    }
    cancel_->setHidden(false);
    View::animateSpring(
        0.4,
        0,
        0,
        0,
        {},
        change,
        [weak = std::weak_ptr(std::static_pointer_cast<SearchBar>(shared_from_this()))](bool) {
            if (const auto bar = weak.lock(); bar && !bar->showsCancelButton_) {
                bar->cancel_->setHidden(true);
            }
        }
    );
}

void SearchBar::setShowsScopeBar(bool shows) {
    showsScopeBar_ = shows;
    setNeedsLayout();
}

void SearchBar::setScopeButtonTitles(std::vector<std::string> titles) {
    const size_t index = selectedScopeButtonIndex();
    titles_ = std::move(titles);
    std::vector<Segment> segments;
    for (const auto &title : titles_) {
        segments.push_back({title, nullptr});
    }
    scope_->setSegments(std::move(segments));
    if (!titles_.empty()) {
        setSelectedScopeButtonIndex(std::min(index, titles_.size() - 1));
    }
    setNeedsLayout();
}

size_t SearchBar::selectedScopeButtonIndex() const {
    return scope_->selectedSegmentIndex().value_or(0);
}

void SearchBar::setSelectedScopeButtonIndex(size_t index, bool animated) {
    if (index < titles_.size()) {
        scope_->setSelectedSegmentIndex(index, animated);
    }
}

double SearchBar::scopeRoom() const {
    return showsScopeBar_ && !titles_.empty() ? scopeGap + scopeHeight : 0;
}

ipr::Size SearchBar::sizeThatFits(ipr::Size size) const {
    const double scope = scopeRoom();
    const double margins = embedded_   ? 0
                           : scope > 0 ? scopeTopMargin + scopeBottomMargin
                                       : 2 * verticalMargin;
    return {std::isfinite(size.width) ? size.width : 320, fieldHeight + scope + margins};
}

void SearchBar::layoutSubviews() {
    View::layoutSubviews();
    if (!background_->superview()) {
        addSubview(background_);
        addSubview(cancel_);
        addSubview(scopeGlass_);
        installActions();
    }
    updateCancelButton();
    const bool rtl = effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    // The bar lays itself out during its own animations, so it goes by where they end.
    const auto size = detail::ViewAnimationState::finalBounds(*this).size;
    const double scope = scopeRoom();
    const double side = embedded_ ? 0 : sideMargin;
    const double top = embedded_ ? 0 : scope > 0 ? scopeTopMargin : verticalMargin;
    const double height = embedded_ ? std::max(0.0, size.height - scope) : fieldHeight;
    const double width = std::max(0.0, size.width - 2 * side);
    const auto place = [&](double x, double y, double itemWidth, double itemHeight) {
        return ipr::Rect{side + (rtl ? width - x - itemWidth : x), y, itemWidth, itemHeight};
    };
    const double fieldWidth = std::max(0.0, width - (showsCancelButton_ ? height + cancelGap : 0));
    background_->setContinuousCornerRadius(height / 2);
    background_->setFrame(place(0, top, fieldWidth, height));
    field_->setFrame({0, 0, fieldWidth, height});
    // The way out comes from beyond the edge that the field leaves.
    cancel_->setFrame(place(width - height + (showsCancelButton_ ? 0 : height / 2), top, height, height));
    scopeGlass_->setHidden(scope <= 0);
    scopeGlass_->setFrame(place(0, top + height + scopeGap, width, scopeHeight));
    scope_->setFrame({0, 0, width, scopeHeight});
}
} // namespace uiui
