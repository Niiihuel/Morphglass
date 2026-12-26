//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Text/TextEditing/TextEditor.h"
#include <iostream>
#include <string>

using namespace morphglass;
using detail::TextEditor;
using Unit = TextEditor::Unit;

namespace {
int failures = 0;

void expect(bool value, const std::string &message) {
    if (!value) {
        std::cerr << "FAILED: " << message << '\n';
        ++failures;
    }
}

TextEditor editorWith(std::u16string text) {
    TextEditor editor;
    editor.setText(std::move(text));
    return editor;
}

void testConversion() {
    const std::string text = "a\u00F1\u20AC\U0001F469";
    expect(detail::utf16FromUTF8(text) == u"a\u00F1\u20AC\U0001F469", "UTF-8 was not read");
    expect(detail::utf8FromUTF16(detail::utf16FromUTF8(text)) == text, "UTF-16 was not written back");
    expect(detail::utf16FromUTF8("a\xC3") == u"a\uFFFD", "A cut character was not replaced");
    expect(detail::utf16FromUTF8("\xC0\x80") == u"\uFFFD", "An overlong character was accepted");
    expect(detail::utf16FromUTF8("\xED\xA0\x80") == u"\uFFFD", "A surrogate was accepted");
    expect(
        detail::utf16FromUTF8(
            "\xFF"
            "b"
        ) == u"\uFFFDb",
        "The text after a wrong byte was lost"
    );
    const char16_t lone[] = {0xD83D, 'x'};
    expect(detail::utf8FromUTF16({lone, 2}) == "\uFFFDx", "An unpaired surrogate was written");
}

void testInsertAndErase() {
    auto editor = editorWith(u"hello world");
    expect(editor.head() == 11 && editor.selection().length == 0, "The caret did not start at the end");
    editor.select(0, 5);
    editor.insert(u"bye");
    expect(editor.text() == u"bye world" && editor.head() == 3, "Typing did not replace the selection");
    expect(editor.erase(-1, Unit::Character) && editor.text() == u"by world", "Delete did not erase");
    expect(editor.erase(1, Unit::Word) && editor.text() == u"by", "A word was not erased ahead");
    expect(!editor.erase(1, Unit::Character), "Erasing at the end reported a change");
    editor.select(2, 0);
    expect(editor.selection() == TextRange{0, 2}, "A backward selection has the wrong range");
    expect(editor.erase(-1, Unit::Character) && editor.text().empty(), "The selection was not erased");
    expect(!editor.erase(-1, Unit::Everything), "Erasing nothing reported a change");
}

void testMovement() {
    const auto editor = editorWith(u"don't stop, now");
    expect(editor.offset(0, 1, Unit::Word) == 5, "An apostrophe split a word");
    expect(editor.offset(5, 1, Unit::Word) == 10, "The next word's end is wrong");
    expect(editor.offset(10, 1, Unit::Word) == 15, "Punctuation stopped a word movement");
    expect(editor.offset(15, -1, Unit::Word) == 12, "The word's beginning is wrong");
    expect(editor.offset(12, -1, Unit::Word) == 6, "Punctuation stopped a backward word movement");
    expect(editor.offset(0, -1, Unit::Character) == 0, "The caret left the beginning");
    expect(editor.offset(99, 1, Unit::Character) == 15, "The caret passed the end");
    expect(editor.wordAt(7) == TextRange{6, 4}, "The word at an offset is wrong");
    expect(editor.wordAt(5) == TextRange{0, 5}, "A word's end did not select it");
    expect(editor.wordAt(15) == TextRange{12, 3}, "The text's end did not select its word");
    expect(editorWith(u"a  b").wordAt(2) == TextRange{1, 2}, "The spaces between words are wrong");
    expect(editorWith(u"").wordAt(3) == TextRange{}, "An empty text has a word");
}

void testCharacters() {
    auto pair = editorWith(u"a\U0001F469");
    expect(pair.offset(3, -1, Unit::Character) == 1, "The caret stopped inside a surrogate pair");
    expect(pair.erase(-1, Unit::Character) && pair.text() == u"a", "Half a character was erased");
    // e and a combining accent, which the view's layout holds together.
    auto accent = editorWith(u"e\u0301x");
    accent.isBoundary = [](size_t offset) { return offset != 1; };
    expect(accent.offset(0, 1, Unit::Character) == 2, "The caret stopped inside an accented letter");
    expect(accent.offset(2, -1, Unit::Character) == 0, "The caret stopped inside an accented letter");
}

void testComposition() {
    auto editor = editorWith(u"ab");
    editor.select(1, 1);
    editor.setMarkedText(u"ni", {2, 0});
    expect(editor.text() == u"anib" && editor.markedRange() == TextRange{1, 2}, "The composition is wrong");
    editor.setMarkedText(u"\u4F60", {0, 1});
    expect(editor.text() == u"a\u4F60b", "The composition was not replaced");
    expect(editor.selection() == TextRange{1, 1}, "The composition's selection is wrong");
    editor.insert(u"\u4F60\u597D");
    expect(
        editor.text() == u"a\u4F60\u597Db" && !editor.markedRange() && editor.head() == 3,
        "The composition did not end"
    );
    editor.setMarkedText(u"x", {1, 0});
    editor.setMarkedText(u"", {});
    expect(editor.text() == u"a\u4F60\u597Db" && !editor.markedRange(), "A cancelled composition left text");
}
} // namespace

