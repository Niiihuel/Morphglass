//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Application/SharedItem.h"
#include "Scene/Layer.h"
#include <any>
#include <memory>
#include <optional>
#include <vector>

namespace morphglass {
class DragInteraction;
class View;
class Window;
class WindowScene;

namespace detail {
class DropTracker;
}

struct DragItem {
    SharedItem item;
    // What it is in this application, which no other sees.
    std::any localObject;
};

enum class DropOperation {
    // Nothing takes it there.
    Cancel,
    // Something could take it, but not now.
    Forbidden,
    Copy,
    // The one who drags it removes it from where it was.
    Move
};

// What the user drags, for whom it comes from and for whom it goes to.
class DragSession {
    public:
    explicit DragSession(std::vector<DragItem> items, bool isLocal = true, bool allowsMoveOperation = true)
        : items_(std::move(items)), local_(isLocal), allowsMove_(allowsMoveOperation) {}

    // They may be unknown until the drop when they come from another application.
    const std::vector<DragItem> &items() const {
        return items_;
    }

    // Whether it began in this application.
    bool isLocal() const {
        return local_;
    }

    // Without it, a drop that proposes to move copies.
    bool allowsMoveOperation() const {
        return allowsMove_;
    }

    // Empty if the view is in another window.
    std::optional<lightmorph::Point> locationInView(const std::shared_ptr<View> &view) const;

    // For whom the drag comes from.
    std::any localContext;

    private:
    friend class DragInteraction;
    friend class WindowScene;
    friend class detail::DropTracker;

    std::vector<DragItem> items_;
    bool local_;
    bool allowsMove_;
    std::weak_ptr<Window> window_;
    lightmorph::Point location_;
};
} // namespace morphglass
