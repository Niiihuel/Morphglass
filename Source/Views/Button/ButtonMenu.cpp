//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "UiUi/Views/Button/Button.h"
#include "Source/Menus/ContextMenu/Internal/ContextMenuView.h"
#include "Source/Menus/ContextMenuInteraction/Internal/VariableGestureContextMenuInteraction/VariableGestureContextMenuInteraction.h"
#include "UiUi/Application/Window.h"
#include "UiUi/Gestures/LongPressGestureRecognizer/LongPressGestureRecognizer.h"
#include "UiUi/Menus/Action/Action.h"
#include "UiUi/Menus/Menu/Menu.h"
#include "UiUi/Views/VisualEffectView/VisualEffectView.h"

namespace uiui {
using namespace detail::contextMenu;

// The held touch continues into the menu's scrubbing recognizer. A quick primary tap
// takes the same path from sendActionsForEvents, without waiting for the hold.
class Button::MenuPresentation final : public ContextMenuInteractionDelegate,
                                       public std::enable_shared_from_this<MenuPresentation> {
    public:
    void install(const std::shared_ptr<Button> &owner) {
        const auto self = shared_from_this();
        button = owner;
        press = std::make_shared<LongPressGestureRecognizer>();
        press->addTarget(self, &MenuPresentation::held);
        owner->addGestureRecognizer(press);
        secondary = std::make_shared<VariableGestureContextMenuInteraction>(self, [weak = button] {
            const auto owner = weak.lock();
            return owner && owner->showMenu();
        });
        owner->addInteraction(secondary);
    }

    void held(LongPressGestureRecognizer &gesture) {
        if (const auto owner = button.lock(); owner && gesture.state() == GestureState::Began) {
            owner->showMenu();
        }
    }

    std::shared_ptr<ContextMenuConfiguration>
    configurationForMenuAtLocation(ContextMenuInteraction &, ipr::Point) override {
        const auto owner = button.lock();
        return owner && owner->isEnabled() && owner->menu() ? ContextMenuConfiguration::create({}, {})
                                                            : nullptr;
    }

    std::weak_ptr<Button> button;
    std::shared_ptr<LongPressGestureRecognizer> press;
    std::shared_ptr<VariableGestureContextMenuInteraction> secondary;
    std::weak_ptr<ContextMenuView> active;
};

void Button::setMenu(std::shared_ptr<Menu> menu) {
    if (menu_ == menu) {
        return;
    }
    if (menu_) {
        menu_->setForcesAutomaticSelection(false, {});
    }
    menu_ = menu ? std::static_pointer_cast<Menu>(menu->copy()) : nullptr;
    if (menu_ && !menuPresentation_) {
        menuPresentation_ = std::make_shared<MenuPresentation>();
        menuPresentation_->install(std::static_pointer_cast<Button>(shared_from_this()));
    }
    updateMenuSelection();
    if (menuPresentation_) {
        if (const auto active = menuPresentation_->active.lock()) {
            if (menu_ && menu_->isVisible()) {
                active->replaceMenu(menu_);
            } else {
                dismissMenu();
            }
        }
        if (!menu_) {
            removeGestureRecognizer(menuPresentation_->press);
            removeInteraction(menuPresentation_->secondary);
            menuPresentation_.reset();
        }
    }
}

void Button::setShowsMenuAsPrimaryAction(bool shows) {
    if (primaryMenu_ != shows) {
        primaryMenu_ = shows;
        updateMenuSelection();
    }
}

void Button::updateMenuSelection() {
    menuSelection_.reset();
    if (menu_) {
        menuPresentation_->press->setMinimumPressDuration(primaryMenu_ ? 0.2 : 0.5);
        menuPresentation_->secondary->setPresentOnTouchDown(primaryMenu_);
        const std::weak_ptr<Button> weak = std::static_pointer_cast<Button>(shared_from_this());
        menu_->setForcesAutomaticSelection(
            primaryMenu_ && changesSelectionAsPrimaryAction(),
            [weak](const std::shared_ptr<uiui::Action> &action) {
                if (const auto button = weak.lock()) {
                    button->menuSelection_ = action;
                    button->invalidateContent();
                }
            }
        );
    }
    invalidateContent();
}

MenuElementOrder Button::preferredMenuElementOrder() const {
    return menuOrder_;
}

void Button::setPreferredMenuElementOrder(MenuElementOrder order) {
    menuOrder_ = order;
}

bool Button::showMenu() {
    const auto host = window();
    if (!menu_ || !menu_->isVisible() || !isEnabled() || !host || isHidden()) {
        return false;
    }
    if (const auto active = menuPresentation_->active.lock()) {
        if (!active->isDismissing() || active->resumePresentation(menu_)) {
            return true;
        }
    }
    ContextMenuSource source;
    const auto self = std::static_pointer_cast<Button>(shared_from_this());
    source.resolveLayout = [weak = std::weak_ptr(self)]() -> std::optional<ContextMenuSourceLayout> {
        const auto button = weak.lock();
        if (!button || !button->window()) {
            return std::nullopt;
        }
        const auto area = button->bounds();
        const auto origin = button->convertPointToView(area.origin, button->window());
        if (!origin) {
            return std::nullopt;
        }
        const ipr::Rect rect{origin->x, origin->y, area.size.width, area.size.height};
        return ContextMenuSourceLayout{rect, rect};
    };
    const auto layout = source.resolveLayout();
    if (!layout) {
        return false;
    }
    source.groupRect = source.presentedGroupRect = source.itemRect = layout->itemRect;
    source.groupContent = source.itemContent = self;
    source.groupContentOrigin = bounds().origin;
    if (const auto &config = configuration();
        config && (config->style != ButtonConfiguration::Style::Plain || config->backgroundColor)) {
        source.groupCornerRadius = configuredCornerRadius();
    }
    if (const auto glass = glassView()) {
        source.groupContent = glass->contentView();
        source.setGlassHidden = [weak = std::weak_ptr(self), effect = glass->effect()](bool hidden) {
            const auto button = weak.lock();
            if (const auto shown = button ? button->glassView() : nullptr) {
                shown->setEffect(hidden ? nullptr : effect);
                button->updateGlass();
            }
        };
    }
    source.alignment = MenuAlignment::Center;
    source.rightToLeft = layoutsRightToLeft();
    source.sender = self;
    source.prioritizesFirstElements =
        detail::contextMenu::prioritizesFirstElements(preferredMenuElementOrder(), *this);
    auto menu = std::make_shared<ContextMenuView>(menu_, std::move(source));
    menuPresentation_->active = menu;
    host->addSubview(menu);
    menu->setFrame(host->bounds());
    menu->present(true);
    return true;
}

void Button::dismissMenu() {
    if (const auto menu = menuPresentation_ ? menuPresentation_->active.lock() : nullptr) {
        menu->dismiss(DismissalReason::Programmatic, false);
    }
}

void Button::didMoveFromWindow(const std::shared_ptr<View> &from, const std::shared_ptr<View> &to) {
    Control::didMoveFromWindow(from, to);
    if (from && from != to) {
        dismissMenu();
    }
}

void Button::performPress() {
    if (!primaryMenu_ || !showMenu()) {
        Control::performPress();
    }
}

} // namespace uiui
