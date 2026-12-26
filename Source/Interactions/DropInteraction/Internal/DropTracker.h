//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Interactions/DropInteraction/DropInteraction.h"
#include <vector>

namespace morphglass {
class Window;
}

namespace morphglass::detail {
// Finds who takes a drag as it moves, and tells them.
class DropTracker {
    public:
    explicit DropTracker(std::shared_ptr<DragSession> session) : session_(std::move(session)) {}

    // The window may be null: the drag is over none.
    DropOperation move(const std::shared_ptr<Window> &window, lightmorph::Point location);

    // Lets go where it last moved. Returns what was done.
    DropOperation drop();

    // To call once, after a drop or without one.
    void end();

    const std::shared_ptr<DragSession> &session() const {
        return session_;
    }

    const std::shared_ptr<DropInteraction> &target() const {
        return target_;
    }

    private:
    void setTarget(std::shared_ptr<DropInteraction> target);

    std::shared_ptr<DragSession> session_;
    std::shared_ptr<DropInteraction> target_;
    std::vector<std::shared_ptr<DropInteraction>> entered_;
    DropOperation operation_ = DropOperation::Cancel;
};
} // namespace morphglass::detail
