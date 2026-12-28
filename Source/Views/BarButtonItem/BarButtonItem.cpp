//
//  Created by ktiays on 2026/9/23.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Morphglass/Views/BarButtonItem/BarButtonItem.h"
#include "Morphglass/Text/Localization/Localization.h"
#include "Source/Menus/ContextMenu/Internal/ContextMenuView.h"
#include "Morphglass/Views/NavigationBar/NavigationBar.h"
#include "Morphglass/Views/Toolbar/Toolbar.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace morphglass {
BarButtonItem::BarButtonItem(std::string title, Action action)
    : title_(std::move(title)), action_(std::move(action)) {}

std::shared_ptr<BarButtonItem> BarButtonItem::systemItem(BarButtonSystemItem system, Action action) {
    struct Look {
        const char *title;
        const char *image;
    };

    // In the order of BarButtonSystemItem.
    static constexpr std::array<Look, 22> looks{{
        {"Done", "checkmark"},
        {"Cancel", "xmark"},
        {"Edit", nullptr},
        {"Save", nullptr},
        {"Add", "plus"},
        {"Compose", "square.and.pencil"},
        {"Reply", "arrowshape.turn.up.left"},
        {"Share", "square.and.arrow.up"},
        {"Organize", "folder"},
        {"Bookmarks", "book"},
        {"Search", "magnifyingglass"},
        {"Refresh", "arrow.clockwise"},
        {"Stop", "xmark"},
        {"Camera", "camera"},
        {"Delete", "trash"},
        {"Play", "play.fill"},
        {"Pause", "pause.fill"},
        {"Rewind", "backward.fill"},
        {"Fast Forward", "forward.fill"},
        {"Undo", "arrow.uturn.backward"},
        {"Redo", "arrow.uturn.forward"},
        {"Close", "xmark"},
    }};
    const auto &look = looks.at(static_cast<size_t>(system));
    auto item = std::make_shared<BarButtonItem>(Localization::text(look.title), std::move(action));
    if (look.image) {
        item->image_ = Image::systemNamed(look.image);
    }
    item->prominent_ = system == BarButtonSystemItem::Done || system == BarButtonSystemItem::Save;
    return item;
}

std::shared_ptr<BarButtonItem> BarButtonItem::flexibleSpace() {
    auto item = std::make_shared<BarButtonItem>();
    item->space_ = -1;
    return item;
}

std::shared_ptr<BarButtonItem> BarButtonItem::fixedSpace(double width) {
    auto item = std::make_shared<BarButtonItem>();
    item->space_ = std::max(0.0, width);
    return item;
}

void BarButtonItem::setProminent(bool prominent) {
    if (prominent_ != prominent) {
        prominent_ = prominent;
        invalidate();
    }
}

void BarButtonItem::setTitle(std::string title) {
    title_ = std::move(title);

    invalidate();
}

void BarButtonItem::setIdentifier(std::string identifier) {
    identifier_ = std::move(identifier);
    invalidate();
}

void BarButtonItem::setEnabled(bool enabled) {
    enabled_ = enabled;
    invalidate();
}

void BarButtonItem::setImage(std::shared_ptr<const Image> image) {
    image_ = std::move(image);

    invalidate();
}

void BarButtonItem::setCustomView(std::shared_ptr<View> view) {
    customView_ = std::move(view);

    invalidate();
}

void BarButtonItem::setHidesSharedBackground(bool hidden) {
    if (hidesSharedBackground_ != hidden) {
        hidesSharedBackground_ = hidden;
        invalidate();
    }
}

void BarButtonItem::setSharesBackground(bool shares) {
    if (sharesBackground_ != shares) {
        sharesBackground_ = shares;
        invalidate();
    }
}

bool BarButtonItem::requiresOwnSection() const {
    return hidesSharedBackground_ || !sharesBackground_ || prominent_ ||
           (!title_.empty() && !image_ && !customView_);
}

void BarButtonItem::setAction(Action action) {
    action_ = std::move(action);
    updateForAutomaticSelection();
    invalidate();
}

void BarButtonItem::performAction() {
    performActionWithSender(nullptr);
}

void BarButtonItem::performActionWithSender(const std::shared_ptr<Responder> &sender) {
    if (!enabled_) {
        return;
    }
    if (const auto primary = primaryAction_) {
        primary->performWithSender(sender);
    }
    if (const auto action = action_) {
        action();
    }
}

void BarButtonItem::setKeyboardShortcut(std::optional<KeyCommand> command) {
    keyboardShortcut_ = std::move(command);
    invalidate();
}

