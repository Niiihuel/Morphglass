//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Text/AttributedString/AttributedString.h"
#include "Morphglass/Text/Font/Font.h"
#include "Morphglass/Text/TextInput/TextInput.h"
#include "Morphglass/Views/Control/Control.h"
#include <memory>
#include <string>

namespace morphglass {
class Button;
class ContextMenuInteraction;
class Label;
class StringLayout;

namespace detail {
class TextEditor;
class TextSelection;
template <class Input> class TextEditMenu;
} // namespace detail

class ShapeView;

enum class TextFieldBorderStyle { None, Line, Bezel, RoundedRect };

// When a text field shows an accessory, such as its clear button.
enum class TextFieldViewMode { Never, WhileEditing, Always };

// A control for one line of text. Touching it makes it the first responder and starts editing: a press
// places the caret and a drag selects, a second click selects a word and a third everything. The system's
// shortcuts, a secondary click's menu and Tab work as in the platform's own fields.
//
// It sends EditingDidBegin, EditingChanged (for the user's changes, not the program's), EditingDidEnd, and
// EditingDidEndOnExit with PrimaryActionTriggered when Return is pressed. Return does not end editing by
// itself: an action that is done with the field calls resignFirstResponder.
class TextField : public Control, public TextInput {
    public:
    TextField();

    ~TextField() override;

    std::string text() const;

    // Ends a composition and puts the caret at the end. Line breaks become spaces.
    void setText(std::string_view text);

    const std::string &placeholder() const;

    void setPlaceholder(std::string placeholder);

    const Font &font() const;

    void setFont(Font font);

    const Color &textColor() const;

    void setTextColor(Color color);

    TextAlignment textAlignment() const {
        return textAlignment_;
    }

    void setTextAlignment(TextAlignment alignment);

    TextFieldBorderStyle borderStyle() const {
        return borderStyle_;
    }

    void setBorderStyle(TextFieldBorderStyle style);

    TextFieldViewMode clearButtonMode() const {
        return clearButtonMode_;
    }

    void setClearButtonMode(TextFieldViewMode mode);

    // A view at the text's leading or trailing side, as wide as it fits. The trailing one gives way to the
    // clear button.
    const std::shared_ptr<View> &leftView() const {
        return leftView_;
    }

    void setLeftView(std::shared_ptr<View> view, TextFieldViewMode mode = TextFieldViewMode::Always);

    const std::shared_ptr<View> &rightView() const {
        return rightView_;
    }

    void setRightView(std::shared_ptr<View> view, TextFieldViewMode mode = TextFieldViewMode::Always);

    // Shows bullets, and never copies or offers the text to input methods.
    void setSecureTextEntry(bool secure);

    bool isEditing() const {
        return editing_;
    }

    TextRange selectedTextRange() const override;

    // Offsets past the end stop at it.
    void setSelectedTextRange(TextRange range) override;

    // The area of the text, within the border and beside the clear button.
    lightmorph::Rect textRect() const;

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override;

    // MARK: TextInput

    void insertText(std::string_view text) override;

    void setMarkedText(std::string_view text, TextRange selection) override;

    void unmarkText() override;

    bool hasMarkedText() const override;

    std::string selectedText() const override;

