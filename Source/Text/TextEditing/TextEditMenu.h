//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Application/Pasteboard.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Events/EventDispatcher.h"
#include "Morphglass/Events/Timer/Timer.h"
#include "Morphglass/Interactions/DropInteraction/DropInteraction.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/ContextMenuInteraction/ContextMenuInteraction.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Text/TextInput/TextInput.h"
#include <limits>

namespace morphglass::detail {
#if defined(__APPLE__)
inline constexpr uint32_t shortcutModifiers = Command;
inline constexpr uint32_t wordModifiers = Option;
inline constexpr uint32_t lineModifiers = Command;
#elif defined(__EMSCRIPTEN__)
// The page may be on either kind of keyboard.
inline constexpr uint32_t shortcutModifiers = Command | ControlModifier;
inline constexpr uint32_t wordModifiers = Option | ControlModifier;
inline constexpr uint32_t lineModifiers = Command;
#else
inline constexpr uint32_t shortcutModifiers = ControlModifier;
inline constexpr uint32_t wordModifiers = ControlModifier;
inline constexpr uint32_t lineModifiers = 0;
#endif

// The menu of a secondary click. A long press keeps its place in selecting with a held button.
class SecondaryClickMenuInteraction final : public ContextMenuInteraction {
    public:
    using ContextMenuInteraction::ContextMenuInteraction;

    protected:
    std::vector<detail::contextMenu::ClickInteractionDriverKind> interactionDrivers() const override {
        return {detail::contextMenu::ClickInteractionDriverKind::SecondaryClick};
    }
};

// The menu of a text and what is dropped on it.
template <class Input>
class TextEditMenu final : public ContextMenuInteractionDelegate, public DropInteractionDelegate {
    public:
    explicit TextEditMenu(const std::shared_ptr<Input> &field) : field_(field) {}

    std::shared_ptr<ContextMenuConfiguration>
    configurationForMenuAtLocation(ContextMenuInteraction &, lightmorph::Point location) override {
        const auto field = field_.lock();
        if (!field || !field->canBecomeFirstResponder()) {
            return nullptr;
        }
        if (!field->isFirstResponder() && !field->becomeFirstResponder()) {
            return nullptr;
        }
        // A click outside the selection moves the caret there first.
        const size_t offset = field->offsetAt(location);
        const auto selection = field->selectedTextRange();
        if (selection.length == 0 || offset < selection.location || offset > selection.end()) {
            field->setSelectedTextRange({offset, 0});
        }
        return ContextMenuConfiguration::create({}, [weak = field_](const auto &) {
            const auto field = weak.lock();
            if (!field) {
                return std::shared_ptr<Menu>();
            }
            const auto item = [&](std::string title, std::string_view symbol, std::string action) {
                auto element = morphglass::Action::create(
                    std::move(title),
                    symbol.empty() ? nullptr : Image::systemNamed(symbol),
                    {},
                    [weak, action](auto &&...) {
                        if (const auto field = weak.lock()) {
                            field->performAction(action, field, nullptr);
                        }
                    }
                );
                if (!field->canPerformAction(action, field)) {
                    element->setAttributes(MenuElementAttributes::Disabled);
                }
                return element;
            };
            return Menu::create({
                item("Cut", "scissors", "cut"),
                item("Copy", "doc.on.doc", "copy"),
                item("Paste", "doc.on.clipboard", "paste"),
                Menu::create(
                    {}, nullptr, {}, MenuOptions::DisplayInline, {item("Select All", {}, "selectAll")}
                ),
            });
        });
    }

    bool canHandleSession(DropInteraction &, const DragSession &session) override {
        const auto field = field_.lock();
        // From another application it is not known until it is dropped.
        return field && field->isEditable() && field->canBecomeFirstResponder() &&
               (session.items().empty() || !textOf(session).empty());
    }

