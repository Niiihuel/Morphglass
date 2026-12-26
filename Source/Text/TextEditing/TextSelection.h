//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Source/Text/TextEditing/TextEditor.h"
#include "UiUi/Interactions/EditMenuInteraction/EditMenuInteraction.h"
#include "UiUi/Gestures/GestureRecognizer.h"
#include <array>

namespace ipr {
class PortalLayer;
}

namespace uiui {
class LongPressGestureRecognizer;
class TextLoupeSession;
} // namespace uiui

namespace uiui::detail {
// The selection belongs to the editor. The two views supply the metrics for their
// respective layouts in local coordinates, including the scroll position.
class TextSelection final : public GestureRecognizerDelegate,
                            public EditMenuInteractionDelegate,
                            public std::enable_shared_from_this<TextSelection> {
    public:
    TextSelection(
        TextEditor &editor,
        std::function<ipr::Rect(size_t)> caret,
        std::function<ipr::Rect(bool)> edge,
        std::function<size_t(ipr::Point)> offset,
        std::function<void()> changed
    );
    ~TextSelection() override;

    void install(const std::shared_ptr<View> &owner);

    bool begin(const std::shared_ptr<Touch> &touch, const Event &event);
    void move(const std::shared_ptr<Touch> &touch);
    void end();
    void dismiss();
    void layout();

    bool containsHandle(ipr::Point point) const;

    private:
    bool shouldReceiveTouch(const GestureRecognizer &gesture, const Touch &touch) override;
    void tap(ipr::Point point);
    void held(LongPressGestureRecognizer &gesture);
    void dragged(LongPressGestureRecognizer &gesture);
    void showLoupe(ipr::Rect caret);
    void hideLoupe();
    void showMenu();
    void perform(std::string action);
    std::shared_ptr<Menu> menuForConfiguration(
        EditMenuInteraction &interaction, const EditMenuConfiguration &configuration
    ) override;
    std::optional<ipr::Rect> targetRectForConfiguration(
        EditMenuInteraction &interaction, const EditMenuConfiguration &configuration
    ) override;

    TextEditor &editor_;
    std::function<ipr::Rect(size_t)> caret_;
    // The start or the end of the selection, as tall as what is drawn of it there.
    std::function<ipr::Rect(bool start)> edge_;
    std::function<size_t(ipr::Point)> offset_;
    std::function<void()> changed_;
    std::weak_ptr<View> owner_;
    std::shared_ptr<LongPressGestureRecognizer> press_;
    std::array<std::shared_ptr<View>, 2> handles_;
    std::shared_ptr<TextLoupeSession> loupe_;
    std::shared_ptr<EditMenuInteraction> menu_;
    TextRange dragOrigin_;
    ipr::Point handleOffset_;
    // Where a finger that may be a tap is.
    std::optional<ipr::Point> tap_;
    bool dragsWords_ = false;
    bool direct_ = false;
};
} // namespace uiui::detail
