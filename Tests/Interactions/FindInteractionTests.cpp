//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Text/TextEditing/TextSearch.h"
#include "Tests/Support/ComponentScene.h"
#include "UiUi/Events/UndoManager/UndoManager.h"
#include "UiUi/Interactions/FindInteraction/FindInteraction.h"
#include "UiUi/Views/TextView/TextView.h"
#include <iostream>

namespace {
using namespace uiui;
using namespace uiui::testing;

#if defined(__APPLE__)
constexpr uint32_t primary = Command;
#else
constexpr uint32_t primary = ControlModifier;
#endif

void searching() {
    const auto found = [](std::u16string_view text, std::u16string_view query, bool matchesCase, bool words) {
        std::vector<size_t> offsets;
        for (const auto &range : detail::rangesOfText(text, query, matchesCase, words)) {
            offsets.push_back(range.location);
        }
        return offsets;
    };
    using Offsets = std::vector<size_t>;
    require(found(u"One one ONE", u"one", false, false) == Offsets{0, 4, 8}, "The case was not ignored");
    require(found(u"One one ONE", u"one", true, false) == Offsets{4}, "The case was ignored");
    require(
        found(u"\u00C1RBOL \u00E1rbol", u"\u00E1rbol", false, false) == Offsets{0, 6}, "Accents have a case"
    );
    require(found(u"cat concat cat", u"cat", false, true) == Offsets{0, 11}, "Part of a word was found");
    require(found(u"aaaa", u"aa", false, false) == Offsets{0, 2}, "The results overlap");
    require(found(u"text", u"", false, false).empty(), "Nothing was found somewhere");
}

void finding() {
    ComponentScene scene;
    const auto text = std::make_shared<TextView>();
    text->setFrame({0, 0, 400, 800});
    text->setText("red green red blue red");
    scene.root->view()->addSubview(text);
    text->setFindInteractionEnabled(true);
    scene.advance(0.1);
    text->becomeFirstResponder();
    text->setSelectedTextRange({5, 0});
    const auto &find = *text->findInteraction();
    require(
        scene.key(Key::Unknown, primary, "f") && find.isFindNavigatorVisible(), "The shortcut shows no bar"
    );
    scene.advance(1);
    const auto field = scene.scene->textInput();
    require(field && !text->isFirstResponder(), "What to find is not being typed");
    const double inset = text->contentInset().bottom_;
    require(inset > 44, "The bar covers the end of the text");
    field->insertText("red");
    scene.advance(0.5);
    const auto &session = *find.session();
    require(
        session.resultCount() == 3 && session.currentResult() == 1, "The search does not start at the caret"
    );
    scene.key(Key::Return);
    require(session.currentResult() == 2, "Return does not go to the next result");
    scene.key(Key::Unknown, primary, "g");
    require(session.currentResult() == 0, "The results do not go around");
    scene.key(Key::Return, Shift);
    require(session.currentResult() == 2, "Shift does not go back");

    scene.key(Key::Escape);
    scene.advance(1);
    require(
        !find.isFindNavigatorVisible() && text->isFirstResponder(), "Escape does not go back to the text"
    );
    require(text->selectedTextRange() == TextRange{19, 3}, "The result is not selected");
    require(near(text->contentInset().bottom_, 0), "The room of the bar stayed");
}

void replacing() {
    ComponentScene scene;
    const auto text = std::make_shared<TextView>();
    text->setFrame({0, 0, 400, 800});
    text->setText("red green red blue red");
    scene.root->view()->addSubview(text);
    text->setFindInteractionEnabled(true);
    text->setSelectedTextRange({0, 0});
    const auto find = text->findInteraction();
    find->setSearchText("red");
    find->presentFindNavigator(true);
    scene.advance(1);
    require(find->session()->resultCount() == 3, "What was searched before is not found");
    find->session()->replaceCurrent("pink");
    scene.advance(0.1);
    require(text->text() == "pink green red blue red", "The result was not replaced: " + text->text());
    require(
        find->session()->resultCount() == 2 && find->session()->currentResult() == 0,
        "It does not go on to the next"
    );
    find->session()->replaceAll("dark red");
    scene.advance(0.1);
    require(text->text() == "pink green dark red blue dark red", "Not all were replaced: " + text->text());
    text->undoManager()->undo();
    require(text->text() == "pink green red blue red", "They are not undone at once: " + text->text());

    text->setFindInteractionEnabled(false);
    scene.advance(1);
    require(!find->isFindNavigatorVisible(), "The bar stayed after turning it off");
    find->presentFindNavigator();
    require(!find->isFindNavigatorVisible(), "It shows without a view");
}
} // namespace

int main() {
    try {
        searching();
        finding();
        replacing();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
