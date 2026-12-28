//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Views/Toolbar/Toolbar.h"
#include "Source/Colors/Internal/ControlColors.h"
#include "Source/Menus/ContextMenu/Internal/ContextMenuView.h"
#include "Source/Views/NavigationBar/Internal/ItemButton.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Views/SegmentedControl/SegmentedControl.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include <algorithm>
#include <cmath>

namespace morphglass {
using detail::navigationBar::ItemButton;

namespace {
struct Metrics {
    double glassHeight = 48;
    double itemGap = 4;
    double itemPadding = 5;
    double sideMargin = 16;
    double symbolPadding = 8;
    double titlePadding = 11;
    // How far its glass is out of the safe area's sides.
    double reach = 0;

    double itemHeight() const {
        return glassHeight - 2 * itemPadding;
    }

    // Segments have the bar's glass as their track, and take all of it.
    double paddingOf(const View &view) const {
        return dynamic_cast<const SegmentedControl *>(&view) ? 0 : itemPadding;
    }
};

constexpr double groupGap = 12;

// A tablet's has those of a navigation bar, and a phone's on its side is as high as one.
Metrics metricsFor(const TraitCollection &traits) {
    if (traits.userInterfaceIdiom == UserInterfaceIdiom::Pad) {
        return {44, 8, 4, 10, 7, 12};
    }
    return traits.verticalSizeClass == UserInterfaceSizeClass::Compact ? Metrics{44, 4, 4, 16, 8, 11, 24}
                                                                       : Metrics{};
}

// That of the platters of the navigation bar.
Animation materialization() {
    return Animation::smooth(0.4, 0.25);
}
} // namespace

Toolbar::Toolbar() {
    layer()->setName("Toolbar");
}

Toolbar::~Toolbar() = default;

lightmorph::Size Toolbar::sizeThatFits(lightmorph::Size available) const {
    return {available.width, metricsFor(traitCollection()).glassHeight};
}

std::shared_ptr<View> Toolbar::hitTest(lightmorph::Point point) {
    const auto hit = View::hitTest(point);
    return hit.get() == this ? nullptr : hit;
}

void Toolbar::setItems(std::vector<std::shared_ptr<BarButtonItem>> items, bool animated) {
    const auto previous = std::move(groups_);
    items_ = std::move(items);
    buttons_.clear();
    rebuild();
    setNeedsLayout();
    const bool materializes = animated && shown_ && window();
    for (const auto &group : groups_) {
        group.glass->setHidden(materializes || !shown_);
    }
    if (!materializes) {
        for (const auto &group : previous) {
            group.glass->removeFromSuperview();
        }
        return;
    }
    layoutIfNeeded();
    for (const auto &group : previous) {
        group.glass->setUserInteractionEnabled(false);
        group.glass->setGlassHidden(
            true, GlassEffectTransition::Materialize, materialization(), {}, [glass = group.glass](bool) {
                glass->removeFromSuperview();
            }
        );
    }
    for (const auto &group : groups_) {
        group.glass->setGlassHidden(false, GlassEffectTransition::Materialize, materialization());
    }
}

void Toolbar::setShown(bool shown, bool animated) {
    if (std::exchange(shown_, shown) == shown) {
        return;
    }
    setUserInteractionEnabled(shown);
    layoutIfNeeded();
    for (const auto &group : groups_) {
        if (animated) {
            group.glass->setGlassHidden(!shown, GlassEffectTransition::Materialize, materialization());
        } else {
            group.glass->setHidden(!shown);
        }
    }
}

std::shared_ptr<GlassEffect> Toolbar::glassFor(const BarButtonItem &item) const {
    auto effect = GlassEffect::effectWithStyle(GlassEffectStyle::Regular);
    effect->setInteractive(true);
    if (item.isProminent()) {
        effect->setTintColor(tintColor());
    }
    return effect;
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
            Group group;
            group.glass =
                std::make_shared<VisualEffectView>(item->hidesSharedBackground() ? nullptr : glassFor(*item));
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

std::shared_ptr<View> Toolbar::itemView(const std::shared_ptr<BarButtonItem> &item, bool inCircle) {
    if (const auto custom = item->customView()) {
        return custom;
    }
    auto found = std::ranges::find(buttons_, item, [](const auto &entry) { return entry.first; });
    if (found == buttons_.end()) {
        auto button = std::make_shared<ItemButton>();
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
    button->setTitleFontWeight(item->isProminent() ? FontWeight::Semibold : FontWeight::Medium);
    button->setTitleFontSize(Font::preferredFont(FontTextStyle::Body, traitCollection()).pointSize());
    button->setTitle(item->titleInBar());
    button->setItemImage(item->image(), belongsToController_);
    const auto metrics = metricsFor(traitCollection());
    // A circle has room for its symbol, however wide it is.
    const double padding = inCircle                                      ? 0
                           : item->hidesSharedBackground()               ? 7
                           : item->titleInBar().empty() && item->image() ? metrics.symbolPadding
                                                                         : metrics.titlePadding;
    button->setContentEdgeInsets({0, padding, 0, padding});
    button->setEnabled(item->isEnabled());
    button->setEnableMonochromaticTreatmentOnImageAndTitle(item->isEnabled() && !item->isProminent());
    button->setTintColor(item->isProminent() ? detail::prominentForegroundColor() : Color::label());
    return button;
}

void Toolbar::layoutSubviews() {
    const auto metrics = metricsFor(traitCollection());
    const auto size = bounds().size;
    const bool reversed =
        effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    const auto safe = safeAreaInsets();
    const double left = std::max(metrics.sideMargin, safe.left - metrics.reach);
    const double available =
        std::max(0.0, size.width - left - std::max(metrics.sideMargin, safe.right - metrics.reach));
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
            // A symbol on its own is in a circle.
            const bool circle = group.items.size() == 1 && item->image() && item->titleInBar().empty();
            const auto view = itemView(item, circle);
            if (view->superview() != group.glass->contentView()) {
                if (const auto segments = std::dynamic_pointer_cast<SegmentedControl>(view);
                    segments && !item->hidesSharedBackground()) {
                    segments->joinGlass();
                }
                group.glass->contentView()->addSubview(view);
            }
            const double natural = std::ceil(view->sizeThatFits({available, metrics.glassHeight}).width);
            const double width = item->customView() ? natural
                                 : circle           ? metrics.itemHeight()
                                                    : std::max(metrics.itemHeight(), natural);
            group.width += (row.empty() ? 0 : metrics.itemGap) + width + 2 * metrics.paddingOf(*view);
            row.emplace_back(view, width);
        }
        used += group.width;
    }
    const double unit = flexible > 0 ? std::max(0.0, available - used) / flexible : 0;
    double x = left + gaps[0] + weights[0] * unit;
    const double top = std::round((size.height - metrics.glassHeight) / 2);
    for (size_t index = 0; index < groups_.size(); ++index) {
        const auto &group = groups_[index];
        const double origin = std::round(x);
        group.glass->setFrame(
            {reversed ? size.width - origin - group.width : origin, top, group.width, metrics.glassHeight}
        );
        group.glass->setContinuousCornerRadius(metrics.glassHeight / 2);
        group.glass->contentView()->setFrame({0, 0, group.width, metrics.glassHeight});
        double inner = 0;
        for (const auto &[view, width] : views[index]) {
            const double padding = metrics.paddingOf(*view);
            const double start = inner + padding;
            view->setFrame(
                {reversed ? group.width - start - width : start,
                 padding,
                 width,
                 metrics.glassHeight - 2 * padding}
            );
            inner += width + 2 * padding + metrics.itemGap;
        }
        x += group.width + gaps[index + 1] + weights[index + 1] * unit;
    }
}

void Toolbar::tintColorDidChange() {
    View::tintColorDidChange();
    for (const auto &group : groups_) {
        // An item without a background has none, nor one that a menu came out of.
        if (group.items.front()->isProminent() && group.glass->effect()) {
            group.glass->setEffect(glassFor(*group.items.front()));
        }
    }
}

void Toolbar::traitCollectionDidChange(const TraitCollection &previous) {
    View::traitCollectionDidChange(previous);
    if (previous.preferredContentSizeCategory != traitCollection().preferredContentSizeCategory ||
        previous.userInterfaceIdiom != traitCollection().userInterfaceIdiom ||
        previous.verticalSizeClass != traitCollection().verticalSizeClass) {
        setNeedsLayout();
    }
}

std::optional<detail::contextMenu::ContextMenuSource>
Toolbar::sourceOfView(const std::shared_ptr<View> &view) const {
    const auto group = std::ranges::find_if(groups_, [&](const Group &group) {
        return view->superview() == group.glass->contentView();
    });
    return group == groups_.end() ? std::nullopt : detail::contextMenu::sourceInGlass(group->glass, view);
}

bool Toolbar::presentMenu(
    const std::shared_ptr<BarButtonItem> &item, const std::shared_ptr<ItemButton> &button
) {
    using detail::contextMenu::ContextMenuView;
    const auto window = this->window();
    const auto menu = item->menu();
    if (!window || !menu || !item->isEnabled()) {
        return false;
    }
    if (const auto current = menuView_.lock()) {
        if (!current->isDismissing()) {
            return false;
        }
        current->dismiss(detail::contextMenu::DismissalReason::Programmatic, false);
    }
    auto source = sourceOfView(button);
    if (!source) {
        return false;
    }
    source->prioritizesFirstElements =
        detail::contextMenu::prioritizesFirstElements(item->preferredMenuElementOrder(), *this);
    const auto weakButton = std::weak_ptr(button);
    auto view = std::make_shared<ContextMenuView>(menu, *std::move(source));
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
} // namespace morphglass
