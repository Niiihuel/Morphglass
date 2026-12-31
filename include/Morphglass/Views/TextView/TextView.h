//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Text/AttributedString/AttributedString.h"
#include "Morphglass/Text/TextInput/TextInput.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"

namespace morphglass {
class TextView;
class Timer;
class StringLayout;
class ContextMenuInteraction;

namespace detail {
class TextEditor;
class TextSelection;
template <class Input> class TextEditMenu;
} // namespace detail

// Set as the scroll view's delegate to also observe user edits.
class FindInteraction;
class Label;
class ShapeView;

class TextViewDelegate : public ScrollViewDelegate {
    public:
    virtual void textViewDidBeginEditing(TextView &) {}

    virtual void textViewDidEndEditing(TextView &) {}

    virtual void textViewDidChange(TextView &) {}

    virtual void textViewDidChangeSelection(TextView &) {}
};

// A scrolling, multiline plain-text editor. TextRange uses UTF-16 offsets, including line breaks.
class TextView : public ScrollView, public TextInput {
    public:
    TextView();
    ~TextView() override;

    std::string text() const;
    void setText(std::string_view text);

    const Font &font() const {
        return font_;
    }

    void setFont(Font font);

    const Color &textColor() const {
        return color_;
    }

    void setTextColor(Color color);

    TextAlignment textAlignment() const {
        return alignment_;
    }

    void setTextAlignment(TextAlignment alignment);

    EdgeInsets textContainerInset() const {
        return inset_;
    }

    void setTextContainerInset(EdgeInsets inset);

    bool isEditable() const override {
        return editable_;
    }

    void setEditable(bool editable);

    bool isSelectable() const {
        return selectable_;
    }

    void setSelectable(bool selectable);

    bool isEditing() const {
        return editing_;
    }

    TextRange selectedTextRange() const override;
    void setSelectedTextRange(TextRange range) override;
    void scrollRangeToVisible(TextRange range);

    // Whether the selection ends where the text of each line does, in one outline with round corners, as in
    // the editors of code. Without it, the default, it fills the lines that it goes on from.
    bool selectionHugsText() const {
        return hugsText_;
    }

    void setSelectionHugsText(bool hugs);

    // None is that of the tint.
    void setSelectionColor(std::optional<Color> color);

    // The user can undo it.
    void replaceRange(TextRange range, std::string_view text);

    // Marks ranges, which must be in order, behind the text, and lifts one of them over it. A change of the
    // text removes them.
    void setHighlightedRanges(std::vector<TextRange> ranges, std::optional<size_t> lifted = {});

    // Ctrl+F or Command+F and findInteraction() search the text. Off by default.
    bool isFindInteractionEnabled() const {
        return find_ != nullptr;
    }

    void setFindInteractionEnabled(bool enabled);

    const std::shared_ptr<FindInteraction> &findInteraction() const {
        return find_;
    }

    std::vector<KeyCommand> keyCommands() const override;

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override;

    void insertText(std::string_view text) override;
    void setMarkedText(std::string_view text, TextRange selection) override;
    void unmarkText() override;
    bool hasMarkedText() const override;
    std::string selectedText() const override;

    bool isSecureTextEntry() const override {
        return false;
    }

    lightmorph::Rect caretRect() const override;

    TextInputTraits textInputTraits() const override {
        return traits_;
    }

    void setTextInputTraits(TextInputTraits traits) {
        traits_ = traits;
    }

    std::shared_ptr<View> inputView() const override {
        return inputView_;
    }

    void setInputView(std::shared_ptr<View> view) {
        inputView_ = std::move(view);
        reloadInputViews();
    }

    std::shared_ptr<View> inputAccessoryView() const override {
        return inputAccessoryView_;
    }

    void setInputAccessoryView(std::shared_ptr<View> view) {
        inputAccessoryView_ = std::move(view);
        reloadInputViews();
    }

    size_t textLength() const override;

    std::string textInRange(TextRange range) const override;

    std::optional<TextRange> markedTextRange() const override;

    lightmorph::Rect firstRectForRange(TextRange range) const override;

    size_t closestOffsetToPoint(lightmorph::Point point) override;

    bool canBecomeFirstResponder() const override;

    bool accessibilityActivate() override {
        return becomeFirstResponder();
    }

    bool handleKeyEvent(const KeyEvent &event) override;
    std::shared_ptr<UndoManager> undoManager() override;
    bool canPerformAction(std::string_view action, const std::shared_ptr<Responder> &sender) const override;
    void performAction(
        std::string_view action, const std::shared_ptr<Responder> &sender, const Event *event
    ) override;

