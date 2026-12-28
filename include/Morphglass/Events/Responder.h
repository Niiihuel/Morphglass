//
//  Created by ktiays on 2026/9/20.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Morphglass/Events/Event.h"
#include "Morphglass/Events/InputEvents.h"
#include <string_view>
#include <vector>

namespace morphglass {
class View;
class Window;

struct KeyCommand;
class UndoManager;

class Responder : public std::enable_shared_from_this<Responder> {
    public:
    Responder() = default;

    Responder(const Responder &) = delete;

    Responder &operator=(const Responder &) = delete;

    virtual ~Responder() = default;

    virtual std::shared_ptr<Responder> nextResponder() const;

    virtual std::shared_ptr<Window> window() const;

    virtual bool canBecomeFirstResponder() const {
        return false;
    }

    virtual bool canResignFirstResponder() const {
        return true;
    }

    bool becomeFirstResponder();

    bool resignFirstResponder();

    bool isFirstResponder() const;

    // While it is the first responder, or in the chain of the one that is: a view in place of the system's
    // keyboard, and one over whichever keyboard there is, such as a Toolbar. They are as tall as their
    // bounds, or as what fits when those are empty. A Mac shows neither.
    virtual std::shared_ptr<View> inputView() const {
        return nullptr;
    }

    virtual std::shared_ptr<View> inputAccessoryView() const {
        return nullptr;
    }

    // Shows what the two return now.
    void reloadInputViews();

    virtual void touchesBegan(const Touches &touches, const Event &event);

    virtual void touchesMoved(const Touches &touches, const Event &event);

    virtual void touchesEnded(const Touches &touches, const Event &event);

    virtual void touchesCancelled(const Touches &touches, const Event &event);

    virtual bool handleKeyEvent(const KeyEvent &event);

    // The shortcuts it answers to while it is in the responder chain. A key first goes to those that want
    // priority, then to handleKeyEvent and the commands of each responder in turn, and then to the controls
    // of the screen.
    virtual std::vector<KeyCommand> keyCommands() const;

    // The nearest one in the responder chain. Every window has one, and text that is being edited has its
    // own.
    virtual std::shared_ptr<UndoManager> undoManager();

    virtual bool canPerformAction(std::string_view action, const std::shared_ptr<Responder> &sender) const;

    virtual void
    performAction(std::string_view action, const std::shared_ptr<Responder> &sender, const Event *event);

    static bool sendAction(
        std::string_view action,
        const std::shared_ptr<Responder> &target,
        const std::shared_ptr<Responder> &sender,
        const Event *event = nullptr
    );

    protected:
    friend class Window;

    // The responder became its window's first responder or gave it up to another. A view that leaves its
    // window stops being it without this call.
    virtual void firstResponderStatusDidChange(bool isFirstResponder) {}
};
} // namespace morphglass