void testUndo() {
    auto editor = editorWith(u"one");
    const auto &undo = *editor.undoManager();
    expect(!undo.canUndo(), "Setting the text can be undone");
    editor.insert(u" ");
    editor.insert(u"t");
    editor.insert(u"wo");
    editor.undoManager()->undo();
    expect(editor.text() == u"one" && editor.head() == 3, "What was typed together was not undone at once");
    expect(!undo.canUndo() && undo.canRedo(), "The undone edit cannot be redone");
    editor.undoManager()->redo();
    expect(editor.text() == u"one two" && editor.head() == 7, "The edit was not done again");
    editor.erase(-1, Unit::Character);
    editor.erase(-1, Unit::Character);
    editor.undoManager()->undo();
    expect(editor.text() == u"one two" && editor.head() == 7, "What was erased did not come back at once");

    editor.select(0, 3);
    editor.insert(u"1");
    expect(!undo.canRedo(), "A new edit left something to redo");
    editor.undoManager()->undo();
    expect(
        editor.text() == u"one two" && editor.anchor() == 0 && editor.head() == 3,
        "The replaced selection did not come back"
    );
    editor.undoManager()->undo();
    expect(editor.text() == u"one", "The edit before it was lost");

    // Moving the caret, and a new line, begin another edit.
    editor.setText(u"");
    editor.insert(u"a");
    editor.insert(u"\n");
    editor.insert(u"b");
    editor.undoManager()->undo();
    expect(editor.text() == u"a\n", "The line was undone with the one before");
    editor.select(0, 0);
    editor.insert(u"c");
    editor.undoManager()->undo();
    expect(editor.text() == u"a\n", "What was typed elsewhere was joined");

    // A composition is one edit, whatever it went through.
    editor.setText(u"x");
    editor.setMarkedText(u"k", {1, 0});
    editor.setMarkedText(u"ka", {2, 0});
    editor.insert(u"\u304B");
    expect(editor.text() == u"x\u304B", "The composition was not committed");
    editor.undoManager()->undo();
    expect(editor.text() == u"x" && !undo.canUndo(), "The composition was undone in steps");
    editor.undoManager()->redo();
    expect(editor.text() == u"x\u304B", "The composition was not done again");
}

int main() {
    testConversion();
    testInsertAndErase();
    testMovement();
    testCharacters();
    testComposition();
    testUndo();
    if (failures == 0) {
        std::cout << "Text editor tests passed\n";
    }
    return failures == 0 ? 0 : 1;
}
