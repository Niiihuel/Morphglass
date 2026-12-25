//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "UiUi/Gestures/GestureRecognizer.h"
#include "UiUi/Interactions/Interaction.h"
#include <memory>
#include <optional>
#include <string>

namespace uiui {
class EditMenuInteraction;
class Menu;
class MenuElement;
class TapGestureRecognizer;
class VisualEffectView;

struct EditMenuConfiguration {
    std::string identifier;
    // Where the menu points, in the view of the interaction.
    ipr::Point sourcePoint;
};

class EditMenuInteractionDelegate {
    public:
    virtual ~EditMenuInteractionDelegate() = default;

    // Without a menu, or without visible elements in it, nothing is presented.
    virtual std::shared_ptr<Menu>
    menuForConfiguration(EditMenuInteraction &interaction, const EditMenuConfiguration &configuration) = 0;

    // What the menu goes above, or below when there is no room: the source point by default.
    virtual std::optional<ipr::Rect>
    targetRectForConfiguration(EditMenuInteraction &, const EditMenuConfiguration &) {
        return std::nullopt;
    }

    virtual void willPresentMenu(EditMenuInteraction &, const EditMenuConfiguration &) {}

    virtual void willDismissMenu(EditMenuInteraction &, const EditMenuConfiguration &) {}
};

// A bar of commands beside what they act on, as text shows for its selection. The commands that do not fit
// are in a menu at its end. A tap elsewhere or a command dismisses it.
class EditMenuInteraction final : public Interaction, public GestureRecognizerDelegate {
    public:
    explicit EditMenuInteraction(std::weak_ptr<EditMenuInteractionDelegate> delegate)
        : delegate_(std::move(delegate)) {}

    ~EditMenuInteraction() override;

    void presentEditMenu(EditMenuConfiguration configuration);

    void dismissMenu();

    // Asks the delegate for the menu again.
    void reloadVisibleMenu();

    // After what the menu points at has moved.
    void updateVisibleMenuPosition(bool animated = false);

    bool isMenuVisible() const {
        return bar_ != nullptr;
    }

    bool shouldReceiveTouch(const GestureRecognizer &gesture, const Touch &touch) override;

    protected:
    void didMoveToWindow(
        const std::shared_ptr<Window> &oldWindow, const std::shared_ptr<Window> &newWindow
    ) override;

    private:
    bool showBar();

    void removeBar(bool animated);

    void perform(const std::shared_ptr<MenuElement> &element);

    ipr::Rect frame() const;

    std::weak_ptr<EditMenuInteractionDelegate> delegate_;
    EditMenuConfiguration configuration_;
    std::shared_ptr<VisualEffectView> bar_;
    std::shared_ptr<TapGestureRecognizer> outside_;
};
} // namespace uiui
