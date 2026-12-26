//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Gestures/GestureRecognizer.h"
#include "Morphglass/Interactions/DragSession/DragSession.h"
#include "Morphglass/Interactions/Interaction.h"
#include "Morphglass/Interactions/TargetedPreview/TargetedPreview.h"
#include <memory>
#include <optional>
#include <vector>

namespace morphglass {
class DragInteraction;
class LongPressGestureRecognizer;
class PanGestureRecognizer;

namespace detail {
class DragPreviewView;
class DropTracker;
} // namespace detail

class DragInteractionDelegate {
    public:
    virtual ~DragInteractionDelegate() = default;

    // What goes with a drag that begins at the location, in the interaction's view. Nothing if there are
    // none.
    virtual std::vector<DragItem>
    itemsForBeginningDrag(DragInteraction &interaction, lightmorph::Point location) = 0;

    // What is lifted for an item: the interaction's view by default. A view out of the hierarchy needs a
    // target. Without a preview the item goes unseen.
    virtual std::optional<TargetedPreview>
    previewForLiftingItem(DragInteraction &interaction, const DragItem &item);

    virtual bool allowsMoveOperation(DragInteraction &) {
        return true;
    }

    // The items are lifted, but the user may still let go of them.
    virtual void willLiftItems(DragInteraction &, DragSession &) {}

    virtual void sessionWillBegin(DragInteraction &, DragSession &) {}

    virtual void sessionDidMove(DragInteraction &, DragSession &) {}

    // The items were dropped, which is when to remove those that move, or they go back.
    virtual void sessionWillEnd(DragInteraction &, DragSession &, DropOperation) {}

    // Nothing of the drag is on the screen. It comes also when the items were lifted and no drag began.
    virtual void sessionDidEnd(DragInteraction &, DragSession &, DropOperation) {}
};

// Lets the user drag the content of a view: a long press lifts it and a pointer drags it at once. What a
// DropInteraction does with it shows in a badge.
//
// shortcut: a view with a ContextMenuInteraction shows its menu instead of dragging, until its menu can
// become a drag.
class DragInteraction final : public Interaction, public GestureRecognizerDelegate {
    public:
    explicit DragInteraction(std::weak_ptr<DragInteractionDelegate> delegate);

    ~DragInteraction() override;

    bool isEnabled() const {
        return enabled_;
    }

    void setEnabled(bool enabled);

    // The drag in progress, or null.
    std::shared_ptr<DragSession> session() const {
        return session_;
    }

    bool gestureRecognizerShouldBegin(const GestureRecognizer &gesture) override;

    bool shouldReceiveTouch(const GestureRecognizer &gesture, const Touch &touch) override;

    bool shouldBeRequiredToFailBy(const GestureRecognizer &gesture, const GestureRecognizer &other) override;

    protected:
    void willMoveToView(const std::shared_ptr<View> &view) override;

    void didMoveToView(const std::shared_ptr<View> &view) override;

    private:
    void pressed(LongPressGestureRecognizer &gesture);

    void pulled(PanGestureRecognizer &gesture);

    void lift(lightmorph::Point location);

    void move(lightmorph::Point location);

    void end(bool cancelled);

    std::weak_ptr<DragInteractionDelegate> delegate_;
    std::shared_ptr<LongPressGestureRecognizer> press_;
    std::shared_ptr<PanGestureRecognizer> pull_;
    std::vector<DragItem> items_;
    std::shared_ptr<DragSession> session_;
    std::shared_ptr<detail::DragPreviewView> preview_;
    std::unique_ptr<detail::DropTracker> drop_;
    lightmorph::Point start_;
    // Where the pointer went down, in the interaction's view: it takes what was there, however fast it moves.
    lightmorph::Point grabbed_;
    bool enabled_ = true;
};
} // namespace morphglass
