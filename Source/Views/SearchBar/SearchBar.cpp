//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Views/SearchBar/SearchBar.h"
#include "Source/Animation/ViewAnimation/Internal/ViewAnimationState.h"
#include "Source/Application/Internal/TelevisionMeasures.h"
#include "Source/Views/SearchBar/Internal/SearchKeyboard.h"
#include "Morphglass/Gestures/TapGestureRecognizer/TapGestureRecognizer.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/SegmentedControl/SegmentedControl.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include "Morphglass/VisualEffects/GlassEffect.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace morphglass {
namespace {
constexpr double fieldHeight = 44;
constexpr double floatingFieldHeight = 48;
constexpr double floatingCancelGap = 12;
constexpr double sideMargin = 8;
constexpr double verticalMargin = 6;
// With the scopes, whose margin is below them.
constexpr double scopeTopMargin = 10;
constexpr double scopeBottomMargin = 8;
constexpr double scopeHeight = 32;
constexpr double scopeGap = 17;
// Of each, and of all of them where there is room.
constexpr double scopeWidth = 178;
constexpr double minimumScopesWidth = 390;
// The scopes come with what makes room for them, and leave before it has moved.
constexpr double scopeEntranceDuration = 0.383;
constexpr double scopeExitDuration = 0.12;
constexpr double barOpacity = 0.96;
// Of the field's height.
constexpr double cancelGap = 0.25;
// How large the way out of a floating bar comes and goes.
constexpr double materializationScale = 1.2;
// A field that hides has lost its text at this part of its height, as measured in Apple's.
constexpr double textlessHeight = 0.8;
constexpr double bookmarkMargin = 6;
constexpr double symbolSize = 17;
// Of a television, whose rows are one under the other.
constexpr double televisionFieldHeight = 70;
constexpr double televisionKeyboardTop = 104;
constexpr double televisionRowSpacing = 40;
constexpr double televisionScopeHeight = 84;
// The letters of a narrower one could not be read, and its field opens the system's keyboard.
constexpr double televisionKeyboardMinimumWidth = 900;
// Of the way out while there is nothing to leave.
constexpr float disabledOpacity = 0.25f;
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
    cancel_->setAutomaticallyUpdatesConfiguration(false);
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
    displayCancelButton(false);
    setNeedsLayout();
}

void SearchBar::setFloating(bool floating) {
    if (floating == floating_) {
        return;
    }
    floating_ = floating;
    field_->setFloating(floating);
    if (!cancelDisplayed_) {
        const double scale = floating ? materializationScale : 1;
        cancel_->setTransform(lightmorph::Transform3D::scale(scale, scale, 1));
    }
}

void SearchBar::setCollapsed(bool collapsed) {
    if (collapsed && !opening_) {
        const auto tap = std::make_shared<TapGestureRecognizer>();
        tap->addTarget(std::static_pointer_cast<SearchBar>(shared_from_this()), &SearchBar::open);
        background_->addGestureRecognizer(tap);
        opening_ = tap;
    }
    if (opening_) {
        opening_->setEnabled(collapsed);
    }
    if (collapsed) {
        // The way out is gone before the field is as small as it.
        performWithoutAnimation([this] { cancel_->setAlpha(0); });
    }
    field_->setCollapsed(collapsed ? std::optional(sizeThatFits({}).height) : std::nullopt);
}

void SearchBar::open() {
    field_->becomeFirstResponder();
}

void SearchBar::setScopeRow(const lightmorph::Rect &row, double rise) {
    scopeRise_ = rise;
    if (row != scopeRow_) {
        scopeRow_ = row;
        setNeedsLayout();
    }
}

bool SearchBar::pointInside(lightmorph::Point point) const {
    if (embedded_ && hasScopes()) {
        const auto inScopes = convertPointToView(point, scopeGlass_);
        if (inScopes && scopeGlass_->pointInside(*inScopes)) {
            return true;
        }
    }
    return View::pointInside(point);
}

void SearchBar::updateCancelButton() {
    const bool enabled = embedded_ || field_->isEditing();
    auto configuration = *cancel_->configuration();
    if (configuration.foregroundColor && cancel_->isEnabled() == enabled) {
        return;
    }
    cancel_->setEnabled(enabled);
    configuration.foregroundColor = Color::label().withAlphaComponent(enabled ? 1 : disabledOpacity);
    cancel_->setConfiguration(std::move(configuration));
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
            "book",
            ImageSymbolConfiguration::withPointSize(
                symbolSize, ImageSymbolWeight::Regular, ImageSymbolScale::Medium
            )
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
    showsCancelButton_ = shows;
    displayCancelButton(animated);
}

bool SearchBar::displaysCancelButton() const {
    return showsCancelButton_ && !detail::isTelevision(traitCollection()) &&
           (embedded_ || traitCollection().userInterfaceIdiom != UserInterfaceIdiom::Pad);
}

