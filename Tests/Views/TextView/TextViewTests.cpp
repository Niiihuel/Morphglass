//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Text/TextEditing/TextSpans.h"
#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Controllers/AlertController/AlertController.h"
#include "Morphglass/Text/StringLayout/StringLayout.h"
#include "Morphglass/Views/ShapeView/ShapeView.h"
#include "Morphglass/Views/TextView/TextView.h"
#include "Typeset/TextLayout.h"

using namespace morphglass;
using namespace morphglass::testing;

namespace {
struct Delegate : TextViewDelegate {
    int changes = 0, starts = 0, stops = 0, selections = 0;

    void textViewDidChange(TextView &) override {
        ++changes;
    }

    void textViewDidBeginEditing(TextView &) override {
        ++starts;
    }

    void textViewDidEndEditing(TextView &) override {
        ++stops;
    }

    void textViewDidChangeSelection(TextView &) override {
        ++selections;
    }
};

// The knob of a selection that starts in the first line is over the edge of the text, and takes touches
// there.
void reachesBeyondItsEdge() {
    ComponentScene f({402, 874});
    auto traits = f.scene->traitCollection();
    traits.userInterfaceIdiom = UserInterfaceIdiom::Phone;
    f.scene->setTraitCollection(traits);
    auto view = std::make_shared<TextView>();
    view->setFrame({20, 100, 300, 90});
    f.root->view()->addSubview(view);
    view->setText("One two three\nFour\nFive\nSix\nSeven\nEight");
    f.advance();
    require(view->becomeFirstResponder(), "It is edited");
    view->setSelectedTextRange({4, 3});
    f.advance();
    const auto handle = [&](const char *name) {
        for (const auto &child : view->allSubviews()) {
            if (child->layer()->name() == name) {
                return child;
            }
        }
        return std::shared_ptr<View>();
    };
    const auto start = handle("TextSelectionStart");
    require(start && !start->isHidden(), "It has handles");
    require(start->layer()->superlayer() != view->layer().get(), "The text's edge does not cut them");
    const auto stem = start->convertPointToView({1, 0}, view).value();
    require(near(stem.y, 7, 2), "In the first line");
    require(view->hitTest({stem.x, -3}) == start, "The knob takes touches beyond the edge");
    require(!view->hitTest({stem.x + 60, -3}), "And nothing else does");
    view->setContentOffset({0, 10});
    f.advance();
    const auto scrolled = start->convertPointToView({1, 0}, f.window).value();
    require(near(scrolled.y, 100 + stem.y - 10, 0.5), "It scrolls with the text");
}

// An alert only borrows the keyboard.
void getsTheKeyboardBack() {
    ComponentScene f({402, 874});
    auto view = std::make_shared<TextView>();
    view->setFrame({20, 100, 300, 90});
    f.root->view()->addSubview(view);
    f.advance();
    require(view->becomeFirstResponder(), "It is edited");
    const auto alert = AlertController::create("One", "Two");
    alert->addAction(AlertAction::create("OK", AlertAction::Style::Cancel));
    f.root->present(alert, false);
    f.advance(1);
    require(!view->isFirstResponder(), "The alert has the keyboard");
    alert->dismiss(false);
    f.advance(1);
    require(view->isFirstResponder() && view->isEditing(), "The text has it again");
}
} // namespace

