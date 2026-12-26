//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Interactions/DragSession/DragSession.h"
#include "Morphglass/Interactions/Interaction.h"
#include "Morphglass/Interactions/TargetedPreview/TargetedPreview.h"
#include <optional>

namespace morphglass {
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

    // On the desktop, what is seen of an item in place of what was lifted once it has been over this one for
    // a moment, such as the cell that it would be. It needs a size; without a background it casts no shadow.
    // Null leaves it as it is.
    virtual std::shared_ptr<View>
    viewForDraggedItem(DropInteraction &, const DragItem &, const DragSession &) {
        return nullptr;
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
} // namespace morphglass
