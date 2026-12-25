//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "UiUi/Views/TextField/TextField.h"
#include "Source/Text/TextEditing/TextEditor.h"
#include "UiUi/Application/Pasteboard.h"
#include "UiUi/Application/Window.h"
#include "UiUi/Events/EventDispatcher.h"
#include "UiUi/Events/Timer/Timer.h"
#include "UiUi/Events/Touch.h"
#include "UiUi/Interactions/PointerInteraction/PointerStyle.h"
#include "UiUi/Menus/Action/Action.h"
#include "UiUi/Menus/ContextMenuInteraction/ContextMenuInteraction.h"
#include "UiUi/Menus/Menu/Menu.h"
#include "UiUi/Text/StringLayout/StringLayout.h"
#include "UiUi/Views/Button/Button.h"
#include "UiUi/Views/Label/Label.h"
#include "UiUi/Views/ScrollView/ScrollView.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace uiui {
namespace {
using Unit = detail::TextEditor::Unit;

constexpr double unlimited = 1000000;
constexpr double roundedRectHeight = 34;
constexpr double roundedRectRadius = 5;
constexpr double roundedRectInset = 7;
constexpr double roundedRectVerticalInset = 6;
constexpr double caretWidth = 2;
constexpr double blinkInterval = 0.5;
constexpr float selectionAlpha = 0.2f;
constexpr double clearButtonSide = 28;

#if defined(__APPLE__)
constexpr uint32_t shortcutModifiers = Command;
constexpr uint32_t wordModifiers = Option;
constexpr uint32_t lineModifiers = Command;
#elif defined(__EMSCRIPTEN__)
// The page may be on either kind of keyboard.
constexpr uint32_t shortcutModifiers = Command | ControlModifier;
constexpr uint32_t wordModifiers = Option | ControlModifier;
constexpr uint32_t lineModifiers = Command;
#else
constexpr uint32_t shortcutModifiers = ControlModifier;
constexpr uint32_t wordModifiers = ControlModifier;
constexpr uint32_t lineModifiers = 0;
#endif

std::u16string singleLine(std::string_view text) {
    auto result = detail::utf16FromUTF8(text);
    size_t length = 0;
    char16_t previous = 0;
    for (const char16_t unit : std::u16string(result)) {
        if (std::exchange(previous, unit) == '\r' && unit == '\n') {
            continue;
        }
        const bool breaksLine =
            unit == '\n' || unit == '\r' || unit == 0x85 || unit == 0x2028 || unit == 0x2029;
        if (breaksLine || unit == '\t') {
            result[length++] = ' ';
        } else if (unit >= 0x20 && unit != 0x7F) {
            result[length++] = unit;
        }
    }
    result.resize(length);
    return result;
}

// The menu of a secondary click. A long press keeps its place in selecting with a held button.
class SecondaryClickMenuInteraction final : public ContextMenuInteraction {
    public:
    using ContextMenuInteraction::ContextMenuInteraction;

    protected:
    std::vector<detail::contextMenu::ClickInteractionDriverKind> interactionDrivers() const override {
        return {detail::contextMenu::ClickInteractionDriverKind::SecondaryClick};
    }
};
} // namespace

class TextField::MenuDelegate final : public ContextMenuInteractionDelegate {
    public:
    explicit MenuDelegate(TextField &field) : field_(&field) {}

    void detach() {
        field_ = nullptr;
    }