void SearchBar::displayCancelButton(bool animated) {
    const bool shows = displaysCancelButton();
    if (cancelDisplayed_ == shows) {
        return;
    }
    cancelDisplayed_ = shows;
    const auto change = [this] {
        cancel_->setAlpha(cancelDisplayed_ ? 1 : 0);
        const double scale = floating_ && !cancelDisplayed_ ? materializationScale : 1;
        cancel_->setTransform(lightmorph::Transform3D::scale(scale, scale, 1));
        setNeedsLayout();
        layoutIfNeeded();
    };
    if (!animated || !window()) {
        cancel_->setHidden(!shows);
        change();
        return;
    }
    cancel_->setHidden(false);
    const auto finish = [weak =
                             std::weak_ptr(std::static_pointer_cast<SearchBar>(shared_from_this()))](bool) {
        if (const auto bar = weak.lock(); bar && !bar->cancelDisplayed_) {
            bar->cancel_->setHidden(true);
        }
    };
    if (floating_) {
        View::animateSpring(0.26, 0.1, 0, 0, {}, change, finish);
    } else if (embedded_) {
        View::animateSpring(0.34, 0.2, 0, 0, {}, change, finish);
    } else {
        View::animate(0.4, 0, {}, change, finish);
    }
}

void SearchBar::traitCollectionDidChange(const TraitCollection &previous) {
    View::traitCollectionDidChange(previous);
    if (previous.userInterfaceIdiom != traitCollection().userInterfaceIdiom) {
        displayCancelButton(false);
        setNeedsLayout();
    }
}

void SearchBar::setSearchBarStyle(SearchBarStyle style) {
    style_ = style;
    setNeedsLayout();
}

void SearchBar::setShowsScopeBar(bool shows) {
    if (std::exchange(showsScopeBar_, shows) == shows) {
        return;
    }
    setNeedsLayout();
    // The room for them is up to what it is in.
    if (const auto container = superview()) {
        container->setNeedsLayout();
    }
}

void SearchBar::displayScopes(bool shows, bool animated) {
    if (shows == showsScopeBar_) {
        return;
    }
    setShowsScopeBar(shows);
    if (!animated || !window()) {
        return;
    }
    if (shows && !std::exchange(scopesLeave_, false)) {
        View::performWithoutAnimation([&] { scopeGlass_->setAlpha(0); });
    }
    scopesLeave_ = !shows;
    View::animate(
        shows ? scopeEntranceDuration : scopeExitDuration,
        0,
        {},
        [&] { scopeGlass_->setAlpha(shows ? 1 : 0); },
        [weak = std::weak_ptr(std::static_pointer_cast<SearchBar>(shared_from_this()))](bool) {
            if (const auto bar = weak.lock(); bar && std::exchange(bar->scopesLeave_, false)) {
                bar->scopeGlass_->setAlpha(1);
                bar->scopeGlass_->setHidden(true);
                bar->setNeedsLayout();
            }
        }
    );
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
    return hasScopes() && !embedded_ ? scopeGap + scopeHeight : 0;
}

lightmorph::Size SearchBar::sizeThatFits(lightmorph::Size size) const {
    if (detail::isTelevision(traitCollection())) {
        const double width = std::isfinite(size.width) ? size.width : 320;
        const double height = width < televisionKeyboardMinimumWidth
                                  ? televisionFieldHeight
                                  : televisionKeyboardTop + detail::SearchKeyboard::height;
        return {width, height + (hasScopes() ? televisionRowSpacing + televisionScopeHeight : 0)};
    }
    const double scope = scopeRoom();
    const double margins = embedded_   ? 0
                           : scope > 0 ? scopeTopMargin + scopeBottomMargin
                                       : 2 * verticalMargin;
    // A phone on its side has the bar's.
    const double field = floating_ && traitCollection().verticalSizeClass != UserInterfaceSizeClass::Compact
                             ? floatingFieldHeight
                             : fieldHeight;
    return {std::isfinite(size.width) ? size.width : 320, field + scope + margins};
}

void SearchBar::layoutForTelevision(lightmorph::Size size) {
    if (!keyboard_) {
        keyboard_ = detail::SearchKeyboard::create([this](const std::string &text) {
            auto changed = field_->text();
            if (text.empty()) {
                // To the beginning of the last character.
                while (!changed.empty() && (static_cast<unsigned char>(changed.back()) & 0xC0) == 0x80) {
                    changed.pop_back();
                }
                if (!changed.empty()) {
                    changed.pop_back();
                }
            } else {
                changed += text;
            }
            field_->setText(changed);
            field_->sendActionsForControlEvents(ControlEvent::EditingChanged);
        });
        addSubview(keyboard_);
        background_->setEffect(nullptr);
    }
    for (const auto &view : {barBackground_, lines_[0], lines_[1]}) {
        view->setHidden(true);
    }
    background_->setFrame({0, 0, size.width, televisionFieldHeight});
    field_->setFrame({0, 0, size.width, televisionFieldHeight});
    keyboard_->setHidden(size.width < televisionKeyboardMinimumWidth);
    keyboard_->setFrame({0, televisionKeyboardTop, size.width, detail::SearchKeyboard::height});
    scopeGlass_->setHidden(!hasScopes());
    const double width = std::min(size.width, scope_->sizeThatFits({}).width);
    scopeGlass_->setContinuousCornerRadius(televisionScopeHeight / 2);
    scopeGlass_->setFrame({0, size.height - televisionScopeHeight, width, televisionScopeHeight});
    scope_->setFrame({0, 0, width, televisionScopeHeight});
}

