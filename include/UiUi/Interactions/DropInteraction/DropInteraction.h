//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "UiUi/Interactions/DragSession/DragSession.h"
#include "UiUi/Interactions/Interaction.h"
#include "UiUi/Interactions/TargetedPreview/TargetedPreview.h"
#include <optional>

namespace uiui {
class DropInteraction;

class DropInteractionDelegate {
    public:
    virtual ~DropInteractionDelegate() = default;

    // Otherwise a view behind it may take it.
    virtual bool canHandleSession(DropInteraction &, const DragSession &) {
        return true;
    }

    virtual void sessionDidEnter(DropInteraction &, const DragSession &) {}

    // As the drag moves: what would happen if the user let go.
    virtual DropOperation sessionDidUpdate(DropInteraction &, const DragSession &) {
        return DropOperation::Copy;
    }

    virtual void sessionDidExit(DropInteraction &, const DragSession &) {}

    virtual void performDrop(DropInteraction &interaction, const DragSession &session) = 0;

    // Where an item goes, after performDrop. Without one it fades out where it was dropped.
    virtual std::optional<TargetedPreview>
    previewForDroppingItem(DropInteraction &, const DragItem &, const DragSession &) {
        return std::nullopt;
    }

    // The items are in their place.
    virtual void concludeDrop(DropInteraction &, const DragSession &) {}

    // The drag that entered ended, here or elsewhere.
    virtual void sessionDidEnd(DropInteraction &, const DragSession &) {}
};

// Lets the user drop on a view what they drag, from this application or from another
// (WindowScene::dispatchDrop).
class DropInteraction final : public Interaction {
    public:
    explicit DropInteraction(std::weak_ptr<DropInteractionDelegate> delegate)
        : delegate_(std::move(delegate)) {}

    std::shared_ptr<DropInteractionDelegate> delegate() const {
        return delegate_.lock();
    }

    private:
    std::weak_ptr<DropInteractionDelegate> delegate_;
};
} // namespace uiui