    bool pointInside(lightmorph::Point point) const override;
    void touchesBegan(const Touches &touches, const Event &event) override;
    void touchesMoved(const Touches &touches, const Event &event) override;
    void touchesEnded(const Touches &touches, const Event &event) override;
    void touchesCancelled(const Touches &touches, const Event &event) override;
    void didMoveFromWindow(const std::shared_ptr<View> &from, const std::shared_ptr<View> &to) override;

    std::optional<FocusEffect> focusEffect() const override {
        return std::nullopt;
    }

    protected:
    bool isAccessibilityElementByDefault() const override {
        return true;
    }

    std::string defaultAccessibilityLabel() const override {
        return editable_ ? std::string() : text();
    }

    std::string defaultAccessibilityValue() const override {
        return editable_ ? text() : std::string();
    }

    AccessibilityTraits defaultAccessibilityTraits() const override {
        return editable_ ? AccessibilityTraits::TextEntry : AccessibilityTraits::StaticText;
    }

    void firstResponderStatusDidChange(bool focused) override;
    void layoutSubviews() override;
    void traitCollectionDidChange(const TraitCollection &previous) override;
    void tintColorDidChange() override;

    private:
    friend class detail::TextEditMenu<TextView>;

    std::shared_ptr<TextViewDelegate> textDelegate() const;
    void endEditing();
    void textDidChange(bool byUser);
    void selectionDidChange(bool reveal = true);
    void invalidateTextLayout();
    std::shared_ptr<const StringLayout> measure(double width) const;
    const std::shared_ptr<const StringLayout> &layout() const;
    size_t lineAt(size_t offset) const;
    size_t lineEnd(size_t line) const;
    lightmorph::Rect caretAt(size_t offset, std::optional<size_t> line = {}) const;
    size_t offsetAt(lightmorph::Point point) const;
    // The rects of a selection also fill the lines that it goes on from and to, or tell that it takes their
    // breaks.
    std::vector<lightmorph::Rect> visibleRects(TextRange range, bool selection = false) const;

    // Whether the text of the line goes to the left.
    bool runsLeftward(size_t line) const;

    // The top and the bottom of a line, or of the selection in it.
    std::pair<double, double> extentOf(size_t line, TextRange selection = {}) const;

    lightmorph::Rect selectionEdge(bool start) const;
    void drawRange(TextRange range, bool marked);
    // In one outline.
    void drawSelection(TextRange range);

    void drawHighlights();
    void revealRange(TextRange range);

    std::unique_ptr<detail::TextEditor> editor_;
    TextInputTraits traits_;
    std::shared_ptr<View> inputView_;
    std::shared_ptr<View> inputAccessoryView_;
    std::shared_ptr<detail::TextSelection> selection_;
    std::shared_ptr<detail::TextEditMenu<TextView>> menuDelegate_;
    std::shared_ptr<View> textView_;
    std::shared_ptr<View> caret_;
    std::vector<std::shared_ptr<View>> selectionRects_;
    std::shared_ptr<ShapeView> selectionShape_;
    std::optional<Color> selectionColor_;
    bool hugsText_ = false;
    std::vector<std::shared_ptr<View>> markedRects_;
    std::vector<std::shared_ptr<View>> highlightRects_;
    std::vector<TextRange> highlights_;
    std::optional<size_t> lifted_;
    std::vector<std::shared_ptr<Label>> liftedViews_;
    bool lifts_ = false;
    std::shared_ptr<FindInteraction> find_;
    // The size for which the bar to find was placed.
    lightmorph::Size findSize_;
    std::shared_ptr<Timer> blinkTimer_;
    mutable std::shared_ptr<const StringLayout> layout_;
    mutable double layoutWidth_ = -1;
    std::shared_ptr<const StringLayout> drawn_;
    Font font_;
    Color color_ = Color::label();
    TextAlignment alignment_ = TextAlignment::Natural;
    EdgeInsets inset_{8, 5, 8, 5};
    TextRange lastSelection_;
    std::optional<TextRange> rangeToReveal_;
    std::optional<double> preferredX_;
    std::optional<size_t> visualLine_;
    bool editable_ = true;
    bool selectable_ = true;
    bool editing_ = false;
    bool selecting_ = false;
    bool showsMenu_ = false;
};
} // namespace morphglass