int main() {
    if (typeset::TextLayout::isSupported()) {
        reachesBeyondItsEdge();
        getsTheKeyboardBack();
    }
    ComponentScene f;
    auto view = std::make_shared<TextView>();
    auto delegate = std::make_shared<Delegate>();
    view->setDelegate(delegate);
    view->setFrame({20, 60, 196, 90});
    f.root->view()->addSubview(view);
    view->setText("First\r\nSecond");
    f.advance();
    require(view->text() == "First\nSecond" && !delegate->changes, "programmatic changes and line breaks");
    f.tap({45, 80});
    f.advance(0.35);
    require(f.scene->textInput() == view && view->isEditing() && delegate->starts == 1, "tap to edit");
    view->setSelectedTextRange({5, 1});
    f.key(Key::Return);
    view->insertText("Next\n");
    require(view->text() == "First\nNext\nSecond" && delegate->changes == 2, "Return edits in place");
    view->setMarkedText("な", {1, 0});
    f.key(Key::Return);
    require(view->hasMarkedText(), "marked text owns Return");
    view->insertText("名");
    require(view->text() == "First\nNext\n名Second" && !view->hasMarkedText(), "commit composition");
    view->setText("One\nTwo\nThree\nFour\nFive\nSix\nSeven\n");
    if (typeset::TextLayout::isSupported()) {
        view->setContentOffset({});
        const auto two = view->firstRectForRange({4, 9});
        require(
            near(two.origin.x, view->firstRectForRange({4, 0}).origin.x) && two.size.width > 15 &&
                two.size.width < 60 && two.size.height < 40,
            "the first line of a range"
        );
        require(view->closestOffsetToPoint({200, two.origin.y + 5}) == 7, "the end of the line at a point");
        // From the middle of a line to the break of the next.
        view->setSelectedTextRange({1, 7});
        f.advance();
        const auto bands = view->subviews();
        const auto first = bands[1]->bounds().size;
        const auto second = bands[0]->bounds().size;
        const auto edgeOf = [](const View &band) { return band.center().x + band.bounds().size.width / 2; };
        require(
            near(edgeOf(*bands[0]), edgeOf(*bands[1])) && edgeOf(*bands[0]) > 180 &&
                second.width > first.width,
            "a selection fills the lines that it goes on from"
        );
        require(
            near(bands[1]->center().y + first.height / 2, bands[0]->center().y - second.height / 2),
            "without a gap between them"
        );
        view->setSelectionHugsText(true);
        f.advance();
        const auto outline = std::dynamic_pointer_cast<ShapeView>(view->subviews()[0]);
        require(outline && !outline->isHidden() && bands[0]->isHidden(), "the selection is one outline");
        const auto around = outline->presentedPath().boundingBox();
        require(
            around && around->size.width > 25 && around->size.width < 80 &&
                near(around->size.height, first.height + second.height),
            "which ends with the text"
        );
        view->setSelectionHugsText(false);
        f.advance();
        require(outline->isHidden() && !bands[0]->isHidden(), "and is not left over");
        // Two lines that do not touch have an outline each.
        const auto curves = [](const std::vector<lightmorph::Rect> &rects) {
            const auto path = detail::roundedOutline(rects, 4);
            return std::ranges::count(path.data().verbs, lightmorph::path::Verb::Quad);
        };
        require(
            curves({{0, 0, 50, 10}, {0, 10, 30, 10}}) == 6 &&
                curves({{0, 0, 50, 10}, {0, 10, 50, 10}}) == 4 &&
                curves({{20, 0, 50, 10}, {0, 10, 30, 10}}) == 8 &&
                curves({{40, 0, 50, 10}, {0, 10, 30, 10}}) == 8,
            "a corner where a line is not as long as the next one"
        );
        view->setSelectedTextRange({2, 0});
        f.advance();
        const auto y = view->caretRect().origin.y;
        f.key(Key::Down);
        require(
            view->caretRect().origin.y > y && view->selectedTextRange().location >= 4, "down a visual line"
        );
        f.key(Key::Home);
        f.key(Key::End, Shift);
        require(view->selectedText() == "Two", "select to the end of this line");
        f.key(Key::Down);
        f.key(Key::Up);
        require(view->selectedTextRange() == TextRange{7, 0}, "vertical movement keeps the preferred column");
        view->scrollRangeToVisible({view->text().size(), 0});
        require(view->contentOffset().y > 0, "scroll to trailing empty line");
        view->setSelectedTextRange({0, 0});
        f.advance();
        require(near(view->contentOffset().y, 0), "reveal the new caret");
        view->setText("A longer paragraph that will wrap when its line has very little room.");
        const std::u16string characters = u"abc אבג def";
        const auto mixed = StringLayout::create(AttributedString("abc אבג def"), f.scene->traitCollection());
        const auto spans = [&](TextRange range) {
            return detail::spansOfRange(mixed->typesetLayout(), 0, range, characters);
        };
        require(spans({1, 9}).size() == 1, "one span across all of a mixed line");
        const auto parts = spans({2, 3});
        require(parts.size() == 2 && parts[0].second < parts[1].first, "a gap where the direction changes");
        const double narrow = view->sizeThatFits({90, 500}).height;
        require(view->sizeThatFits({300, 500}).height < narrow, "remeasure when width changes");
        view->setText("a🇦🇷\né");
        f.key(Key::Delete);
        require(view->text() == "a🇦🇷\n", "erase a grapheme cluster");
        f.key(Key::Delete);
        f.key(Key::Delete);
        require(view->text() == "a", "erase a line break and a flag");
    }
    view->setText("Read only");
    view->setEditable(false);
    require(f.scene->hasTextInputAt({34, 80}), "selectable text keeps the text pointer");
    if (typeset::TextLayout::isSupported()) {
        f.advance(0.6);
        PointerEvent mouse;
        mouse.kind = PointerKind::Mouse;
        mouse.identifier = 9;
        mouse.location = {26, 77};
        mouse.phase = PointerPhase::Began;
        mouse.buttons = 1;
        for (auto phase : {PointerPhase::Began, PointerPhase::Moved, PointerPhase::Ended}) {
            mouse.phase = phase;
            mouse.timestamp = f.time;
            sendTouch(f.scene, mouse);
            f.advance();
            mouse.location.x = 113;
        }
        require(view->selectedText() == "Read only", "mouse drag selects in a read-only scroll view");
    }
    view->performAction("selectAll", nullptr, nullptr);
    view->insertText("no");
    require(!view->isEditing() && !f.scene->textInput() && delegate->stops == 1, "read-only hides keyboard");
    require(
        view->selectedText() == "Read only" && view->canPerformAction("copy", nullptr) &&
            !view->canPerformAction("cut", nullptr),
        "read-only permits copying"
    );
    view->setSelectable(false);
    require(
        !view->isFirstResponder() && !view->becomeFirstResponder() && delegate->selections,
        "disable selection"
    );
    return 0;
}
