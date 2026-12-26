//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Source/Text/TextEditing/TextEditor.h"
#include "Morphglass/Interactions/EditMenuInteraction/EditMenuInteraction.h"
#include "Morphglass/Gestures/GestureRecognizer.h"
#include <array>

namespace lightmorph {
class PortalLayer;
}

namespace morphglass {
class LongPressGestureRecognizer;
class TextLoupeSession;
} // namespace morphglass

namespace morphglass::detail {
// The selection belongs to the editor. The two views supply the metrics for their
// respective layouts in local coordinates, including the scroll position.
class TextSelection final : public GestureRecognizerDelegate,
                            public EditMenuInteractionDelegate,
                            public std::enable_shared_from_this<TextSelection> {
    public:
    TextSelection(
        TextEditor &editor,
        std::function<lightmorph::Rect(size_t)> caret,
        std::function<lightmorph::Rect(bool)> edge,
        std::function<size_t(lightmorph::Point)> offset,
        std::function<void()> changed
    );
    ~TextSelection() override;

    void install(const std::shared_ptr<View> &owner);

    bool begin(const std::shared_ptr<Touch> &touch, const Event &event);
    void move(const std::shared_ptr<Touch> &touch);
    void end();
    void dismiss();
    void layout();

    bool containsHandle(lightmorph::Point point) const;

    private:
    bool shouldReceiveTouch(const GestureRecognizer &gesture, const Touch &touch) override;
    void tap(lightmorph::Point point);
    void held(LongPressGestureRecognizer &gesture);
    void dragged(LongPressGestureRecognizer &gesture);
    void showLoupe(lightmorph::Rect caret);
    void hideLoupe();
    void showMenu();
    void perform(std::string action);
    std::shared_ptr<Menu> menuForConfiguration(
        EditMenuInteraction &interaction, const EditMenuConfiguration &configuration
    ) override;
    std::optional<lightmorph::Rect> targetRectForConfiguration(
        EditMenuInteraction &interaction, const EditMenuConfiguration &configuration
    ) override;

    TextEditor &editor_;
    std::function<lightmorph::Rect(size_t)> caret_;
    // The start or the end of the selection, as tall as what is drawn of it there.
    std::function<lightmorph::Rect(bool start)> edge_;
    std::function<size_t(lightmorph::Point)> offset_;
    std::function<void()> changed_;
    std::weak_ptr<View> owner_;
    std::shared_ptr<LongPressGestureRecognizer> press_;
    std::array<std::shared_ptr<View>, 2> handles_;
    std::shared_ptr<TextLoupeSession> loupe_;
    std::shared_ptr<EditMenuInteraction> menu_;
    TextRange dragOrigin_;
    lightmorph::Point handleOffset_;
    // Where a finger that may be a tap is.
    std::optional<lightmorph::Point> tap_;
    bool dragsWords_ = false;
    bool direct_ = false;
};
} // namespace morphglass::detail
