//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Events/UndoManager/UndoManager.h"
#include <iostream>
#include <string>

using namespace morphglass;

namespace {
int failures = 0;

void expect(bool value, const std::string &message) {
    if (!value) {
        std::cerr << "FAILED: " << message << '\n';
        ++failures;
    }
}

struct Model {
    UndoManager undo;
    int value = 0;

    void set(int next) {
        undo.registerUndo([this, before = value] { set(before); });
        value = next;
    }
};

void testUndoAndRedo() {
    Model model;
    int changes = 0;
    model.undo.setChangeHandler([&] { ++changes; });
    model.set(1);
    model.undo.setActionName("One");
    model.set(2);
    model.undo.setActionName("Two");
    expect(changes == 2 && model.undo.undoActionName() == "Two", "The last action has no name");
    model.undo.undo();
    expect(model.value == 1 && model.undo.redoActionName() == "Two", "The last action was not undone");
    expect(model.undo.undoActionName() == "One", "The one before it is not next");
    model.undo.undo();
    model.undo.undo();
    expect(model.value == 0 && !model.undo.canUndo(), "There was more to undo than was done");
    model.undo.redo();
    model.undo.redo();
    expect(
        model.value == 2 && !model.undo.canRedo() && model.undo.canUndo(), "The actions were not done again"
    );
    model.undo.undo();
    model.set(5);
    expect(!model.undo.canRedo(), "A new action left something to redo");
    model.undo.removeAllActions();
    expect(!model.undo.canUndo() && !model.undo.canRedo(), "Actions were left after removing them");
}

void testGroups() {
    Model model;
    model.undo.beginUndoGrouping();
    model.set(1);
    model.undo.beginUndoGrouping();
    model.set(2);
    model.undo.endUndoGrouping();
    model.set(3);
    model.undo.endUndoGrouping();
    model.undo.undo();
    expect(model.value == 0 && !model.undo.canUndo(), "The group was not undone at once");
    model.undo.redo();
    expect(model.value == 3, "The group was not done again");
    model.undo.beginUndoGrouping();
    model.undo.endUndoGrouping();
    model.undo.undo();
    expect(model.value == 0, "An empty group counted as an action");
    bool threw = false;
    try {
        model.undo.endUndoGrouping();
    } catch (const std::logic_error &) {
        threw = true;
    }
    expect(threw, "A group that is not open was closed");
}

void testLevels() {
    Model model;
    model.undo.setLevelsOfUndo(2);
    for (int value = 1; value <= 4; ++value) {
        model.set(value);
    }
    model.undo.undo();
    model.undo.undo();
    model.undo.undo();
    expect(model.value == 2, "It remembered more than its levels");
}
} // namespace

int main() {
    testUndoAndRedo();
    testGroups();
    testLevels();
    if (failures == 0) {
        std::cout << "Undo manager tests passed\n";
    }
    return failures == 0 ? 0 : 1;
}