    std::shared_ptr<ContextMenuConfiguration>
    configurationForMenuAtLocation(ContextMenuInteraction &, ipr::Point location) override {
        if (!field_ || !field_->isEnabled()) {
            return nullptr;
        }
        const auto field = std::static_pointer_cast<TextField>(field_->shared_from_this());
        if (!field->isFirstResponder() && !field->becomeFirstResponder()) {
            return nullptr;
        }
        // A click outside the selection moves the caret there first.
        const size_t offset = field->offsetAt(location);
        const auto selection = field->selectedTextRange();
        if (selection.length == 0 || offset < selection.location || offset > selection.end()) {
            field->setSelectedTextRange({offset, 0});
        }
        return ContextMenuConfiguration::create({}, [weak = std::weak_ptr<TextField>(field)](const auto &) {
            const auto field = weak.lock();
            if (!field) {
                return std::shared_ptr<Menu>();
            }
            const auto item = [&](std::string title, std::string_view symbol, std::string action) {
                auto element = uiui::Action::create(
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

    void willDisplayMenu(ContextMenuInteraction &, const ContextMenuConfiguration &) override {
        if (field_) {
            field_->showsMenu_ = true;
        }
    }

    void willEnd(ContextMenuInteraction &, const ContextMenuConfiguration &) override {
        if (!field_ || !field_->showsMenu_) {
            return;
        }
        const auto field = std::static_pointer_cast<TextField>(field_->shared_from_this());
        const bool returned = field->isFirstResponder() || field->becomeFirstResponder();
        field->showsMenu_ = false;
        if (!returned) {
            field->endEditing();
        }
    }

    private:
    TextField *field_;
};

TextField::TextField()
    : editor_(std::make_unique<detail::TextEditor>()), borderView_(std::make_shared<View>()),
      backgroundView_(std::make_shared<View>()), clipView_(std::make_shared<View>()),
      selectionView_(std::make_shared<View>()), label_(std::make_shared<Label>()),
      placeholderLabel_(std::make_shared<Label>()), markedLineView_(std::make_shared<View>()),
      caretView_(std::make_shared<View>()), clearButton_(std::make_shared<Button>()) {
    editor_->isBoundary = [this](size_t offset) {
        const auto &lines = layout();
        return !lines || lines->typesetLayout().caretOffsets(0, offset).has_value();
    };
    for (const auto &view : {borderView_, backgroundView_, clipView_}) {
        view->setUserInteractionEnabled(false);
    }
    borderView_->layer()->setCornerRadius(roundedRectRadius);
    borderView_->setBackgroundColor(Color::separator());
    backgroundView_->setBackgroundColor(Color::systemBackground());
    clipView_->setClipsToBounds(true);
    placeholderLabel_->setTextColor(Color::placeholderText());
    caretView_->layer()->setCornerRadius(caretWidth / 2);
    for (const std::shared_ptr<View> &view :
         {selectionView_,
          std::static_pointer_cast<View>(placeholderLabel_),
          std::static_pointer_cast<View>(label_),
          markedLineView_,
          caretView_}) {
        clipView_->addSubview(view);
    }
    clearButton_->setTintColor(Color::tertiaryLabel());
    clearButton_->setImage(Image::systemNamed("xmark.circle.fill"));
    clearButton_->setAction([this](const auto &) {
        editor_->setText({});
        textDidChange(true);
    });
    setFont(Font());
    setBorderStyle(TextFieldBorderStyle::None);
    tintColorDidChange();
    enablePointerInteractionWhenCreated();
}

TextField::~TextField() {
    if (blinkTimer_) {
        blinkTimer_->invalidate();
    }
    if (menuDelegate_) {
        menuDelegate_->detach();
    }
}

std::string TextField::text() const {
    return detail::utf8FromUTF16(editor_->text());
}

void TextField::setText(std::string_view text) {
    auto units = singleLine(text);
    if (units == editor_->text() && !editor_->markedRange()) {
        return;
    }
    editor_->setText(std::move(units));
    textDidChange(false);
}

const std::string &TextField::placeholder() const {
    return placeholderLabel_->text();
}

void TextField::setPlaceholder(std::string placeholder) {
    placeholderLabel_->setText(std::move(placeholder));
}

const Font &TextField::font() const {
    return label_->font();
}

void TextField::setFont(Font font) {
    placeholderLabel_->setFont(font);
    label_->setFont(std::move(font));
    layout_.reset();
    setNeedsLayout();
}

const Color &TextField::textColor() const {
    return label_->textColor();
}

void TextField::setTextColor(Color color) {
    label_->setTextColor(std::move(color));
}

void TextField::setTextAlignment(TextAlignment alignment) {
    textAlignment_ = alignment;
    placeholderLabel_->setTextAlignment(alignment);
    setNeedsLayout();
}

void TextField::setBorderStyle(TextFieldBorderStyle style) {
    borderStyle_ = style;
    borderView_->setHidden(style == TextFieldBorderStyle::None);
    backgroundView_->setHidden(style == TextFieldBorderStyle::None);
    setNeedsLayout();
}

void TextField::setClearButtonMode(TextFieldViewMode mode) {
    clearButtonMode_ = mode;
    setNeedsLayout();
}

void TextField::setSecureTextEntry(bool secure) {
    if (secure != secure_) {
        secure_ = secure;
        textDidChange(false);
    }
}

TextRange TextField::selectedTextRange() const {
    return editor_->selection();
}

void TextField::setSelectedTextRange(TextRange range) {
    editor_->select(range.location, range.end());
    selectionDidChange();
}

ipr::Rect TextField::textRect() const {
    const auto size = bounds().size;
    const double inset = borderStyle_ == TextFieldBorderStyle::RoundedRect ? roundedRectInset : 0;
    const bool showsClearButton =
        !editor_->text().empty() && (clearButtonMode_ == TextFieldViewMode::Always ||
                                     (clearButtonMode_ == TextFieldViewMode::WhileEditing && editing_));
    const double trailing = showsClearButton ? clearButtonSide : inset;
    const bool mirrored =
        effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    return {mirrored ? trailing : inset, 0, std::max(0.0, size.width - inset - trailing), size.height};
}

ipr::Size TextField::sizeThatFits(ipr::Size) const {
    const auto measured = editor_->text().empty() ? placeholderLabel_->sizeThatFits({unlimited, unlimited})
                                                  : label_->sizeThatFits({unlimited, unlimited});
    const double line = std::ceil(font().lineHeight());
    if (borderStyle_ == TextFieldBorderStyle::None) {
        return {measured.width + caretWidth, line};
    }
    const double trailing = clearButtonMode_ == TextFieldViewMode::Never ? roundedRectInset : clearButtonSide;
    return {
        measured.width + caretWidth + roundedRectInset + trailing,
        std::max(roundedRectHeight, line + 2 * roundedRectVerticalInset)
    };
}

// MARK: Text input

void TextField::insertText(std::string_view text) {
    const auto units = singleLine(text);
    if (units.empty() && !editor_->markedRange() && editor_->selection().length == 0) {
        return;
    }
    editor_->insert(units);
    textDidChange(true);
}

void TextField::setMarkedText(std::string_view text, TextRange selection) {
    const auto units = singleLine(text);
    if (units.empty() && !editor_->markedRange()) {
        return;
    }
    editor_->setMarkedText(units, selection);
    textDidChange(true);
}

void TextField::unmarkText() {
    if (editor_->markedRange()) {
        editor_->unmark();
        selectionDidChange();
    }
}

bool TextField::hasMarkedText() const {
    return editor_->markedRange().has_value();
}

std::string TextField::selectedText() const {
    const auto selection = editor_->selection();
    return secure_ ? std::string()
                   : detail::utf8FromUTF16(
                         std::u16string_view(editor_->text()).substr(selection.location, selection.length)
                     );
}

ipr::Rect TextField::caretRect() const {
    const auto area = textRect();
    const double height = std::ceil(font().lineHeight());
    const ipr::Point corner{
        area.origin.x + textOrigin_ + positionOf(editor_->head()), (area.size.height - height) / 2
    };
    const auto origin = convertPointToView(corner, window()).value_or(corner);
    return {origin.x, origin.y, caretWidth, height};
}

// MARK: Responder

bool TextField::canBecomeFirstResponder() const {
    return shouldTrack();
}

void TextField::firstResponderStatusDidChange(bool isFirstResponder) {
    if (showsMenu_) {
        return;
    }
    isFirstResponder ? beginEditing() : endEditing();
}

void TextField::beginEditing() {
    if (editing_) {
        return;
    }
    editing_ = true;
    label_->setLineBreakMode(LineBreakMode::Clipping);
    // The field comes into view, as when Tab reaches one that is scrolled away.
    for (auto ancestor = superview(); ancestor; ancestor = ancestor->superview()) {
        if (const auto scrollView = std::dynamic_pointer_cast<ScrollView>(ancestor)) {
            const auto size = bounds().size;
            if (const auto origin = convertPointToView({0, 0}, scrollView)) {
                scrollView->scrollRectToVisible({origin->x, origin->y, size.width, size.height}, true);
            }
            break;
        }
    }
    selectionDidChange();
    sendActionsForEvents(ControlEvent::EditingDidBegin, nullptr);
}

void TextField::endEditing() {
    if (!editing_) {
        return;
    }
    editing_ = false;
    editor_->unmark();
    label_->setLineBreakMode(LineBreakMode::TruncatingTail);
    selectionDidChange();
    sendActionsForEvents(ControlEvent::EditingDidEnd, nullptr);
}

void TextField::didMoveFromWindow(
    const std::shared_ptr<View> &fromWindow, const std::shared_ptr<View> &toWindow
) {
    Control::didMoveFromWindow(fromWindow, toWindow);
    if (!toWindow) {
        showsMenu_ = false;
        endEditing();
    }
}

void TextField::stateDidChange() {
    Control::stateDidChange();
    if (!isEnabled() && isFirstResponder()) {
        resignFirstResponder();
    }
}

bool TextField::handleShortcut(std::string_view characters) {
    static constexpr std::pair<std::string_view, std::string_view> shortcuts[] = {
        {"a", "selectAll"}, {"c", "copy"}, {"v", "paste"}, {"x", "cut"}
    };
    for (const auto &[character, action] : shortcuts) {
        if (characters == character) {
            if (canPerformAction(action, nullptr)) {
                performAction(action, nullptr, nullptr);
            }
            return true;
        }
    }
    return false;
}

bool TextField::handleKeyEvent(const KeyEvent &event) {
    if (!event.pressed) {
        return Control::handleKeyEvent(event);
    }
    // An input method is composing: these keys are its own.
    if (editor_->markedRange() && event.key != Key::Unknown && event.key != Key::Tab) {
        return true;
    }
    // Option (AltGr) types characters.
    if ((event.modifiers & shortcutModifiers) && !(event.modifiers & Option)) {
        std::string characters = event.characters;
        std::transform(characters.begin(), characters.end(), characters.begin(), [](char character) {
            return character >= 'A' && character <= 'Z' ? static_cast<char>(character + 32) : character;
        });
        if (handleShortcut(characters)) {
            return true;
        }
    }
    const bool extends = (event.modifiers & Shift) != 0;
    // The words of a secret are secret too.
    const Unit word = secure_ ? Unit::Everything : Unit::Word;
    const Unit unit = (event.modifiers & lineModifiers)   ? Unit::Everything
                      : (event.modifiers & wordModifiers) ? word
                                                          : Unit::Character;
    const auto moveTo = [&](size_t offset) {
        editor_->select(extends ? editor_->anchor() : offset, offset);
        selectionDidChange();
        return true;
    };
    switch (event.key) {
        case Key::Left:
        case Key::Right: {
            const int direction = logicalDirection(event.key == Key::Left ? -1 : 1);
            const auto selection = editor_->selection();
            if (selection.length > 0 && !extends && unit == Unit::Character) {
                return moveTo(direction < 0 ? selection.location : selection.end());
            }
            return moveTo(editor_->offset(editor_->head(), direction, unit));
        }
        case Key::Up:
        case Key::Home:
            return moveTo(0);
        case Key::Down:
        case Key::End:
            return moveTo(editor_->text().size());
        case Key::Delete:
        case Key::ForwardDelete:
            if (editor_->erase(event.key == Key::Delete ? -1 : 1, unit)) {
                textDidChange(true);
            }
            return true;
        case Key::Return:
            sendActionsForEvents(ControlEvent::EditingDidEndOnExit, nullptr);
            return true;
        default:
            return Control::handleKeyEvent(event);
    }
}

bool TextField::canPerformAction(std::string_view action, const std::shared_ptr<Responder> &sender) const {
    if (action == "cut" || action == "copy") {
        return !secure_ && editor_->selection().length > 0;
    }
    if (action == "paste") {
        return isEnabled();
    }
    if (action == "selectAll") {
        return editor_->selection().length < editor_->text().size();
    }
    return Control::canPerformAction(action, sender);
}

void TextField::performAction(
    std::string_view action, const std::shared_ptr<Responder> &sender, const Event *event
) {
    if (action == "cut" || action == "copy") {
        if (!canPerformAction(action, sender)) {
            return;
        }
        Pasteboard::general().setString(selectedText());
        if (action == "cut") {
            insertText({});
        }
    } else if (action == "paste") {
        const std::weak_ptr<TextField> weak = std::static_pointer_cast<TextField>(shared_from_this());
        Pasteboard::general().loadString([weak](const std::string &text) {
            if (const auto field = weak.lock(); field && field->isEnabled() && !text.empty()) {
                field->insertText(text);
            }
        });
    } else if (action == "selectAll") {
        editor_->select(0, editor_->text().size());
        selectionDidChange();
    } else {
        Control::performAction(action, sender, event);
    }
}

std::optional<PointerStyle>
TextField::pointerInteractionStyleForRegion(PointerInteraction &, const std::shared_ptr<PointerRegion> &) {
    return PointerStyle::styleWithShape(
        PointerShape::beamWithPreferredLength(font().lineHeight(), Axis::Vertical), Axis::Vertical
    );
}

// MARK: Touches

bool TextField::beginTracking(const std::shared_ptr<Touch> &touch, const Event &event) {
    const auto location = touch->locationInView(shared_from_this());
    if (!location || (!isFirstResponder() && !becomeFirstResponder())) {
        return false;
    }
    const size_t offset = offsetAt(*location);
    dragsWords_ = touch->tapCount() == 2 && !secure_;
    if ((event.modifierFlags() & KeyModifierFlags::Shift) != KeyModifierFlags::None &&
        touch->tapCount() < 2) {
        dragOrigin_ = {editor_->anchor(), 0};
        editor_->select(editor_->anchor(), offset);
    } else {
        dragOrigin_ = touch->tapCount() >= 3 || (touch->tapCount() == 2 && secure_)
                          ? TextRange{0, editor_->text().size()}
                      : dragsWords_ ? editor_->wordAt(offset)
                                    : TextRange{offset, 0};
        editor_->select(dragOrigin_.location, dragOrigin_.end());
    }
    selectionDidChange();
    return true;
}

bool TextField::continueTracking(const std::shared_ptr<Touch> &touch, const Event &) {
    if (const auto location = touch->locationInView(shared_from_this())) {
        const size_t offset = offsetAt(*location);
        const auto reached = dragsWords_ ? editor_->wordAt(offset) : TextRange{offset, 0};
        // The drag extends what its press selected, to either side.
        if (reached.location < dragOrigin_.location) {
            editor_->select(dragOrigin_.end(), reached.location);
        } else {
            editor_->select(dragOrigin_.location, std::max(dragOrigin_.end(), reached.end()));
        }
        selectionDidChange();
    }
    return true;
}

// MARK: Layout

std::string TextField::displayedText() const {
    if (!secure_) {
        return text();
    }
    // shortcut: an emoji shows a bullet for each of its UTF-16 units, so offsets need no translation; map
    // them when secrets with emoji matter.
    std::string bullets;
    for (size_t index = 0; index < editor_->text().size(); ++index) {
        bullets += "\u2022";
    }
    return bullets;
}

const std::shared_ptr<const StringLayout> &TextField::layout() const {
    if (!layout_) {
        TextAttributes attributes;
        attributes.font = font();
        ParagraphStyle paragraph;
        paragraph.alignment = TextAlignment::Left;
        paragraph.lineBreakMode = LineBreakMode::Clipping;
        attributes.paragraphStyle = paragraph;
        typeset::LayoutConstraints constraints;
        constraints.size = {unlimited, unlimited};
        constraints.maximumNumberOfLines = 1;
        layout_ = StringLayout::create(
            AttributedString(displayedText()), traitCollection(), constraints, attributes
        );
    }
    return layout_;
}

double TextField::positionOf(size_t offset) const {
    const auto &lines = layout();
    const auto caret = lines ? lines->typesetLayout().caretOffsets(0, offset) : std::nullopt;
    return caret ? caret->primary : 0;
}

size_t TextField::offsetAt(ipr::Point point) const {
    const auto &lines = layout();
    const auto hit = lines ? lines->typesetLayout().hitTest(
                                 {point.x - textRect().origin.x - textOrigin_, font().lineHeight() / 2}
                             )
                           : std::nullopt;
    return hit ? hit->utf16Offset : 0;
}

int TextField::logicalDirection(int screenDirection) const {
    // In right-to-left text the next character lies to the left.
    const size_t head = editor_->head();
    const double here = positionOf(head);
    const double before = positionOf(editor_->offset(head, -1, Unit::Character));
    const double after = positionOf(editor_->offset(head, 1, Unit::Character));
    return (after < here || before > here) ? -screenDirection : screenDirection;
}

void TextField::textDidChange(bool byUser) {
    layout_.reset();
    label_->setText(displayedText());
    selectionDidChange();
    if (byUser) {
        sendActionsForEvents(ControlEvent::EditingChanged, nullptr);
    }
}

void TextField::selectionDidChange() {
    setNeedsLayout();
    if (blinkTimer_) {
        blinkTimer_->invalidate();
        blinkTimer_.reset();
    }
    caretView_->setAlpha(1);
    const auto owner = editing_ ? window() : nullptr;
    if (!owner) {
        return;
    }
    blinkTimer_ = Timer::create(blinkInterval, true, [weak = std::weak_ptr<View>(caretView_)](Timer &) {
        if (const auto caret = weak.lock()) {
            caret->setAlpha(caret->alpha() > 0 ? 0 : 1);
        }
    });
    owner->eventDispatcher()->addTimer(blinkTimer_);
}

void TextField::layoutSubviews() {
    Control::layoutSubviews();
    if (!menuInteraction_) {
        // They need shared ownership, which a constructor does not have.
        addSubview(borderView_);
        addSubview(backgroundView_);
        addSubview(clipView_);
        addSubview(clearButton_);
        menuDelegate_ = std::make_shared<MenuDelegate>(*this);
        menuInteraction_ = std::make_shared<SecondaryClickMenuInteraction>(menuDelegate_);
        addInteraction(menuInteraction_);
    }
    const auto size = bounds().size;
    const auto area = textRect();
    const double scale = std::max(1.0, traitCollection().displayScale);
    const double line = 1 / scale;
    borderView_->setFrame({0, 0, size.width, size.height});
    backgroundView_->setFrame(
        {line, line, std::max(0.0, size.width - 2 * line), std::max(0.0, size.height - 2 * line)}
    );
    backgroundView_->layer()->setCornerRadius(roundedRectRadius - line);

    const bool empty = editor_->text().empty();
    const bool mirrored =
        effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    clearButton_->setHidden(
        empty || clearButtonMode_ == TextFieldViewMode::Never ||
        (clearButtonMode_ == TextFieldViewMode::WhileEditing && !editing_)
    );
    clearButton_->setFrame(
        {mirrored ? 0 : size.width - clearButtonSide,
         (size.height - clearButtonSide) / 2,
         clearButtonSide,
         clearButtonSide}
    );
    clipView_->setFrame(area);
    placeholderLabel_->setHidden(!empty);
    placeholderLabel_->setFrame({0, 0, area.size.width, area.size.height});

    const auto &lines = layout();
    const double width =
        std::max({lines ? lines->size().width : 0.0, positionOf(0), positionOf(editor_->text().size())});
    const double room = std::max(0.0, area.size.width - caretWidth);
    const double caret = positionOf(editor_->head());
    const bool fits = width <= room;
    if (fits) {
        const bool right =
            textAlignment_ == TextAlignment::Right || (textAlignment_ == TextAlignment::Natural && mirrored);
        textOrigin_ = right ? room - width : textAlignment_ == TextAlignment::Center ? (room - width) / 2 : 0;
    } else if (!editing_) {
        textOrigin_ = 0;
    } else {
        // The caret stays in view, and the text leaves no gap at its end.
        textOrigin_ = std::clamp(textOrigin_, room - width, 0.0);
        textOrigin_ = std::clamp(textOrigin_, -caret, room - caret);
    }
    textOrigin_ = std::round(textOrigin_ * scale) / scale;
    label_->setFrame(
        {textOrigin_, 0, fits || editing_ ? std::ceil(width) + 1 : area.size.width, area.size.height}
    );

    const double height = std::ceil(font().lineHeight());
    const double top = std::round((area.size.height - height) / 2 * scale) / scale;
    // shortcut: one span between both ends, which is wider or narrower than a selection that mixes writing
    // directions; ask Typeset for the spans of a range when TextView needs them.
    const auto span = [&](TextRange range) {
        const double first = positionOf(range.location);
        const double last = positionOf(range.end());
        return std::pair{textOrigin_ + std::min(first, last), std::abs(last - first)};
    };
    const auto selection = editor_->selection();
    selectionView_->setHidden(!editing_ || selection.length == 0);
    const auto [selectionStart, selectionWidth] = span(selection);
    selectionView_->setFrame({selectionStart, top, selectionWidth, height});
    markedLineView_->setHidden(!editor_->markedRange());
    if (editor_->markedRange()) {
        const auto [start, length] = span(*editor_->markedRange());
        markedLineView_->setFrame({start, top + height - 1, length, 1});
    }
    caretView_->setHidden(!editing_ || selection.length > 0);
    caretView_->setFrame({std::round((textOrigin_ + caret) * scale) / scale, top, caretWidth, height});
}

void TextField::traitCollectionDidChange(const TraitCollection &previous) {
    Control::traitCollectionDidChange(previous);
    layout_.reset();
    setNeedsLayout();
}

void TextField::tintColorDidChange() {
    Control::tintColorDidChange();
    caretView_->setBackgroundColor(tintColor());
    markedLineView_->setBackgroundColor(tintColor());
    selectionView_->setBackgroundColor(tintColor().withAlphaComponent(selectionAlpha));
}
} // namespace uiui
