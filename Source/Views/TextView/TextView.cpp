//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Views/TextView/TextView.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Controllers/AlertController/AlertController.h"
#include "Source/Menus/ContextMenu/Internal/ContextMenuView.h"
#include "Source/Application/Internal/TelevisionMeasures.h"
#include "Source/Text/TextEditing/TextEditor.h"
#include "Source/Text/TextEditing/TextEditMenu.h"
#include "Source/Text/TextEditing/TextSelection.h"
#include "Source/Text/TextEditing/TextSpans.h"
#include "Morphglass/Interactions/FindInteraction/FindInteraction.h"
#include "Morphglass/Text/StringLayout/StringLayout.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/ShapeView/ShapeView.h"
#include <algorithm>
#include <cmath>

namespace morphglass {
namespace {
using Unit = detail::TextEditor::Unit;

// Of a selection that hugs the text.
constexpr double selectionRadius = 4;
// How much of the size of the font a selected line break takes.
constexpr double lineBreakShare = 0.35;

bool lineBreak(char16_t unit) {
    return unit == '\r' || unit == '\n' || unit == 0x85 || unit == 0x2028 || unit == 0x2029;
}

std::u16string multiline(std::string_view string) {
    auto text = detail::utf16FromUTF8(string);
    size_t to = 0;
    char16_t previous = 0;
    for (const auto unit : text) {
        if (unit != '\n' || previous != '\r') {
            text[to++] = lineBreak(unit) ? '\n' : unit;
        }
        previous = unit;
    }
    text.resize(to);
    return text;
}

double height(const std::shared_ptr<const StringLayout> &layout, const Font &font) {
    return std::ceil(layout && !layout->lines().empty() ? layout->size().height : font.lineHeight());
}
} // namespace

TextView::TextView()
    : editor_(std::make_unique<detail::TextEditor>()), textView_(std::make_shared<View>()),
      caret_(std::make_shared<View>()) {
    setContentInsetAdjustmentBehavior(ScrollViewContentInsetAdjustmentBehavior::Never);
    setShowsHorizontalScrollIndicator(false);
    textView_->setUserInteractionEnabled(false);
    caret_->setUserInteractionEnabled(false);
    caret_->layer()->setCornerRadius(1);
    editor_->didUndo = [this] { textDidChange(true); };
    editor_->isBoundary = [this](size_t offset) {
        const auto &lines = layout();
        return !lines || lines->lines().empty() ||
               lines->typesetLayout().caretOffsets(lineAt(offset), offset).has_value();
    };
}

TextView::~TextView() {
    if (blinkTimer_) {
        blinkTimer_->invalidate();
    }
}

std::shared_ptr<TextViewDelegate> TextView::textDelegate() const {
    return std::dynamic_pointer_cast<TextViewDelegate>(delegate());
}

std::string TextView::text() const {
    return detail::utf8FromUTF16(editor_->text());
}

void TextView::setText(std::string_view text) {
    editor_->setText(multiline(text));
    textDidChange(false);
}

void TextView::setFont(Font font) {
    font_ = detail::isTelevision(traitCollection())
                ? font.fontAdjustedForContentSizeCategory(traitCollection())
                : std::move(font);
    invalidateTextLayout();
}

void TextView::setTextColor(Color color) {
    color_ = std::move(color);
    invalidateTextLayout();
}

void TextView::setTextAlignment(TextAlignment alignment) {
    alignment_ = alignment;
    invalidateTextLayout();
}

void TextView::setTextContainerInset(EdgeInsets inset) {
    if (inset_ != inset) {
        inset_ = inset;
        invalidateTextLayout();
    }
}

void TextView::setEditable(bool editable) {
    if (editable_ == editable) {
        return;
    }
    editable_ = editable;
    if (editable) {
        selectable_ = true;
    }
    if (isFirstResponder()) {
        firstResponderStatusDidChange(true);
    }
    setNeedsLayout();
}

void TextView::setSelectable(bool selectable) {
    selectable_ = selectable;
    if (!selectable) {
        setEditable(false);
        if (isFirstResponder()) {
            resignFirstResponder();
        }
    }
    setNeedsLayout();
}

TextRange TextView::selectedTextRange() const {
    return editor_->selection();
}

void TextView::setSelectedTextRange(TextRange range) {
    const size_t length = editor_->text().size();
    const size_t start = std::min(range.location, length);
    editor_->select(start, start + std::min(range.length, length - start));
    selectionDidChange();
}

void TextView::scrollRangeToVisible(TextRange range) {
    rangeToReveal_ = range;
    setNeedsLayout();
    layoutIfNeeded();
}

lightmorph::Size TextView::sizeThatFits(lightmorph::Size size) const {
    const auto width = std::isfinite(size.width) && size.width > 0 ? size.width : 1000000;
    const auto measured = measure(std::max(1., width - inset_.left - inset_.right));
    return {
        std::min(width, std::ceil(measured ? measured->size().width : 0) + inset_.left + inset_.right),
        height(measured, font_) + inset_.top + inset_.bottom
    };
}

// MARK: Text input

void TextView::insertText(std::string_view text) {
    if (!editable_ || (text.empty() && !hasMarkedText() && !editor_->selection().length)) {
        return;
    }
    editor_->insert(multiline(text));
    textDidChange(true);
}

void TextView::setMarkedText(std::string_view text, TextRange selection) {
    if (!editable_ || (text.empty() && !hasMarkedText())) {
        return;
    }
    editor_->setMarkedText(multiline(text), selection);
    textDidChange(true);
}

void TextView::unmarkText() {
    if (hasMarkedText()) {
        editor_->unmark();
        selectionDidChange();
    }
}

bool TextView::hasMarkedText() const {
    return editor_->markedRange().has_value();
}

std::string TextView::selectedText() const {
    return editor_->textInRange(editor_->selection());
}

lightmorph::Rect TextView::caretRect() const {
    auto rect = caretAt(editor_->head(), visualLine_);
    rect.origin = convertPointToView(rect.origin, window()).value_or(rect.origin);
    return rect;
}

size_t TextView::textLength() const {
    return editor_->text().size();
}

std::string TextView::textInRange(TextRange range) const {
    return editor_->textInRange(range);
}

std::optional<TextRange> TextView::markedTextRange() const {
    return editor_->markedRange();
}

lightmorph::Rect TextView::firstRectForRange(TextRange range) const {
    const size_t line = lineAt(range.location);
    auto rect = caretAt(range.location, line);
    const double end = caretAt(std::max(range.location, std::min(range.end(), lineEnd(line))), line).origin.x;
    rect.size.width = std::abs(end - rect.origin.x);
    rect.origin.x = std::min(end, rect.origin.x);
    rect.origin = convertPointToView(rect.origin, window()).value_or(rect.origin);
    return rect;
}

size_t TextView::closestOffsetToPoint(lightmorph::Point point) {
    const auto window = this->window();
    return offsetAt(window ? window->convertPointToView(point, shared_from_this()).value_or(point) : point);
}

bool TextView::canBecomeFirstResponder() const {
    return selectable_ && isUserInteractionEnabled();
}

void TextView::firstResponderStatusDidChange(bool focused) {
    if (showsMenu_) {
        return;
    }
    if (!focused && editing_) {
        // A menu or an alert only borrows the keyboard.
        const auto window = this->window();
        const auto responder = window ? window->firstResponder() : nullptr;
        const std::weak_ptr<TextView> weak = std::static_pointer_cast<TextView>(shared_from_this());
        const auto comeBack = [weak] {
            if (const auto text = weak.lock(); text && text->window()) {
                text->becomeFirstResponder();
            }
        };
        if (const auto menu = std::dynamic_pointer_cast<detail::contextMenu::ContextMenuView>(responder)) {
            menu->setReturnsFocus(comeBack);
        } else if (const auto alert = std::dynamic_pointer_cast<AlertController>(responder)) {
            alert->returnsFocus_ = comeBack;
        }
    }
    if (!focused || !editable_) {
        endEditing();
    } else if (!editing_) {
        editing_ = true;
        selectionDidChange(false);
        if (const auto observer = textDelegate()) {
            observer->textViewDidBeginEditing(*this);
        }
    }
    setNeedsLayout();
}

void TextView::endEditing() {
    if (selection_) {
        selection_->dismiss();
    }
    if (editing_) {
        editing_ = false;
        editor_->unmark();
        selectionDidChange(false);
        if (const auto observer = textDelegate()) {
            observer->textViewDidEndEditing(*this);
        }
    }
}

void TextView::didMoveFromWindow(const std::shared_ptr<View> &from, const std::shared_ptr<View> &to) {
    ScrollView::didMoveFromWindow(from, to);
    if (!to) {
        showsMenu_ = false;
        endEditing();
    }
}

bool TextView::handleKeyEvent(const KeyEvent &event) {
    // A remote goes over it, and up and down leave it from its first and last lines while it writes.
    const auto window = this->window();
    const bool television = window && detail::isTelevision(window->traitCollection());
    if (!event.pressed || !selectable_ || (television && !isFirstResponder())) {
        return ScrollView::handleKeyEvent(event);
    }
    if (selection_) {
        selection_->dismiss();
    }
    if (hasMarkedText() && event.key != Key::Unknown && event.key != Key::Tab) {
        return true;
    }
    if (detail::handleEditingShortcut(*this, event)) {
        return true;
    }
    const bool extend = event.modifiers & Shift;
    const bool document = event.modifiers & detail::shortcutModifiers;
    const bool wholeLine = event.modifiers & detail::lineModifiers;
    const Unit unit = (event.modifiers & detail::wordModifiers) ? Unit::Word : Unit::Character;
    const auto head = editor_->head();
    const auto line = visualLine_.value_or(lineAt(head));
    const auto &lines = layout();
    const auto start = [&](size_t index) {
        return lines && index < lines->lines().size() ? lines->lines()[index].location : size_t{0};
    };
    const auto move = [&](size_t offset, std::optional<size_t> visual = {}, std::optional<double> x = {}) {
        editor_->select(extend ? editor_->anchor() : offset, offset);
        selectionDidChange();
        visualLine_ = visual;
        preferredX_ = x;
        return true;
    };
    switch (event.key) {
        case Key::Home:
            return document ? move(0) : move(start(line), line);
        case Key::End:
            return document ? move(editor_->text().size()) : move(lineEnd(line), line);
        case Key::Up:
        case Key::Down: {
            const bool up = event.key == Key::Up;
            const bool atTheEdge = !lines || (up ? line == 0 : line + 1 >= lines->lines().size());
            if (television && atTheEdge) {
                return ScrollView::handleKeyEvent(event);
            }
            if (wholeLine || atTheEdge) {
                return move(up ? 0 : editor_->text().size());
            }
            const size_t next = up ? line - 1 : line + 1;
            const double x = preferredX_.value_or(caretAt(head, line).origin.x);
            const auto rect = caretAt(start(next), next);
            const auto offset = offsetAt({x, rect.origin.y + rect.size.height / 2});
            return move(std::clamp(offset, start(next), lineEnd(next)), next, x);
        }
        case Key::Left:
        case Key::Right: {
            int direction = event.key == Key::Left ? -1 : 1;
            if (caretAt(start(line), line).origin.x > caretAt(lineEnd(line), line).origin.x) {
                direction = -direction;
            }
            if (wholeLine) {
                return move(direction < 0 ? start(line) : lineEnd(line), line);
            }
            const auto range = editor_->selection();
            if (range.length && !extend && unit == Unit::Character) {
                return move(direction < 0 ? range.location : range.end());
            }
            return move(editor_->offset(head, direction, unit));
        }
        case Key::Delete:
        case Key::ForwardDelete: {
            if (!editable_) {
                return false;
            }
            const int direction = event.key == Key::Delete ? -1 : 1;
            if (wholeLine && !editor_->selection().length) {
                editor_->select(head, direction < 0 ? start(line) : lineEnd(line));
            }
            if (editor_->erase(direction, unit)) {
                textDidChange(true);
            }
            return true;
        }
        case Key::Return:
            if (!editable_) {
                return false;
            }
            insertText("\n");
            return true;
        default:
            return ScrollView::handleKeyEvent(event);
    }
}

bool TextView::canPerformAction(std::string_view action, const std::shared_ptr<Responder> &sender) const {
    if (action == "cut" || action == "copy") {
        return selectable_ && (editable_ || action == "copy") && editor_->selection().length;
    }
    if (action == "paste") {
        return editable_ && Pasteboard::general().hasString();
    }
    if (action == "selectAll") {
        return selectable_ && editor_->selection().length < editor_->text().size();
    }
    if (action == "undo") {
        return editable_ && editor_->undoManager()->canUndo();
    }
    if (action == "redo") {
        return editable_ && editor_->undoManager()->canRedo();
    }
    return ScrollView::canPerformAction(action, sender);
}

std::shared_ptr<UndoManager> TextView::undoManager() {
    return editor_->undoManager();
}

void TextView::performAction(
    std::string_view action, const std::shared_ptr<Responder> &sender, const Event *event
) {
    if (!detail::performEditingAction(*this, action, sender)) {
        ScrollView::performAction(action, sender, event);
    }
}

bool TextView::pointInside(lightmorph::Point point) const {
    return ScrollView::pointInside(point) || (selection_ && selection_->containsHandle(point));
}

void TextView::touchesBegan(const Touches &touches, const Event &event) {
    const auto touch = event.firstTouchForView(*this);
    selecting_ = selectable_ && selection_ && touch && selection_->begin(touch, event);
    if (!selecting_) {
        ScrollView::touchesBegan(touches, event);
    }
}

void TextView::touchesMoved(const Touches &touches, const Event &event) {
    if (selecting_) {
        if (const auto touch = event.firstTouchForView(*this)) {
            selection_->move(touch);
        }
    } else {
        ScrollView::touchesMoved(touches, event);
    }
}

void TextView::touchesEnded(const Touches &touches, const Event &event) {
    if (selecting_) {
        selecting_ = false;
        selection_->end();
    } else {
        ScrollView::touchesEnded(touches, event);
    }
}

void TextView::touchesCancelled(const Touches &touches, const Event &event) {
    selecting_ = false;
    ScrollView::touchesCancelled(touches, event);
}

// MARK: Text layout

void TextView::invalidateTextLayout() {
    layout_.reset();
    visualLine_.reset();
    setNeedsLayout();
}

void TextView::textDidChange(bool byUser) {
    if (selection_) {
        selection_->dismiss();
    }
    highlights_.clear();
    lifted_.reset();
    invalidateTextLayout();
    if (find_) {
        find_->contentDidChange();
    }
    if (!byUser) {
        lastSelection_ = editor_->selection();
        rangeToReveal_.reset();
    }
    selectionDidChange(byUser);
    if (byUser) {
        if (const auto observer = textDelegate()) {
            observer->textViewDidChange(*this);
        }
    }
}

void TextView::selectionDidChange(bool reveal) {
    preferredX_.reset();
    visualLine_.reset();
    if (reveal) {
        rangeToReveal_ = TextRange{editor_->head(), 0};
    }
    setNeedsLayout();
    detail::resetCaretBlink(
        blinkTimer_, caret_, editing_ && !editor_->selection().length ? window() : nullptr
    );
    if (lastSelection_ != editor_->selection()) {
        lastSelection_ = editor_->selection();
        if (const auto observer = textDelegate()) {
            observer->textViewDidChangeSelection(*this);
        }
    }
}

std::shared_ptr<const StringLayout> TextView::measure(double width) const {
    if (layout_ && width == layoutWidth_) {
        return layout_;
    }
    TextAttributes attributes;
    attributes.font = font_;
    attributes.foregroundColor = color_;
    ParagraphStyle paragraph;
    paragraph.alignment = alignment_;
    attributes.paragraphStyle = paragraph;
    typeset::LayoutConstraints constraints;
    constraints.size = {width, 1000000};
    return StringLayout::create(
        AttributedString(text()), traitCollection(), constraints, attributes, drawn_.get()
    );
}

const std::shared_ptr<const StringLayout> &TextView::layout() const {
    const double width = std::max(1., bounds().size.width - inset_.left - inset_.right);
    if (!layout_ || layoutWidth_ != width) {
        layout_ = measure(width);
        layoutWidth_ = width;
    }
    return layout_;
}

size_t TextView::lineAt(size_t offset) const {
    if (!layout()) {
        return 0;
    }
    const auto &lines = layout_->lines();
    const auto next =
        std::upper_bound(lines.begin(), lines.end(), offset, [](size_t offset, const auto &line) {
            return offset < line.location;
        });
    return next == lines.begin() ? 0 : static_cast<size_t>(next - lines.begin() - 1);
}

size_t TextView::lineEnd(size_t index) const {
    if (!layout() || index >= layout_->lines().size()) {
        return editor_->text().size();
    }
    const auto &line = layout_->lines()[index];
    const auto end = line.location + line.length;
    return end > line.location && editor_->text()[end - 1] == '\n' ? end - 1 : end;
}

lightmorph::Rect TextView::caretAt(size_t offset, std::optional<size_t> visual) const {
    const auto &lines = layout();
    const size_t index = visual.value_or(lineAt(offset));
    if (lines && index < lines->lines().size()) {
        const auto &line = lines->lines()[index];
        const auto caret = lines->typesetLayout().caretOffsets(index, offset);
        const double x = caret ? caret->primary : line.baseline.x;
        return {inset_.left + x, inset_.top + line.baseline.y - line.ascent, 2, line.ascent + line.descent};
    }
    const double x = alignment_ == TextAlignment::Center  ? layoutWidth_ / 2
                     : alignment_ == TextAlignment::Right ? layoutWidth_
                                                          : 0;
    return {inset_.left + x, inset_.top, 2, font_.lineHeight()};
}

size_t TextView::offsetAt(lightmorph::Point point) const {
    const auto &lines = layout();
    const auto hit =
        lines ? lines->typesetLayout().hitTest({point.x - inset_.left, point.y - inset_.top}) : std::nullopt;
    return hit ? std::min(hit->utf16Offset, lineEnd(hit->lineIndex)) : 0;
}

void TextView::revealRange(TextRange range) {
    const size_t length = editor_->text().size();
    const size_t start = std::min(length, range.location);
    const size_t end = start + std::min(length - start, range.length);
    const auto first = caretAt(start, !range.length && start == editor_->head() ? visualLine_ : std::nullopt);
    const auto last = range.length ? caretAt(end) : first;
    const double y = first.origin.y - inset_.top;
    scrollRectToVisible({0, y, 0, last.origin.y + last.size.height + inset_.bottom - y});
}

bool TextView::runsLeftward(size_t line) const {
    const double start = caretAt(layout_->lines()[line].location, line).origin.x;
    const double end = caretAt(lineEnd(line), line).origin.x;
    return start > end || (start == end && start - inset_.left > layoutWidth_ / 2);
}

std::pair<double, double> TextView::extentOf(size_t index, TextRange selection) const {
    const auto &lines = layout_->lines();
    const auto &line = lines[index];
    double top = inset_.top + line.baseline.y - line.ascent;
    double bottom = top + line.ascent + line.descent;
    if (selection.length) {
        const auto outset = detail::lineOutsetOf(*this);
        if (selection.location >= line.location) {
            top -= outset.above;
        }
        const bool goesOn = index + 1 < lines.size() && selection.end() > lines[index + 1].location;
        bottom = goesOn ? extentOf(index + 1).first : bottom + outset.below;
    }
    const double scale = std::max(1.0, traitCollection().displayScale);
    return {std::round(top * scale) / scale, std::round(bottom * scale) / scale};
}

lightmorph::Rect TextView::selectionEdge(bool start) const {
    const auto range = editor_->selection();
    const size_t offset = start ? range.location : range.end();
    if (!range.length || !layout_ || layout_->lines().empty()) {
        return caretAt(offset);
    }
    const size_t line = lineAt(start ? offset : offset - 1);
    const auto [top, bottom] = extentOf(line, range);
    const double x = offset <= lineEnd(line) || hugsText_
                         ? caretAt(std::min(offset, lineEnd(line)), line).origin.x
                         : inset_.left + (runsLeftward(line) ? 0 : layoutWidth_);
    return {x, top, 2, bottom - top};
}

// Only the lines in view, for a range may span many pages.
std::vector<lightmorph::Rect> TextView::visibleRects(TextRange range, bool selection) const {
    std::vector<lightmorph::Rect> rects;
    if (!range.length || !layout_ || layout_->lines().empty()) {
        return rects;
    }
    const auto &lines = layout_->lines();
    const auto viewport = bounds();
    const auto visible = std::lower_bound(
        lines.begin(), lines.end(), viewport.origin.y - inset_.top, [](const auto &line, double y) {
            return line.baseline.y + line.descent < y;
        }
    );
    for (size_t i = std::max(lineAt(range.location), static_cast<size_t>(visible - lines.begin()));
         i < lines.size();
         ++i) {
        const auto &line = lines[i];
        const auto [top, bottom] = extentOf(i, selection ? range : TextRange{});
        if (line.location >= range.end() || top > viewport.origin.y + viewport.size.height) {
            break;
        }
        const size_t start = std::max(range.location, line.location);
        const size_t end = std::max(start, std::min(range.end(), lineEnd(i)));
        auto spans = detail::spansOfRange(layout_->typesetLayout(), i, {start, end - start}, editor_->text());
        const bool comes = selection && range.location < line.location;
        const bool goes = selection && range.end() > lineEnd(i);
        if (spans.empty() && goes) {
            const double edge = caretAt(end, i).origin.x - inset_.left;
            spans.emplace_back(edge, edge);
        }
        if (hugsText_ && goes && !spans.empty() && editor_->text()[lineEnd(i)] == '\n') {
            const double width = font_.pointSize() * lineBreakShare;
            (runsLeftward(i) ? spans.front().first : spans.back().second) += runsLeftward(i) ? -width : width;
        } else if (!hugsText_ && (comes || goes) && !spans.empty()) {
            const bool leftward = runsLeftward(i);
            if (leftward ? goes : comes) {
                spans.front().first = 0;
            }
            if (leftward ? comes : goes) {
                spans.back().second = layoutWidth_;
            }
            if (comes && goes) {
                spans = {{0, layoutWidth_}};
            }
        }
        for (const auto &[left, right] : spans) {
            rects.push_back({inset_.left + left, top, right - left, bottom - top});
        }
    }
    return rects;
}

void TextView::drawRange(TextRange range, bool marked) {
    auto rects = visibleRects(range, !marked);
    if (marked) {
        for (auto &rect : rects) {
            rect.origin.y += rect.size.height - 1;
            rect.size.height = 1;
        }
    }
    detail::showBands(
        *this,
        marked ? markedRects_ : selectionRects_,
        rects,
        marked ? tintColor() : selectionColor_.value_or(detail::textColorsOf(*this).selection)
    );
}

void TextView::drawSelection(TextRange range) {
    const auto rects = visibleRects(range, true);
    if (selectionShape_) {
        selectionShape_->setHidden(rects.empty());
    }
    if (rects.empty()) {
        return;
    }
    lightmorph::Point least = rects.front().origin;
    lightmorph::Point most = least;
    std::vector<double> numbers;
    for (const auto &[origin, size] : rects) {
        least = {std::min(least.x, origin.x), std::min(least.y, origin.y)};
        most = {std::max(most.x, origin.x + size.width), std::max(most.y, origin.y + size.height)};
        numbers.insert(numbers.end(), {origin.x, origin.y, size.width, size.height});
    }
    // From the corner of the view, for a selection that scrolls to be the same one.
    for (size_t index = 0; index < numbers.size(); index += 4) {
        numbers[index] -= least.x;
        numbers[index + 1] -= least.y;
    }
    auto shape = Shape::custom(
        "selection",
        [](lightmorph::Rect, const std::vector<double> &all) {
            std::vector<lightmorph::Rect> lines;
            for (size_t index = 0; index + 3 < all.size(); index += 4) {
                lines.push_back({all[index], all[index + 1], all[index + 2], all[index + 3]});
            }
            return detail::roundedOutline(lines, selectionRadius);
        },
        std::move(numbers)
    );
    const Color color = selectionColor_.value_or(detail::textColorsOf(*this).selection);
    View::performWithoutAnimation([&] {
        if (!selectionShape_) {
            selectionShape_ = ShapeView::create(shape, color);
            selectionShape_->setUserInteractionEnabled(false);
            insertSubview(selectionShape_, 0);
        }
        selectionShape_->setShape(std::move(shape));
        selectionShape_->setFill(color);
        selectionShape_->setFrame({least.x, least.y, most.x - least.x, most.y - least.y});
    });
}

void TextView::setSelectionHugsText(bool hugs) {
    hugsText_ = hugs;
    setNeedsLayout();
}

void TextView::setSelectionColor(std::optional<Color> color) {
    selectionColor_ = std::move(color);
    setNeedsLayout();
}

void TextView::drawHighlights() {
    std::vector<lightmorph::Rect> rects;
    if (!highlights_.empty() && layout_) {
        // The first one that may be in view.
        const size_t first = offsetAt({inset_.left, bounds().origin.y});
        const size_t last =
            offsetAt({bounds().size.width - inset_.right, bounds().origin.y + bounds().size.height});
        for (auto range = std::ranges::lower_bound(highlights_, first, {}, &TextRange::end);
             range != highlights_.end() && range->location <= last;
             ++range) {
            std::ranges::move(visibleRects(*range), std::back_inserter(rects));
        }
    }
    detail::showBands(*this, highlightRects_, rects, Color::systemYellow().withAlphaComponent(0.3f));
    const auto range = lifted_ && *lifted_ < highlights_.size() ? highlights_[*lifted_] : TextRange{};
    const auto lifted = visibleRects(range);
    while (liftedViews_.size() < lifted.size()) {
        auto view = std::make_shared<Label>();
        view->setUserInteractionEnabled(false);
        view->setTextColor(Color::black());
        view->setBackgroundColor(Color::systemYellow());
        view->setTextAlignment(TextAlignment::Center);
        view->layer()->setCornerRadius(4);
        addSubview(view);
        liftedViews_.push_back(std::move(view));
    }
    for (size_t index = 0; index < liftedViews_.size(); ++index) {
        const auto &view = liftedViews_[index];
        view->setHidden(index >= lifted.size());
        if (index >= lifted.size()) {
            continue;
        }
        view->setFont(font_);
        // Of a range that takes several lines only the background is lifted.
        view->setText(
            lifted.size() == 1 ? detail::utf8FromUTF16(
                                     std::u16string_view(editor_->text()).substr(range.location, range.length)
                                 )
                               : std::string()
        );
        const auto &rect = lifted[index];
        view->setBounds({0, 0, rect.size.width + 4, rect.size.height});
        view->setCenter({rect.origin.x + rect.size.width / 2, rect.origin.y + rect.size.height / 2});
        view->setAlpha(lifted.size() == 1 ? 1 : 0.5);
        if (lifts_) {
            view->setTransform(lightmorph::Transform3D::scale(1.3, 1.3));
            View::animateSpring(0.3, 0.3, 0, 0, {}, [&] { view->setTransform(lightmorph::Transform3D()); });
        }
    }
    if (!lifted.empty()) {
        lifts_ = false;
    }
}

void TextView::setHighlightedRanges(std::vector<TextRange> ranges, std::optional<size_t> lifted) {
    lifts_ = lifted && (lifted != lifted_ || ranges != highlights_);
    highlights_ = std::move(ranges);
    lifted_ = lifted;
    setNeedsLayout();
}

void TextView::replaceRange(TextRange range, std::string_view text) {
    editor_->select(range.location, range.end());
    editor_->insert(multiline(text));
    textDidChange(true);
}

void TextView::setFindInteractionEnabled(bool enabled) {
    if (enabled == isFindInteractionEnabled()) {
        return;
    }
    if (enabled) {
        find_ = FindInteraction::forTextView(std::static_pointer_cast<TextView>(shared_from_this()));
        addInteraction(find_);
    } else {
        removeInteraction(std::exchange(find_, nullptr));
    }
}

std::vector<KeyCommand> TextView::keyCommands() const {
    return find_ ? find_->keyCommands() : ScrollView::keyCommands();
}

void TextView::layoutSubviews() {
    if (!selection_) {
        addSubview(textView_);
        addSubview(caret_);
        menuDelegate_ = std::make_shared<detail::TextEditMenu<TextView>>(
            std::static_pointer_cast<TextView>(shared_from_this())
        );
        addInteraction(std::make_shared<detail::SecondaryClickMenuInteraction>(menuDelegate_));
        addInteraction(std::make_shared<DropInteraction>(menuDelegate_));
        selection_ = std::make_shared<detail::TextSelection>(
            *editor_,
            [this](size_t offset) { return caretAt(offset); },
            [this](bool start) { return selectionEdge(start); },
            [this](lightmorph::Point point) { return offsetAt(point); },
            [this] { selectionDidChange(); }
        );
        selection_->install(shared_from_this());
    }
    if (layoutWidth_ != bounds().size.width - inset_.left - inset_.right) {
        visualLine_.reset();
    }
    if (find_ && std::exchange(findSize_, bounds().size) != bounds().size) {
        find_->contentDidLayout();
    }
    const auto &lines = layout();
    const double h = height(lines, font_);
    const lightmorph::Size size{layoutWidth_, h};
    textView_->setFrame({inset_.left, inset_.top, size.width, h});
    if (drawn_ != lines) {
        drawn_ = lines;
        const auto image = lines ? lines->image(size, traitCollection().displayScale) : nullptr;
        textView_->layer()->setContent(image ? image->makeContent() : nullptr);
    }
    setContentSize({bounds().size.width, h + inset_.top + inset_.bottom});
    ScrollView::layoutSubviews();
    if (rangeToReveal_) {
        const auto range = *rangeToReveal_;
        rangeToReveal_.reset();
        revealRange(range);
    }
    const bool focused = isFirstResponder() || showsMenu_;
    caret_->setHidden(!editing_ || editor_->selection().length);
    caret_->setBackgroundColor(detail::textColorsOf(*this).caret);
    caret_->setFrame(detail::caretFrame(*this, caretAt(editor_->head(), visualLine_)));
    const auto selection = focused ? editor_->selection() : TextRange{};
    drawRange(hugsText_ ? TextRange{} : selection, false);
    drawSelection(hugsText_ ? selection : TextRange{});
    drawRange(editor_->markedRange().value_or(TextRange{}), true);
    drawHighlights();
    selection_->layout();
}

void TextView::traitCollectionDidChange(const TraitCollection &previous) {
    ScrollView::traitCollectionDidChange(previous);
    if (detail::isTelevision(traitCollection()) != detail::isTelevision(previous)) {
        font_ = font_.fontAdjustedForContentSizeCategory(traitCollection());
    }
    invalidateTextLayout();
}

void TextView::tintColorDidChange() {
    ScrollView::tintColorDidChange();
    setNeedsLayout();
}
} // namespace morphglass
