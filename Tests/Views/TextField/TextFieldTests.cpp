//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

// A text field driven as a host drives it: touches, keys, typed text and compositions go through the scene.

#include "Morphglass/Application/Pasteboard.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Application/WindowScene.h"
#include "Morphglass/Controllers/ViewController.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include "Morphglass/Views/SearchTextField/SearchTextField.h"
#include "Morphglass/Views/TextField/TextField.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include <cmath>
#include <iostream>
#include <string>

using namespace morphglass;

namespace {
#if defined(__APPLE__)
constexpr uint32_t shortcut = Command;
constexpr uint32_t byWord = Option;
#else
constexpr uint32_t shortcut = ControlModifier;
constexpr uint32_t byWord = ControlModifier;
#endif

int failures = 0;

void expect(bool value, const std::string &message) {
    if (!value) {
        std::cerr << "FAILED: " << message << '\n';
        ++failures;
    }
}

struct Stage {
    std::shared_ptr<WindowScene> scene = std::make_shared<WindowScene>();
    std::shared_ptr<Window> window = std::make_shared<Window>();
    std::shared_ptr<ViewController> controller = std::make_shared<ViewController>();
    std::shared_ptr<TextField> field = std::make_shared<TextField>();
    std::shared_ptr<TextField> second = std::make_shared<TextField>();
    int began = 0;
    int changed = 0;
    int ended = 0;
    int returned = 0;
    double time = 1;
    PointerKind pointer = PointerKind::Touch;

    Stage() {
        TraitCollection traits;
        traits.displayScale = 2;
        scene->setTraitCollection(traits);
        scene->setBounds({0, 0, 400, 300});
        scene->addWindow(window);
        window->setFrame({0, 0, 400, 300});
        window->setRootViewController(controller);
        controller->view()->setFrame({0, 0, 400, 300});
        field->setFrame({20, 20, 200, 34});
        field->setBorderStyle(TextFieldBorderStyle::RoundedRect);
        second->setFrame({20, 80, 200, 34});
        controller->view()->addSubview(field);
        controller->view()->addSubview(second);
        window->makeKeyAndVisible();
        const auto count = [this](ControlEvent event, int &counter) {
            field->addAction([&counter](const auto &) { ++counter; }, event);
        };
        count(ControlEvent::EditingDidBegin, began);
        count(ControlEvent::EditingChanged, changed);
        count(ControlEvent::EditingDidEnd, ended);
        count(ControlEvent::EditingDidEndOnExit, returned);
        scene->update(time);
        window->layoutIfNeeded();
    }

    void
    touch(PointerPhase phase, lightmorph::Point point, KeyModifierFlags modifiers = KeyModifierFlags::None) {
        static uint64_t identifier = 0;
        TouchContact contact;
        contact.identifier = phase == PointerPhase::Began ? ++identifier : identifier;
        contact.phase = phase;
        contact.kind = pointer;
        contact.location = point;
        time += 0.02;
        TouchesFrame frame;
        frame.timestamp = time;
        frame.modifierFlags = modifiers;
        frame.contacts = {contact};
        scene->sendEvent(frame);
        scene->update(time);
        window->layoutIfNeeded();
    }

    void click(lightmorph::Point point, KeyModifierFlags modifiers = KeyModifierFlags::None) {
        touch(PointerPhase::Began, point, modifiers);
        touch(PointerPhase::Ended, point, modifiers);
    }

    // Long enough for the next click not to count as a second one.
    void pause() {
        time += 2;
        scene->update(time);
    }

    bool key(Key key, uint32_t modifiers = 0, std::string characters = {}) {
        const bool handled = scene->dispatchKey({key, true, false, modifiers, characters});
        scene->dispatchKey({key, false, false, modifiers, std::move(characters)});
        window->layoutIfNeeded();
        return handled;
    }

    void type(std::string_view text) {
        if (const auto input = scene->textInput()) {
            input->insertText(text);
        }
        window->layoutIfNeeded();
    }

