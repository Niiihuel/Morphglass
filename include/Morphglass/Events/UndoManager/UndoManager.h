//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <functional>
#include <string>
#include <vector>

namespace morphglass {
// Remembers how to take back what the user did. Undoing runs the last group of handlers, latest first, and
// what they register is how to do it again. Without an open group every handler is a group of its own.
class UndoManager final {
    public:
    UndoManager() = default;

    UndoManager(const UndoManager &) = delete;

    UndoManager &operator=(const UndoManager &) = delete;

    void registerUndo(std::function<void()> handler);

    // Groups may be nested, and are undone with the outermost one.
    void beginUndoGrouping();

    void endUndoGrouping();

    // Closes the groups that are open.
    void undo();

    void redo();

    bool canUndo() const {
        return !undoing_ && !redoing_ && (!undo_.empty() || !open_.handlers.empty());
    }

    bool canRedo() const {
        return !undoing_ && !redoing_ && !redo_.empty();
    }

    bool isUndoing() const {
        return undoing_;
    }

    bool isRedoing() const {
        return redoing_;
    }

    // Names the group that is open or the last one, for a menu to say "Undo Typing".
    void setActionName(std::string name);

    const std::string &undoActionName() const;

    const std::string &redoActionName() const;

    void removeAllActions();

    // The most groups it remembers. Zero is no limit.
    size_t levelsOfUndo() const {
        return levels_;
    }

    void setLevelsOfUndo(size_t levels);

    // Called when what can be undone or redone may have changed.
    void setChangeHandler(std::function<void()> handler) {
        changed_ = std::move(handler);
    }

    private:
    struct Group {
        std::vector<std::function<void()>> handlers;
        std::string name;
    };

    void run(std::vector<Group> &from, bool &running);

    void push(std::vector<Group> &stack, Group group);

    void trim();

    void changed() const;

    std::vector<Group> undo_;
    std::vector<Group> redo_;
    Group open_;
    size_t depth_ = 0;
    size_t levels_ = 0;
    bool undoing_ = false;
    bool redoing_ = false;
    std::function<void()> changed_;
};
} // namespace morphglass