void BarButtonItem::setMenu(std::shared_ptr<Menu> menu) {
    if (menu_ == menu) {
        return;
    }
    if (menu_) {
        menu_->setForcesAutomaticSelection(false, {});
    }
    menu_ = menu ? std::static_pointer_cast<Menu>(menu->copy()) : nullptr;
    updateForAutomaticSelection();
    invalidate();
    std::erase_if(menuObservers_, [](const MenuObserver &entry) { return entry.owner.expired(); });
    const auto menuObservers = menuObservers_;
    const auto currentMenu = menu_;
    for (const auto &entry : menuObservers) {
        if (entry.owner.lock() && entry.handler) {
            entry.handler(currentMenu);
        }
    }
}

void BarButtonItem::setPrimaryAction(std::shared_ptr<morphglass::Action> action) {
    primaryAction_ = action ? std::static_pointer_cast<morphglass::Action>(action->copy()) : nullptr;
    if (primaryAction_) {
        if (!primaryAction_->title().empty()) {
            title_ = primaryAction_->title();
        }
        if (primaryAction_->image()) {
            image_ = primaryAction_->image();
        }
    }
    updateForAutomaticSelection();
    invalidate();
}

bool BarButtonItem::menuIsPrimary() const {
    return menu_ && !action_ && !primaryAction_;
}

void BarButtonItem::setChangesSelectionAsPrimaryAction(bool changes) {
    if (changesSelectionAsPrimaryAction_ != changes) {
        changesSelectionAsPrimaryAction_ = changes;
        updateForAutomaticSelection();
        invalidate();
    }
}

void BarButtonItem::updateForAutomaticSelection() {
    if (!menu_) {
        return;
    }
    if (!changesSelectionAsPrimaryAction_ || !menuIsPrimary()) {
        menu_->setForcesAutomaticSelection(false, {});
        return;
    }
    const auto weak = weak_from_this();
    menu_->setForcesAutomaticSelection(true, [weak](const std::shared_ptr<morphglass::Action> &selected) {
        auto self = weak.lock();
        if (!self) {
            return;
        }
        self->title_ = selected ? selected->title() : std::string();
        self->image_ = selected ? selected->image() : nullptr;
        self->invalidate();
    });
}

void BarButtonItem::observe(const std::shared_ptr<View> &view) {
    std::erase_if(observers_, [](const auto &entry) { return entry.expired(); });

    if (std::none_of(observers_.begin(), observers_.end(), [&](const auto &entry) {
            return entry.lock() == view;
        })) {
        observers_.push_back(view);
    }
}

std::shared_ptr<View> BarButtonItem::view() const {
    const auto self = std::const_pointer_cast<BarButtonItem>(shared_from_this());
    for (const auto &entry : observers_) {
        const auto observer = entry.lock();
        std::shared_ptr<View> shown;
        if (const auto bar = std::dynamic_pointer_cast<NavigationBar>(observer)) {
            shown = bar->viewForItem(self);
        } else if (const auto toolbar = std::dynamic_pointer_cast<Toolbar>(observer)) {
            shown = toolbar->viewForItem(self);
        }
        if (shown && shown->window()) {
            return shown;
        }
    }
    return nullptr;
}

std::optional<detail::contextMenu::ContextMenuSource> BarButtonItem::glassSource() const {
    const auto shown = view();
    for (auto ancestor = shown; ancestor; ancestor = ancestor->superview()) {
        if (const auto bar = std::dynamic_pointer_cast<NavigationBar>(ancestor)) {
            return bar->sourceOfView(shown, false);
        }
        if (const auto toolbar = std::dynamic_pointer_cast<Toolbar>(ancestor)) {
            return toolbar->sourceOfView(shown);
        }
    }
    return std::nullopt;
}

void BarButtonItem::observeMenu(
    const std::shared_ptr<View> &owner, std::function<void(const std::shared_ptr<Menu> &)> handler
) {
    std::erase_if(menuObservers_, [](const MenuObserver &entry) { return entry.owner.expired(); });
    for (auto &entry : menuObservers_) {
        if (entry.owner.lock() == owner) {
            entry.handler = std::move(handler);
            return;
        }
    }
    menuObservers_.push_back({owner, std::move(handler)});
}

void BarButtonItem::invalidate() {
    for (const auto &entry : observers_) {
        if (auto view = entry.lock()) {
            view->setNeedsLayout();
        }
    }
}
} // namespace morphglass