    // The window's point at the caret of an offset.
    lightmorph::Point pointAt(size_t offset) {
        const auto selection = field->selectedTextRange();
        field->setSelectedTextRange({offset, 0});
        window->layoutIfNeeded();
        const auto caret = field->caretRect();
        field->setSelectedTextRange(selection);
        return {caret.origin.x, caret.origin.y + caret.size.height / 2};
    }
};

void testFocusAndTyping() {
    Stage stage;
    expect(!stage.scene->textInput(), "Text input is on without a focused field");
    expect(stage.scene->hasTextInputAt({30, 30}), "The pointer is not over the field");
    expect(!stage.scene->hasTextInputAt({300, 200}), "The pointer is over a field where there is none");
    stage.click({100, 37});
    expect(stage.scene->textInput() == stage.field, "A click did not focus the field");
    expect(stage.field->isEditing() && stage.began == 1, "Editing did not begin");
    stage.type("Hello");
    expect(stage.field->text() == "Hello" && stage.changed == 1, "Typing did not change the text");
    stage.type(" two\r\nlines\t!");
    expect(stage.field->text() == "Hello two lines !", "Line breaks did not become spaces");
    stage.field->setText("set");
    expect(stage.changed == 2, "Setting the text counted as the user's change");
    expect(!stage.key(Key::Unknown, 0, "a"), "A key that types was taken from the host");
    expect(!stage.key(Key::Space, 0, " "), "Space was taken from the host");
    expect(stage.key(Key::Return) && stage.returned == 1, "Return was not reported");
    expect(stage.field->isEditing(), "Return ended editing by itself");
    expect(stage.key(Key::Tab), "Tab did not move");
    expect(stage.scene->textInput() == stage.second && stage.ended == 1, "Tab did not reach the next field");
    expect(stage.key(Key::Tab, Shift) && stage.scene->textInput() == stage.field, "Shift+Tab did not return");
    stage.field->setEnabled(false);
    expect(!stage.scene->textInput() && stage.ended == 2, "A disabled field kept editing");
    stage.field->setEnabled(true);
    stage.field->becomeFirstResponder();
    stage.field->removeFromSuperview();
    expect(!stage.field->isEditing() && !stage.scene->textInput(), "A removed field kept editing");
}

void testKeys() {
    Stage stage;
    stage.field->setText("one two three");
    stage.field->becomeFirstResponder();
    const auto selection = [&] { return stage.field->selectedTextRange(); };
    stage.key(Key::Left);
    expect(selection() == TextRange{12, 0}, "Left did not move the caret");
    stage.key(Key::Left, byWord);
    expect(selection() == TextRange{8, 0}, "Left did not move by a word");
    stage.key(Key::Right, byWord | Shift);
    expect(selection() == TextRange{8, 5}, "Shift did not extend by a word");
    stage.key(Key::Left);
    expect(selection() == TextRange{8, 0}, "Left did not collapse the selection to its beginning");
    stage.key(Key::Home, Shift);
    expect(selection() == TextRange{0, 8}, "Shift+Home did not select to the beginning");
    stage.key(Key::ForwardDelete);
    expect(stage.field->text() == "three", "The selection was not erased");
    stage.key(Key::End);
    stage.key(Key::Delete);
    expect(stage.field->text() == "thre", "Delete did not erase a character");
    stage.key(Key::Delete, byWord);
    expect(stage.field->text().empty(), "Delete did not erase a word");
    expect(stage.changed == 3, "The user's changes were not reported");
    stage.field->setText("e\u0301\U0001F1E6\U0001F1F7");
    stage.key(Key::Delete);
    expect(stage.field->text() == "e\u0301", "A flag was not erased whole");
    stage.key(Key::Left);
    expect(selection() == TextRange{0, 0}, "The caret stopped inside an accented letter");
}

void testTextAround() {
    Stage stage;
    auto &field = *stage.field;
    field.setText("Ein Ma\u00DF \U0001F600 gut");
    field.becomeFirstResponder();
    expect(field.textLength() == 14, "The length is not in UTF-16 units");
    expect(field.textInRange({4, 3}) == "Ma\u00DF", "A range gives other text");
    expect(field.textInRange({12, 90}) == "ut" && field.textInRange({90, 1}).empty(), "A range past the end");
    const auto word = field.firstRectForRange({4, 3});
    const auto after = field.firstRectForRange({7, 0});
    expect(
        word.origin.x > 20 && word.size.width > 5 &&
            std::abs(word.origin.x + word.size.width - after.origin.x) < 0.01,
        "A range is not where its text is"
    );
    expect(
        field.closestOffsetToPoint({after.origin.x + 0.5, after.origin.y + 5}) == 7,
        "The nearest offset is not that of the point"
    );
    field.setSelectedTextRange({4, 3});
    field.setMarkedText("Mu", {1, 0});
    expect(field.markedTextRange() == TextRange{4, 2}, "The marked range is not the composition's");
    field.unmarkText();
    expect(!field.markedTextRange(), "It stays marked");
    field.setSecureTextEntry(true);
    expect(field.textInRange({4, 2}) == "\u2022\u2022", "A secret was told");
    expect(
        std::make_shared<SearchTextField>()->textInputTraits().returnKeyType == ReturnKeyType::Search,
        "Return does not say that it searches"
    );
}

void testPasteboard() {
    Stage stage;
    expect(!Pasteboard::general().hasString(), "A new pasteboard has text");
    stage.field->becomeFirstResponder();
    expect(!stage.field->canPerformAction("paste", nullptr), "It offers to paste nothing");
    stage.field->setText("copy me");
    stage.field->becomeFirstResponder();
    stage.key(Key::Unknown, shortcut, "a");
    expect(stage.field->selectedTextRange() == TextRange{0, 7}, "Select All did not select everything");
    stage.key(Key::Unknown, shortcut, "x");
    expect(stage.field->text().empty(), "Cut left the text");
    expect(stage.field->canPerformAction("paste", nullptr), "It does not offer to paste");
    stage.key(Key::Unknown, shortcut, "v");
    stage.key(Key::Unknown, shortcut, "v");
    expect(stage.field->text() == "copy mecopy me", "Paste did not insert the text: " + stage.field->text());
    stage.field->setSecureTextEntry(true);
    stage.key(Key::Unknown, shortcut, "a");
    Pasteboard::general().setString("before");
    stage.key(Key::Unknown, shortcut, "c");
    std::string copied;
    Pasteboard::general().loadString([&](std::string text) { copied = std::move(text); });
    expect(copied == "before" && stage.field->selectedText().empty(), "A secret was copied");
    expect(stage.field->text() == "copy mecopy me", "A secret's text is not the one typed");
}

void testPointerSelection() {
    Stage stage;
    stage.pointer = PointerKind::Mouse;
    stage.field->setText("alpha beta gamma");
    stage.click(stage.pointAt(2));
    expect(stage.field->selectedTextRange() == TextRange{2, 0}, "A click did not place the caret");
    stage.click(stage.pointAt(8), KeyModifierFlags::Shift);
    expect(stage.field->selectedTextRange() == TextRange{2, 6}, "Shift did not extend to the click");
    stage.pause();
    const auto beta = stage.pointAt(8);
    stage.click(beta);
    stage.click(beta);
    expect(stage.field->selectedTextRange() == TextRange{6, 4}, "A second click did not select the word");
    stage.click(beta);
    expect(stage.field->selectedTextRange() == TextRange{0, 16}, "A third click did not select everything");
    stage.pause();
    const auto start = stage.pointAt(10);
    const auto end = stage.pointAt(3);
    stage.touch(PointerPhase::Began, start);
    stage.touch(PointerPhase::Moved, {(start.x + end.x) / 2, end.y});
    stage.touch(PointerPhase::Moved, end);
    stage.touch(PointerPhase::Ended, end);
    expect(stage.field->selectedTextRange() == TextRange{3, 7}, "A drag did not select backwards");
}

void testTouchSelection() {
    Stage stage;
    stage.field->setFrame({60, 130, 280, 44});
    stage.field->setText("First second third");
    stage.window->layoutIfNeeded();
    const auto find = [](const std::shared_ptr<View> &parent, std::string name) -> std::shared_ptr<View> {
        for (const auto &child : parent->allSubviews()) {
            // A menu that is leaving takes no touches. The loupe never does.
            const bool leaving = name == "EditMenu" && !child->isUserInteractionEnabled();
            if (child->layer()->name() == name && !child->isHidden() && !leaving) {
                return child;
            }
        }
        return nullptr;
    };
    const auto second = stage.pointAt(9);
    const auto end = stage.pointAt(18);
    stage.touch(PointerPhase::Began, second);
    stage.pause();
    expect(find(stage.window, "TextLoupe") != nullptr, "A held touch must show the loupe");
    stage.touch(PointerPhase::Moved, end);
    stage.touch(PointerPhase::Ended, end);
    expect(!find(stage.window, "EditMenu"), "A caret put in its place opens no menu");
    expect(stage.field->selectedTextRange() == TextRange{18, 0}, "A held drag places the caret");
    stage.pause();
    expect(!find(stage.window, "TextLoupe"), "The loupe stays after the touch");
    stage.touch(PointerPhase::Began, stage.pointAt(8));
    expect(stage.field->selectedTextRange() == TextRange{18, 0}, "The caret waits for the finger to lift");
    stage.touch(PointerPhase::Ended, stage.pointAt(8));
    expect(stage.field->selectedTextRange() == TextRange{6, 0}, "A tap goes to the word's nearest end");
    expect(!find(stage.window, "EditMenu"), "The first tap only moves the caret");
    stage.pause();
    stage.click(stage.pointAt(7));
    expect(find(stage.window, "EditMenu") != nullptr, "A tap where the caret is opens the menu");
    stage.pause();
    stage.click(second);
    stage.click(second);
    auto handle = find(stage.field, "TextSelectionEnd");
    expect(
        handle && find(stage.field, "TextSelectionStart") && stage.field->selectedText() == "second",
        "A double tap selects a word and shows both handles"
    );
    if (!handle) {
        return;
    }
    const auto knob = handle->convertPointToView({1, handle->bounds().size.height + 3}, stage.window).value();
    stage.touch(PointerPhase::Began, knob);
    stage.touch(PointerPhase::Moved, {end.x + 2, knob.y});
    stage.touch(PointerPhase::Ended, {end.x + 2, knob.y});
    expect(stage.field->selectedText() == "second third", "Dragging the end handle moves one boundary");
    const auto menu = std::dynamic_pointer_cast<VisualEffectView>(find(stage.window, "EditMenu"));
    expect(menu != nullptr, "The menu returns after a handle moves");
    if (menu) {
        stage.pause();
        for (auto &child : menu->contentView()->subviews()) {
            if (const auto button = std::dynamic_pointer_cast<Button>(child);
                button && button->configuration()->title == "Cut") {
                stage.click(menu->contentView()->convertPointToView(child->center(), stage.window).value());
                break;
            }
        }
        expect(
            stage.field->text() == "First " && stage.field->isFirstResponder(),
            "The edit menu cuts without stealing focus"
        );
    }
    stage.field->setSecureTextEntry(true);
    stage.pause();
    stage.click(second);
    stage.click(second);
    if (const auto secure = std::dynamic_pointer_cast<VisualEffectView>(find(stage.window, "EditMenu"))) {
        for (const auto &child : secure->contentView()->subviews()) {
            const auto button = std::dynamic_pointer_cast<Button>(child);
            expect(
                !button ||
                    (button->configuration()->title != "Copy" && button->configuration()->title != "Cut"),
                "A secret offers no clipboard export"
            );
        }
    }
    stage.field->removeFromSuperview();
    expect(!find(stage.window, "EditMenu"), "No overlay outlives its field");
}

void testComposition() {
    Stage stage;
    stage.field->setText("a");
    stage.field->becomeFirstResponder();
    const auto input = stage.scene->textInput();
    input->setMarkedText("ni", {2, 0});
    expect(stage.field->text() == "ani" && input->hasMarkedText(), "The composition does not show");
    expect(stage.key(Key::Return) && stage.returned == 0, "A composing Return left the input method");
    expect(stage.key(Key::Delete) && stage.field->text() == "ani", "A composing Delete erased text");
    stage.type("\u4F60");
    expect(stage.field->text() == "a\u4F60" && !input->hasMarkedText(), "The composition did not end");
    input->setMarkedText("x", {1, 0});
    stage.field->resignFirstResponder();
    expect(!input->hasMarkedText() && stage.field->text() == "a\u4F60x", "Losing focus lost the composition");
}

void testScrolling() {
    Stage stage;
    std::string text;
    for (int index = 0; index < 20; ++index) {
        text += "long text ";
    }
    stage.field->setText(text);
    stage.field->becomeFirstResponder();
    stage.window->layoutIfNeeded();
    const auto inside = [&] {
        const auto caret = stage.field->caretRect();
        return caret.origin.x >= 20 && caret.origin.x + caret.size.width <= 220;
    };
    expect(inside(), "The caret at the end is out of view");
    const double end = stage.field->caretRect().origin.x;
    stage.key(Key::Left);
    expect(inside() && stage.field->caretRect().origin.x < end, "The text scrolled with the caret in view");
    stage.key(Key::Home);
    expect(inside(), "The caret at the beginning is out of view");
    expect(stage.field->sizeThatFits({}).height == 34, "The rounded field's height is wrong");
}

void testKeyboard() {
    Stage stage;
    const auto page = std::make_shared<ScrollView>();
    page->setFrame({0, 0, 400, 300});
    page->setContentSize({400, 600});
    stage.controller->view()->addSubview(page);
    stage.second->setFrame({20, 240, 200, 34});
    page->addSubview(stage.second);
    stage.field->becomeFirstResponder();
    stage.window->layoutIfNeeded();
    const auto show = [&](double height) {
        stage.scene->setSafeAreaInsets({0, 0, height, 0});
        for (const double end = stage.time + 1; stage.time < end; stage.time += 1.0 / 60) {
            stage.scene->update(stage.time);
        }
    };
    show(150);
    expect(page->contentOffset().y == 0, "The page moved for a field outside it");
    show(0);
    stage.second->becomeFirstResponder();
    show(150);
    const auto caret = stage.second->caretRect();
    expect(caret.origin.y + caret.size.height <= 150, "The keyboard covers the text being typed");

    // At the end of the page, which stays at its end and not beyond it.
    show(0);
    stage.second->setFrame({20, 560, 200, 34});
    page->scrollRectToVisible({0, 560, 200, 34});
    show(150);
    expect(page->contentOffset().y > 300, "The end of the page stays under the keyboard");
    show(0);
    expect(page->contentOffset().y == 300, "The keyboard leaves an empty space behind");
    stage.second->setFrame({20, 240, 200, 34});

    // A page that fits the screen, but not what the keyboard leaves of it.
    page->setContentSize({400, 300});
    show(0);
    expect(page->contentOffset().y == 0, "A page that fits does not come back");
    show(150);
    const auto shortCaret = stage.second->caretRect();
    expect(
        shortCaret.origin.y + shortCaret.size.height <= 150, "The keyboard covers a field of a short page"
    );
    show(0);
    expect(page->contentOffset().y == 0, "A short page does not come back without the keyboard");
    page->setContentSize({800, 300});
    show(150);
    expect(page->adjustedContentInset().bottom_ == 0, "A row that goes sideways begins to go up and down");
}

void testBorders() {
    Stage stage;
    const auto left = [&](TextFieldBorderStyle style) {
        stage.field->setBorderStyle(style);
        return stage.field->textRect().origin.x;
    };
    expect(left(TextFieldBorderStyle::None) == 0, "Without a border the text begins at the edge");
    expect(left(TextFieldBorderStyle::Line) == 2, "A line has a small margin");
    expect(left(TextFieldBorderStyle::Bezel) == 7, "A bezel has the margin of the rounded border");
    expect(left(TextFieldBorderStyle::RoundedRect) == 7, "The rounded border has its margin");
}

} // namespace

int main() {
    testBorders();
    testFocusAndTyping();
    testKeys();
    testPasteboard();
    testTextAround();
    testPointerSelection();
    testTouchSelection();
    testComposition();
    testScrolling();
    testKeyboard();
    if (failures == 0) {
        std::cout << "Text field tests passed\n";
    }
    return failures == 0 ? 0 : 1;
}