    // The caret goes with the drag.
    DropOperation sessionDidUpdate(DropInteraction &, const DragSession &session) override {
        const auto field = field_.lock();
        const auto location = field ? session.locationInView(field) : std::nullopt;
        if (!location || (!field->isFirstResponder() && !field->becomeFirstResponder())) {
            return DropOperation::Forbidden;
        }
        field->setSelectedTextRange({field->offsetAt(*location), 0});
        return DropOperation::Copy;
    }

    void performDrop(DropInteraction &, const DragSession &session) override {
        if (const auto field = field_.lock()) {
            field->insertText(textOf(session));
        }
    }

    void willDisplayMenu(ContextMenuInteraction &, const ContextMenuConfiguration &) override {
        if (const auto field = field_.lock()) {
            field->showsMenu_ = true;
        }
    }

    void willEnd(ContextMenuInteraction &, const ContextMenuConfiguration &) override {
        const auto field = field_.lock();
        if (!field || !field->showsMenu_) {
            return;
        }
        const bool returned = field->isFirstResponder() || field->becomeFirstResponder();
        field->showsMenu_ = false;
        if (!returned) {
            field->endEditing();
        }
    }

    private:
    static std::string textOf(const DragSession &session) {
        std::string text;
        for (const auto &item : session.items()) {
            const auto &line = item.item.text.empty() ? item.item.url : item.item.text;
            if (!line.empty()) {
                text += (text.empty() ? "" : "\n") + line;
            }
        }
        return text;
    }

    std::weak_ptr<Input> field_;
};

inline bool handleEditingShortcut(Responder &responder, const KeyEvent &event) {
    // Option (AltGr) types characters.
    if (!(event.modifiers & shortcutModifiers) || (event.modifiers & Option) ||
        event.characters.size() != 1) {
        return false;
    }
    char key = event.characters.front();
    if (key >= 'A' && key <= 'Z') {
        key = static_cast<char>(key + 32);
    }
    static constexpr std::pair<char, std::string_view> shortcuts[] = {
        {'a', "selectAll"}, {'c', "copy"}, {'v', "paste"}, {'x', "cut"}, {'y', "redo"}, {'z', "undo"}
    };
    for (auto [character, action] : shortcuts) {
        if (key == character) {
            if (key == 'z' && (event.modifiers & Shift)) {
                action = "redo";
            }
            if (responder.canPerformAction(action, nullptr)) {
                responder.performAction(action, nullptr, nullptr);
            }
            return true;
        }
    }
    return false;
}

template <class Input>
bool performEditingAction(Input &input, std::string_view action, const std::shared_ptr<Responder> &sender) {
    if (action != "copy" && action != "cut" && action != "paste" && action != "selectAll" &&
        action != "undo" && action != "redo") {
        return false;
    }
    if (!input.canPerformAction(action, sender)) {
        return true;
    }
    if (action == "undo") {
        input.undoManager()->undo();
    } else if (action == "redo") {
        input.undoManager()->redo();
    } else if (action == "cut" || action == "copy") {
        Pasteboard::general().setString(input.selectedText());
        if (action == "cut") {
            input.insertText({});
        }
    } else if (action == "paste") {
        const std::weak_ptr<Input> weak = std::static_pointer_cast<Input>(input.shared_from_this());
        Pasteboard::general().loadString([weak](const std::string &text) {
            if (const auto field = weak.lock();
                field && field->canPerformAction("paste", nullptr) && !text.empty()) {
                field->insertText(text);
            }
        });
    } else {
        input.setSelectedTextRange({0, std::numeric_limits<size_t>::max()});
    }
    return true;
}

inline void resetCaretBlink(
    std::shared_ptr<Timer> &timer, const std::shared_ptr<View> &caret, const std::shared_ptr<Window> &window
) {
    if (timer) {
        timer->invalidate();
        timer.reset();
    }
    caret->setAlpha(1);
    if (window) {
        timer = Timer::create(0.5, true, [weak = std::weak_ptr<View>(caret)](Timer &) {
            if (const auto caret = weak.lock()) {
                caret->setAlpha(caret->alpha() > 0 ? 0 : 1);
            }
        });
        window->eventDispatcher()->addTimer(timer);
    }
}
} // namespace morphglass::detail