void SearchBar::layoutSubviews() {
    View::layoutSubviews();
    if (!background_->superview()) {
        barBackground_ = std::make_shared<View>();
        barBackground_->setUserInteractionEnabled(false);
        barBackground_->setBackgroundColor(Color::systemBackground().withAlphaComponent(barOpacity));
        addSubview(barBackground_);
        for (auto &line : lines_) {
            line = std::make_shared<View>();
            line->setUserInteractionEnabled(false);
            line->setBackgroundColor(Color::separator());
            addSubview(line);
        }
        addSubview(background_);
        addSubview(cancel_);
        addSubview(scopeGlass_);
        installActions();
    }
    updateCancelButton();
    const bool rtl = effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    // The bar lays itself out during its own animations, so it goes by where they end.
    const auto size = detail::ViewAnimationState::finalBounds(*this).size;
    if (detail::isTelevision(traitCollection())) {
        layoutForTelevision(size);
        return;
    }
    const double scope = scopeRoom();
    const double side = embedded_ ? 0 : sideMargin;
    const double top = embedded_ ? 0 : scope > 0 ? scopeTopMargin : verticalMargin;
    const double height = embedded_ ? size.height : fieldHeight;
    const double width = std::max(0.0, size.width - 2 * side);
    const auto place = [&](double x, double y, double itemWidth, double itemHeight) {
        return lightmorph::Rect{side + (rtl ? width - x - itemWidth : x), y, itemWidth, itemHeight};
    };
    const double gap = floating_ ? floatingCancelGap : height * cancelGap;
    const double fieldWidth = std::max(0.0, width - (cancelDisplayed_ ? height + gap : 0));
    background_->setContinuousCornerRadius(height / 2);
    background_->setFrame(place(0, top, fieldWidth, height));
    field_->setFrame({0, 0, fieldWidth, height});
    if (embedded_) {
        // A bar that hides under the title it is below loses its text, and keeps its shape to the end.
        background_->setAlpha(height > 0 ? 1 : 0);
        background_->contentView()->setAlpha(
            std::clamp(
                (height / wholeHeight_.value_or(fieldHeight) - textlessHeight) / (1 - textlessHeight),
                0.0,
                1.0
            )
        );
    }
    const auto cancel = place(width - height, top, height, height);
    cancel_->setBounds({0, 0, height, height});
    cancel_->setCenter({cancel.origin.x + height / 2, cancel.origin.y + height / 2});
    scopeGlass_->setHidden((!hasScopes() || height <= 0) && !scopesLeave_);
    const auto row = embedded_ ? scopeRow_ : place(0, top + height + scopeGap, width, scopeHeight);
    const double scopesWidth = std::min(
        row.size.width, std::max(minimumScopesWidth, scopeWidth * static_cast<double>(titles_.size()))
    );
    const auto placeScopes = [&](double rise) {
        scopeGlass_->setContinuousCornerRadius(row.size.height / 2);
        scopeGlass_->setFrame(
            {row.origin.x + std::floor((row.size.width - scopesWidth) / 2),
             row.origin.y - rise,
             scopesWidth,
             row.size.height}
        );
        scope_->setFrame({0, 0, scopesWidth, row.size.height});
    };
    // While they are hidden they wait where they come from.
    if (hasScopes() || scopesLeave_) {
        placeScopes(0);
    } else {
        View::performWithoutAnimation([&] { placeScopes(scopeRise_); });
    }
    const bool barred = !embedded_ && style_ != SearchBarStyle::Minimal &&
                        traitCollection().userInterfaceIdiom != UserInterfaceIdiom::Mac;
    const double line = 1 / std::max(1.0, traitCollection().displayScale);
    barBackground_->setHidden(!barred);
    barBackground_->setFrame({0, line, size.width, std::max(0.0, size.height - (scope > 0 ? 1 : 2) * line)});
    for (size_t index = 0; index < lines_.size(); ++index) {
        // The scopes go on into what is below the bar.
        lines_[index]->setHidden(!barred || (index == 1 && scope > 0));
        lines_[index]->setFrame({0, index == 0 ? 0 : size.height - line, size.width, line});
    }
}
} // namespace morphglass
