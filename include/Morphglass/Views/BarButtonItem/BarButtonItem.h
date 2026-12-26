//
//  Created by ktiays on 2026/9/23.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once
#include "Morphglass/Events/KeyCommand/KeyCommand.h"
#include "Morphglass/Views/View/View.h"
#include "Morphglass/Images/Image.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include <optional>
#include <functional>
#include <string>

namespace morphglass {
class NavigationItem;
class NavigationBar;
class NavigationBarContentView;
class Toolbar;

// What a bar's common items do, which tells what they look like.
enum class BarButtonSystemItem {
    Done,
    Cancel,
    Edit,
    Save,
    Add,
    Compose,
    Reply,
    Action,
    Organize,
    Bookmarks,
    Search,
    Refresh,
    Stop,
    Camera,
    Trash,
    Play,
    Pause,
    Rewind,
    FastForward,
    Undo,
    Redo,
    Close,
};

namespace detail::contextMenu {
struct ContextMenuSource;
}

class BarButtonItem : public std::enable_shared_from_this<BarButtonItem> {
    public:
    using Action = std::function<void()>;
    explicit BarButtonItem(std::string title = {}, Action action = {});

    // The system's item for it. Done and Save are prominent.
    static std::shared_ptr<BarButtonItem> systemItem(BarButtonSystemItem item, Action action = {});

    // Empty room in a Toolbar, which also separates the glass of the items beside it. Flexible spaces share
    // the room the items leave. In a navigation bar either one only separates the glass.
    static std::shared_ptr<BarButtonItem> flexibleSpace();

    static std::shared_ptr<BarButtonItem> fixedSpace(double width);

    bool isSpace() const {
        return space_.has_value();
    }

    // Whether the bar fills the item's glass with the tint color.
    bool isProminent() const {
        return prominent_;
    }

    void setProminent(bool prominent);

    // Bars show the image instead when there is one, and the title in the menu of a group that does not fit.
    const std::string &title() const {
        return title_;
    }

    void setTitle(std::string title);

    // The identifier a transition matches the item by before its other content.
    const std::string &identifier() const {
        return identifier_;
    }

    void setIdentifier(std::string identifier);

    bool isEnabled() const {
        return enabled_;
    }

    void setEnabled(bool enabled);

    std::shared_ptr<const Image> image() const {
        return image_;
    }

    void setImage(std::shared_ptr<const Image> image);

    std::shared_ptr<View> customView() const {
        return customView_;
    }

    void setCustomView(std::shared_ptr<View> view);

    void setAction(Action action);

    bool hasAction() const {
        return action_ || primaryAction_;
    }

    // Runs the primary action, then the target action. A disabled item does nothing.
    void performAction();

    // A copy of the menu. With no action and no primary action, a tap presents it;
    // otherwise a long press does.
    std::shared_ptr<Menu> menu() const {
        return menu_;
    }

    void setMenu(std::shared_ptr<Menu> menu);

    // The key that does what a tap would, while the item is in a bar of the screen in front.
    const std::optional<KeyCommand> &keyboardShortcut() const {
        return keyboardShortcut_;
    }

    void setKeyboardShortcut(std::optional<KeyCommand> command);

    // A copy of the action. A non-system item adopts its nonempty title and its image.
    std::shared_ptr<morphglass::Action> primaryAction() const {
        return primaryAction_;
    }

    void setPrimaryAction(std::shared_ptr<morphglass::Action> action);

    // True when a tap presents the menu instead of performing an action.
    bool menuIsPrimary() const;

    // With a primary menu, the menu keeps one selected leaf and the item shows its title and image.
    bool changesSelectionAsPrimaryAction() const {
        return changesSelectionAsPrimaryAction_;
    }

    void setChangesSelectionAsPrimaryAction(bool changes);

    MenuElementOrder preferredMenuElementOrder() const {
        return preferredMenuElementOrder_;
    }

    void setPreferredMenuElementOrder(MenuElementOrder order) {
        preferredMenuElementOrder_ = order;
    }

    bool hidesSharedBackground() const {
        return hidesSharedBackground_;
    }

    void setHidesSharedBackground(bool hidden);

    // The view that shows it in a bar that is in a window, if any does.
    std::shared_ptr<View> view() const;

    // Whether the item may share a glass platter with adjacent items. True by default.
    bool sharesBackground() const {
        return sharesBackground_;
    }

    void setSharesBackground(bool shares);

    // The item takes a platter of its own when it is prominent, hides the shared background, does not share
    // it, or shows a title without an image or a custom view. Morphglass items have no close system item, the
    // other case, and an empty title is no title.
    bool requiresOwnSection() const;

    private:
    friend class NavigationItem;
    friend class NavigationBar;
    friend class NavigationBarContentView;
    friend class Toolbar;
    friend class PopoverPresentationController;

    // The glass that holds it in its bar, for what it presents to grow out of.
    std::optional<detail::contextMenu::ContextMenuSource> glassSource() const;

    struct MenuObserver {
        std::weak_ptr<View> owner;
        std::function<void(const std::shared_ptr<Menu> &)> handler;
    };

    void observe(const std::shared_ptr<View> &view);

    void observeMenu(
        const std::shared_ptr<View> &owner, std::function<void(const std::shared_ptr<Menu> &)> handler
    );

    // Both only if the item shows what its menu has selected.
    std::string titleInBar() const {
        return image_ && !changesSelectionAsPrimaryAction_ ? std::string() : title_;
    }

    void invalidate();

    void performActionWithSender(const std::shared_ptr<Responder> &sender);

    void updateForAutomaticSelection();

    std::optional<KeyCommand> keyboardShortcut_;
    std::shared_ptr<Menu> menu_;
    std::shared_ptr<morphglass::Action> primaryAction_;
    MenuElementOrder preferredMenuElementOrder_ = MenuElementOrder::Automatic;
    bool changesSelectionAsPrimaryAction_ = false;
    std::string title_;
    std::string identifier_;
    Action action_;
    std::shared_ptr<const Image> image_;
    std::shared_ptr<View> customView_;
    std::vector<std::weak_ptr<View>> observers_;
    std::vector<MenuObserver> menuObservers_;
    // The width of a space, negative for a flexible one.
    std::optional<double> space_;
    bool prominent_ = false;
    bool enabled_ = true;
    bool hidesSharedBackground_ = false;
    bool sharesBackground_ = true;
};
} // namespace morphglass
