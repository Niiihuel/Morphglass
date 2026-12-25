//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "UiUi/Views/SearchBar/SearchBar.h"
#include "UiUi/Views/Button/Button.h"
#include "UiUi/Views/ImageView/ImageView.h"
#include "UiUi/Views/SegmentedControl/SegmentedControl.h"
#include <algorithm>
#include <cmath>

namespace uiui {
namespace {
constexpr double fieldHeight = 36;
constexpr double barHeight = 44;
constexpr double scopeHeight = 32;
constexpr double gap = 8;
} // namespace

SearchBar::SearchBar()
    : field_(std::make_shared<TextField>()), background_(std::make_shared<View>()),
      searchIcon_(std::make_shared<ImageView>(Image::systemNamed("magnifyingglass"))),
      cancel_(std::make_shared<Button>(ButtonType::System)), scope_(std::make_shared<SegmentedControl>()) {
    background_->setBackgroundColor(Color::tertiarySystemFill());
    background_->layer()->setCornerRadius(10);
    background_->setUserInteractionEnabled(false);
    searchIcon_->setTintColor(Color::secondaryLabel());
    searchIcon_->setUserInteractionEnabled(false);
    field_->setPlaceholder("Search");
    field_->setClearButtonMode(TextFieldViewMode::WhileEditing);
    cancel_->setTitle("Cancel");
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
    return !cancel_->isHidden();
}

void SearchBar::setShowsCancelButton(bool shows) {
    cancel_->setHidden(!shows);
    setNeedsLayout();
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
    if (!field_->superview()) {
        addSubview(background_);
        addSubview(searchIcon_);
        addSubview(field_);
        addSubview(cancel_);
        addSubview(scope_);
        installActions();
    }
    const bool rtl = effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    const double width = bounds().size.width;
    const double cancelWidth =
        showsCancelButton() ? std::min(width / 2, std::ceil(cancel_->sizeThatFits({width, barHeight}).width))
                            : 0;
    const double fieldWidth = std::max(0., width - (showsCancelButton() ? cancelWidth + gap : 0));
    const double x = rtl ? width - fieldWidth : 0;
    const double y = (barHeight - fieldHeight) / 2;
    background_->setFrame({x, y, fieldWidth, fieldHeight});
    searchIcon_->setHidden(fieldWidth < 36);
    searchIcon_->setFrame({rtl ? x + fieldWidth - 25 : x + gap, (barHeight - 17) / 2, 17, 17});
    const double leading = searchIcon_->isHidden() ? 0 : 31;
    field_->setFrame({x + (rtl ? 4 : leading), y, std::max(0., fieldWidth - leading - 4), fieldHeight});
    cancel_->setFrame({rtl ? 0 : width - cancelWidth, 0, cancelWidth, barHeight});
    scope_->setHidden(!showsScopeBar_ || titles_.empty());
    scope_->setFrame({0, barHeight + 4, width, scopeHeight});
}
} // namespace uiui
