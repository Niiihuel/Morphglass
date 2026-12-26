//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Events/UndoManager/UndoManager.h"
#include <ranges>
#include <stdexcept>
#include <utility>

namespace morphglass {
void UndoManager::registerUndo(std::function<void()> handler) {
    if (!handler) {
        throw std::invalid_argument("An undo needs a handler");
    }
    open_.handlers.push_back(std::move(handler));
    if (!undoing_ && !redoing_) {
        // What was undone no longer follows from what there is now.
        redo_.clear();
        if (depth_ == 0) {
            push(undo_, std::exchange(open_, {}));
        }
        changed();
    }
}

void UndoManager::beginUndoGrouping() {
    ++depth_;
}

void UndoManager::endUndoGrouping() {
    if (depth_ == 0) {
        throw std::logic_error("There is no open undo group");
    }
    if (--depth_ == 0 && !undoing_ && !redoing_) {
        push(undo_, std::exchange(open_, {}));
        changed();
    }
}

void UndoManager::undo() {
    if (canUndo()) {
        depth_ = 0;
        push(undo_, std::exchange(open_, {}));
        run(undo_, undoing_);
    }
}

void UndoManager::redo() {
    if (canRedo()) {
        run(redo_, redoing_);
    }
}

void UndoManager::run(std::vector<Group> &from, bool &running) {
    const auto group = std::move(from.back());
    from.pop_back();
    running = true;
    const auto finish = [&] {
        running = false;
        depth_ = 0;
        auto inverse = std::exchange(open_, {});
        inverse.name = group.name;
        push(&from == &undo_ ? redo_ : undo_, std::move(inverse));
    };
    try {
        for (const auto &handler : std::views::reverse(group.handlers)) {
            handler();
        }
    } catch (...) {
        finish();
        throw;
    }
    finish();
    changed();
}

void UndoManager::push(std::vector<Group> &stack, Group group) {
    if (!group.handlers.empty()) {
        stack.push_back(std::move(group));
        trim();
    }
}

void UndoManager::setActionName(std::string name) {
    if (undoing_ || redoing_) {
        return;
    }
    if (depth_ > 0 || undo_.empty()) {
        open_.name = std::move(name);
    } else {
        undo_.back().name = std::move(name);
    }
}

const std::string &UndoManager::undoActionName() const {
    return open_.handlers.empty() && !undo_.empty() ? undo_.back().name : open_.name;
}

const std::string &UndoManager::redoActionName() const {
    static const std::string none;
    return redo_.empty() ? none : redo_.back().name;
}

void UndoManager::removeAllActions() {
    undo_.clear();
    redo_.clear();
    open_ = {};
    depth_ = 0;
    changed();
}

void UndoManager::setLevelsOfUndo(size_t levels) {
    levels_ = levels;
    trim();
}

void UndoManager::trim() {
    for (auto *stack : {&undo_, &redo_}) {
        if (levels_ > 0 && stack->size() > levels_) {
            stack->erase(stack->begin(), stack->end() - static_cast<std::ptrdiff_t>(levels_));
        }
    }
}

void UndoManager::changed() const {
    if (const auto handler = changed_) {
        handler();
    }
}
} // namespace morphglass
