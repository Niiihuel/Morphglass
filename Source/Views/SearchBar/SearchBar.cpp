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
constexpr double barHeight = 44;
constexpr double scopeHeight = 32;
constexpr double gap = 8;
// The field's room within its capsule: the magnifying glass and the clear button keep to its round ends.
constexpr double leadingInset = 12;
constexpr double trailingInset = 6;
} // namespace

SearchBar::SearchBar()
    : field_(std::make_shared<SearchTextField>()), cancel_(std::make_shared<Button>(ButtonType::System)),
      scope_(std::make_shared<SegmentedControl>()) {
    auto effect = GlassEffect::effectWithStyle(GlassEffectStyle::Regular);
    effect->setInteractive(true);
    background_ = std::make_shared<VisualEffectView>(effect);
    background_->setContinuousCornerRadius(barHeight / 2);
    background_->contentView()->addSubview(field_);
    auto configuration = ButtonConfiguration::glass();
    configuration.image = Image::systemNamed("xmark");
    configuration.contentInsets = {};
    cancel_->setConfiguration(std::move(configuration));
    cancel_->setKeyboardShortcut(KeyCommand{.key = Key::Escape, .modifiers = 0});
    cancel_->setAlpha(0);
    cancel_->setHidden(true);
    scope_->setHidden(true);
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

std::shared_ptr<View> SearchBar::hitTest(ipr::Point point) {
    const auto hit = View::hitTest(point);
    if (hit.get() == this && field_->isEnabled() && point.y >= 0 && point.y <= barHeight) {
        if (std::abs(point.x - background_->center().x) <= background_->bounds().size.width / 2) {
            return field_;
        }
    }
    // The glass around the field is part of it.
    if (hit && (hit == background_ || hit == background_->contentView()) && field_->isEnabled()) {
        return field_;
    }
    return hit;
}

ipr::Size SearchBar::sizeThatFits(ipr::Size size) const {
    return {
        std::isfinite(size.width) ? size.width : 320,
        barHeight + (showsScopeBar_ && !titles_.empty() ? scopeHeight + gap : 0)
    };
}

void SearchBar::layoutSubviews() {
    View::layoutSubviews();
    if (!background_->superview()) {
        addSubview(background_);
        addSubview(cancel_);
        addSubview(scope_);
        installActions();
    }
    const bool rtl = effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    // The bar lays itself out during its own animations, so it goes by where they end.
    const double width = detail::ViewAnimationState::finalBounds(*this).size.width;
    const double cancel = showsCancelButton_ ? barHeight + gap : 0;
    const double fieldWidth = std::max(0., width - cancel);
    background_->setFrame({rtl ? cancel : 0, 0, fieldWidth, barHeight});
    const double inner = std::max(0., fieldWidth - leadingInset - trailingInset);
    field_->setFrame({rtl ? trailingInset : leadingInset, 0, inner, barHeight});
    // The way out comes from beyond the edge that the field leaves.
    const double away = showsCancelButton_ ? 0 : barHeight / 2;
    cancel_->setFrame({rtl ? -away : width - barHeight + away, 0, barHeight, barHeight});
    scope_->setHidden(!showsScopeBar_ || titles_.empty());
    scope_->setFrame({0, barHeight + gap, width, scopeHeight});
}
} // namespace uiui