    bool isSecureTextEntry() const override {
        return secure_;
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

    // MARK: Responder

    bool pointInside(lightmorph::Point point) const override;

    bool canBecomeFirstResponder() const override;

    bool accessibilityActivate() override {
        return becomeFirstResponder();
    }

    bool handleKeyEvent(const KeyEvent &event) override;

    // Of what is typed in it. Setting its text forgets it.
    std::shared_ptr<UndoManager> undoManager() override;

    // "cut", "copy", "paste", "selectAll", "undo" and "redo".
    bool canPerformAction(std::string_view action, const std::shared_ptr<Responder> &sender) const override;

    void performAction(
        std::string_view action, const std::shared_ptr<Responder> &sender, const Event *event
    ) override;

    ControlEvent controlEventsForActionTriggered() const override {
        return ControlEvent::EditingDidEndOnExit;
    }

    std::optional<PointerStyle> pointerInteractionStyleForRegion(
        PointerInteraction &interaction, const std::shared_ptr<PointerRegion> &region
    ) override;

    // The ring of a Mac's field while it is edited. A field without a border has none.
    std::optional<FocusEffect> focusEffect() const override;

    void didMoveFromWindow(
        const std::shared_ptr<View> &fromWindow, const std::shared_ptr<View> &toWindow
    ) override;

    protected:
    std::string defaultAccessibilityLabel() const override {
        return placeholder();
    }

    std::string defaultAccessibilityValue() const override {
        return displayedText();
    }

    AccessibilityTraits accessibilityRole() const override {
        return secure_ ? AccessibilityTraits::SecureTextEntry : AccessibilityTraits::TextEntry;
    }

    // The room from the ends of the field to its side views, its clear button and its text.
    void setContentInsets(double leading, double trailing);

    void setPlaceholderColor(Color color);

    void setClearButtonColor(Color color);

    // Whether the field draws its border style itself.
    virtual bool drawsBorder() const {
        return borderStyle_ != TextFieldBorderStyle::None;
    }

    // Whether what the field has besides its text takes the placeholder's place.
    virtual bool hidesPlaceholder() const {
        return false;
    }

    void firstResponderStatusDidChange(bool isFirstResponder) override;

    bool beginTracking(const std::shared_ptr<Touch> &touch, const Event &event) override;

    bool continueTracking(const std::shared_ptr<Touch> &touch, const Event &event) override;

    void endTracking(const std::shared_ptr<Touch> &touch, const Event &event) override;

    void stateDidChange() override;

    void layoutSubviews() override;

    void traitCollectionDidChange(const TraitCollection &previous) override;

    void tintColorDidChange() override;

    bool providesCustomPointerInteraction() const override {
        return true;
    }

    private:
    friend class detail::TextEditMenu<TextField>;

    // What is on screen: the text, or a bullet for each of its UTF-16 units when it is secret.
    bool shows(TextFieldViewMode mode) const {
        return mode == TextFieldViewMode::Always || (mode == TextFieldViewMode::WhileEditing && editing_);
    }

    bool showsClearButton() const;

    // The side view's width, nothing while it does not show.
    double widthOf(const std::shared_ptr<View> &view, TextFieldViewMode mode) const;

    std::string displayedText() const;

    const std::shared_ptr<const StringLayout> &layout() const;

    // Where an offset lies in the text's own coordinates.
    double positionOf(size_t offset) const;

    // The leading edge of a character, as tall as the line.
    lightmorph::Rect lineAt(size_t offset) const;

    // The offset nearest a point of the field.
    size_t offsetAt(lightmorph::Point point) const;

    // The direction in the text of a move to the left (-1) or right (1) on screen.
    int logicalDirection(int screenDirection) const;

    // Its fill and its line, which are those of the style and the traits.
    void updateBorder();

    void beginEditing();

    void endEditing();

    // The text changed: its layout, labels and, for a change by the user, the actions.
    void textDidChange(bool byUser);

    // Lays out the caret and selection again, and shows the caret at once.
    void selectionDidChange();

    std::unique_ptr<detail::TextEditor> editor_;
    TextInputTraits traits_;
    std::shared_ptr<View> inputView_;
    std::shared_ptr<View> inputAccessoryView_;
    std::shared_ptr<ShapeView> boxView_;
    // Clips what scrolls within textRect.
    std::shared_ptr<View> clipView_;
    std::vector<std::shared_ptr<View>> selectionBands_;
    std::vector<std::shared_ptr<View>> markedBands_;
    std::shared_ptr<Label> label_;
    std::shared_ptr<Label> placeholderLabel_;
    std::shared_ptr<View> caretView_;
    std::shared_ptr<Button> clearButton_;
    std::shared_ptr<detail::TextEditMenu<TextField>> menuDelegate_;
    std::shared_ptr<ContextMenuInteraction> menuInteraction_;
    std::shared_ptr<Timer> blinkTimer_;
    mutable std::shared_ptr<const StringLayout> layout_;
    TextAlignment textAlignment_ = TextAlignment::Natural;
    TextFieldBorderStyle borderStyle_ = TextFieldBorderStyle::None;
    TextFieldViewMode clearButtonMode_ = TextFieldViewMode::Never;
    std::shared_ptr<View> leftView_;
    std::shared_ptr<View> rightView_;
    TextFieldViewMode leftViewMode_ = TextFieldViewMode::Never;
    TextFieldViewMode rightViewMode_ = TextFieldViewMode::Never;
    double leadingInset_ = 0;
    double trailingInset_ = 0;
    // Where the text begins within clipView_, negative once it scrolls.
    double textOrigin_ = 0;
    std::shared_ptr<detail::TextSelection> selection_;
    bool secure_ = false;
    bool editing_ = false;
    // The field's own menu takes the keyboard while it shows, which does not end editing.
    bool showsMenu_ = false;
};
} // namespace morphglass
