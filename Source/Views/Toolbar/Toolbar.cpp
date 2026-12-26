//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "UiUi/Views/Toolbar/Toolbar.h"
#include "Source/Menus/ContextMenu/Internal/ContextMenuView.h"
#include "Source/Views/NavigationBar/Internal/ItemButton.h"
#include "UiUi/Application/Window.h"
#include "UiUi/Views/VisualEffectView/VisualEffectView.h"
#include <algorithm>
#include <cmath>

namespace uiui {
using detail::navigationBar::ItemButton;

namespace {
constexpr double glassHeight = 48;
constexpr double itemGap = 4;
constexpr double itemPadding = 5;
constexpr double groupGap = 12;
constexpr double minimumItemWidth = glassHeight - 2 * itemPadding;
constexpr double sideMargin = 16;
} // namespace

Toolbar::Toolbar() {
    layer()->setName("Toolbar");
}

Toolbar::~Toolbar() = default;

ipr::Size Toolbar::sizeThatFits(ipr::Size available) const {
    return {available.width, glassHeight};
}

std::shared_ptr<View> Toolbar::hitTest(ipr::Point point) {
    const auto hit = View::hitTest(point);
    return hit.get() == this ? nullptr : hit;
}

void Toolbar::setItems(std::vector<std::shared_ptr<BarButtonItem>> items, bool animated) {
    const auto previous = std::move(groups_);
    items_ = std::move(items);
    buttons_.clear();
    rebuild();
    setNeedsLayout();
    if (!animated || !window()) {
        for (const auto &group : previous) {
            group.glass->removeFromSuperview();
        }
        return;
    }
    layoutIfNeeded();
    for (const auto &group : groups_) {
        group.glass->setAlpha(0);
    }
    View::animateSpring(
        0.4,
        0,
        0,
        0,
        {},
        [&] {
            for (const auto &group : groups_) {
                group.glass->setAlpha(1);
            }
            for (const auto &group : previous) {
                group.glass->setAlpha(0);
            }
        },
        [previous](bool) {
            for (const auto &group : previous) {
                group.glass->removeFromSuperview();
            }
        }
    );
}

void Toolbar::rebuild() {
    groups_.clear();
    spaces_.clear();
    bool joins = false;
    for (const auto &item : items_) {
        if (item->isSpace()) {
            spaces_.emplace_back(groups_.size(), *item->space_);
            joins = false;
            continue;
        }
        const bool own = item->requiresOwnSection();
        if (!joins || own) {
            auto effect = GlassEffect::effectWithStyle(GlassEffectStyle::Regular);
            effect->setInteractive(true);
            Group group;
            group.glass =
                std::make_shared<VisualEffectView>(item->hidesSharedBackground() ? nullptr : effect);
            group.glass->setContinuousCornerRadius(glassHeight / 2);
            if (item->isProminent()) {
                // The glass material has no color of its own, so its content carries it.
                const auto &content = group.glass->contentView();
                content->setBackgroundColor(tintColor());
                content->layer()->setCornerRadius(glassHeight / 2);
                content->layer()->setCornerCurve(ipr::CornerCurve::Continuous);
            }
            addSubview(group.glass);
            groups_.push_back(std::move(group));
        }
        groups_.back().items.push_back(item);
        joins = !own;
    }
}

std::shared_ptr<View> Toolbar::viewForItem(const std::shared_ptr<BarButtonItem> &item) const {
    if (std::ranges::find(items_, item) == items_.end()) {
        return nullptr;
    }
    if (const auto custom = item->customView()) {
        return custom;
    }
    const auto found = std::ranges::find(buttons_, item, [](const auto &entry) { return entry.first; });
    return found == buttons_.end() ? nullptr : found->second;
}

std::shared_ptr<View> Toolbar::itemView(const std::shared_ptr<BarButtonItem> &item) {
    if (const auto custom = item->customView()) {
        return custom;
    }
    auto found = std::ranges::find(buttons_, item, [](const auto &entry) { return entry.first; });
    if (found == buttons_.end()) {
        auto button = std::make_shared<ItemButton>();
        button->setTitleFontWeight(FontWeight::Medium);
        const auto weakItem = std::weak_ptr(item);
        const auto weakButton = std::weak_ptr(button);
        const auto weakBar = std::weak_ptr(std::static_pointer_cast<Toolbar>(shared_from_this()));
        button->setAction([weakItem, weakButton](const auto &) {
            if (const auto item = weakItem.lock()) {
                item->performActionWithSender(weakButton.lock());
            }
        });
        button->setMenuPresenter([weakBar, weakItem](ItemButton &sender) {
            const auto bar = weakBar.lock();
            const auto item = weakItem.lock();
            return bar && item &&
                   bar->presentMenu(item, std::static_pointer_cast<ItemButton>(sender.shared_from_this()));
        });
        buttons_.emplace_back(item, std::move(button));
        found = std::prev(buttons_.end());
    }
    const auto &button = found->second;
    using Trigger = ItemButton::MenuTrigger;
    button->setItem(*item);
    button->setMenuTrigger(
        !item->menu()           ? Trigger::None
        : item->menuIsPrimary() ? Trigger::TouchDown
                                : Trigger::LongPress
    );
    button->setTitleFontSize(Font::preferredFont(FontTextStyle::Body, traitCollection()).pointSize());
    button->setTitle(item->titleInBar());
    button->setItemImage(item->image());
    const double padding = item->hidesSharedBackground()                 ? 7
                           : item->titleInBar().empty() && item->image() ? 8
                                                                         : 11;
    button->setContentEdgeInsets({0, padding, 0, padding});
    button->setEnabled(item->isEnabled());
    button->setEnableMonochromaticTreatmentOnImageAndTitle(item->isEnabled() && !item->isProminent());
    button->setTintColor(item->isProminent() ? Color::white() : Color::label());
    return button;
}

void Toolbar::layoutSubviews() {
    const auto size = bounds().size;
    const bool reversed =
        effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    const auto safe = safeAreaInsets();
    const double left = std::max(sideMargin, safe.left);
    const double available = std::max(0.0, size.width - left - std::max(sideMargin, safe.right));
    double used = 0;
    double flexible = 0;
    std::vector<double> gaps(groups_.size() + 1, 0);
    std::vector<double> weights(groups_.size() + 1, 0);
    for (const auto &[index, width] : spaces_) {
        (width < 0 ? weights : gaps)[index] += width < 0 ? 1 : width;
        flexible += width < 0 ? 1 : 0;
    }
    for (size_t index = 1; index < groups_.size(); ++index) {
        // The glass of two groups never touches.
        gaps[index] += groupGap;
    }
    for (const double gap : gaps) {
        used += gap;
    }
    std::vector<std::vector<std::pair<std::shared_ptr<View>, double>>> views;
    for (auto &group : groups_) {
        group.width = 0;
        auto &row = views.emplace_back();
        for (const auto &item : group.items) {
            item->observe(std::static_pointer_cast<View>(shared_from_this()));
            const auto view = itemView(item);
            if (view->superview() != group.glass->contentView()) {
                group.glass->contentView()->addSubview(view);
            }
            const double natural = std::ceil(view->sizeThatFits({available, glassHeight}).width);
            // A symbol on its own is in a circle.
            const bool circle = group.items.size() == 1 && item->image() && item->titleInBar().empty();
            const double width = item->customView() ? natural
                                 : circle           ? minimumItemWidth
                                                    : std::max(minimumItemWidth, natural);
            group.width += (row.empty() ? 0 : itemGap) + width + 2 * itemPadding;
            row.emplace_back(view, width);
        }
        used += group.width;
    }
    const double unit = flexible > 0 ? std::max(0.0, available - used) / flexible : 0;
    double x = left + gaps[0] + weights[0] * unit;
    const double top = std::round((size.height - glassHeight) / 2);
    for (size_t index = 0; index < groups_.size(); ++index) {
        const auto &group = groups_[index];
        const double origin = std::round(x);
        group.glass->setFrame(
            {reversed ? size.width - origin - group.width : origin, top, group.width, glassHeight}
        );
        group.glass->contentView()->setFrame({0, 0, group.width, glassHeight});
        double inner = 0;
        for (const auto &[view, width] : views[index]) {
            const double start = inner + itemPadding;
            view->setFrame(
                {reversed ? group.width - start - width : start,
                 itemPadding,
                 width,
                 glassHeight - 2 * itemPadding}
            );
            inner += width + 2 * itemPadding + itemGap;
        }
        x += group.width + gaps[index + 1] + weights[index + 1] * unit;
    }
}

void Toolbar::tintColorDidChange() {
    View::tintColorDidChange();
    setItems(std::vector(items_));
}

void Toolbar::traitCollectionDidChange(const TraitCollection &previous) {
    View::traitCollectionDidChange(previous);
    if (previous.preferredContentSizeCategory != traitCollection().preferredContentSizeCategory) {
        setNeedsLayout();
    }
}

bool Toolbar::presentMenu(
    const std::shared_ptr<BarButtonItem> &item, const std::shared_ptr<ItemButton> &button
) {
    using detail::contextMenu::ContextMenuSource;
    using detail::contextMenu::ContextMenuSourceLayout;
    using detail::contextMenu::ContextMenuView;
    const auto window = this->window();
    const auto menu = item->menu();
    const auto group = std::ranges::find_if(groups_, [&](const Group &group) {
        return std::ranges::find(group.items, item) != group.items.end();
    });
    if (!window || !menu || !item->isEnabled() || group == groups_.end()) {
        return false;
    }
    if (const auto current = menuView_.lock()) {
        if (!current->isDismissing()) {
            return false;
        }
        current->dismiss(detail::contextMenu::DismissalReason::Programmatic, false);
    }
    const auto weakGlass = std::weak_ptr(group->glass);
    const auto weakButton = std::weak_ptr(button);
    const auto resolve = [weakGlass, weakButton]() -> std::optional<ContextMenuSourceLayout> {
        const auto glass = weakGlass.lock();
        const auto button = weakButton.lock();
        const auto window = button ? button->window() : nullptr;
        if (!glass || !window) {
            return std::nullopt;
        }
        const auto rect = [&](const std::shared_ptr<View> &view) {
            const auto origin = view->convertPointToView({0, 0}, window).value_or(ipr::Point{});
            return ipr::Rect{origin.x, origin.y, view->bounds().size.width, view->bounds().size.height};
        };
        return ContextMenuSourceLayout{rect(glass), rect(button)};
    };
    const auto layout = resolve();
    if (!layout) {
        return false;
    }
    ContextMenuSource source;
    source.groupRect = layout->groupRect;
    source.presentedGroupRect = layout->groupRect;
    source.itemRect = layout->itemRect;
    source.groupContent = group->glass->contentView();
    source.itemContent = button;
    source.resolveLayout = resolve;
    source.rightToLeft = effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    source.sender = button;
    source.prioritizesFirstElements =
        detail::contextMenu::prioritizesFirstElements(item->preferredMenuElementOrder(), *this);
    source.setGlassHidden = [weakGlass, effect = group->glass->effect()](bool hidden) {
        if (const auto glass = weakGlass.lock()) {
            glass->setEffect(hidden ? nullptr : effect);
        }
    };
    auto view = std::make_shared<ContextMenuView>(menu, std::move(source));
    button->setHoldsMenuPresentation(true);
    view->setWillDismiss([weakButton] {
        if (const auto button = weakButton.lock()) {
            button->setHoldsMenuPresentation(false);
        }
    });
    menuView_ = view;
    window->addSubview(view);
    view->setFrame(window->bounds());
    view->present(true);
    return true;
}
} // namespace uiui
