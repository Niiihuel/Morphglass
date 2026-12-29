//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Views/TextField/TextField.h"
#include "Morphglass/Text/Localization/Localization.h"
#include "Morphglass/Views/ShapeView/ShapeView.h"
#include "Source/Views/Control/Internal/ArrowStep.h"
#include "Source/Application/Internal/TelevisionMeasures.h"
#include "Source/Events/FocusSystem/Internal/FocusLift.h"
#include "Source/Animation/ViewAnimation/Internal/ViewAnimationState.h"
#include "Source/Text/TextEditing/TextEditor.h"
#include "Source/Text/TextEditing/TextEditMenu.h"
#include "Source/Text/TextEditing/TextSelection.h"
#include "Source/Text/TextEditing/TextSpans.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Events/Timer/Timer.h"
#include "Morphglass/Events/Touch.h"
#include "Morphglass/Interactions/PointerInteraction/PointerStyle.h"
#include "Morphglass/Text/StringLayout/StringLayout.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace morphglass {
namespace {
using Unit = detail::TextEditor::Unit;

constexpr double unlimited = 1000000;
constexpr double roundedRectHeight = 34;
constexpr double roundedRectInset = 7;
constexpr double roundedRectVerticalInset = 6;
constexpr double roundedRectRadius = 5;
constexpr double macVerticalInset = 4;
constexpr double lineInset = 2;
constexpr double televisionInset = 30;

Font defaultFont(const TraitCollection &traits) {
    return detail::isTelevision(traits) ? Font::systemFont(38, FontWeight::Medium) : Font();
}

// A quarter of the height, as in the pictures of Apple's guidelines.
double macRadius(double height) {
    return height / 4;
}

double insetOf(TextFieldBorderStyle style, const TraitCollection &traits) {
    if (detail::isTelevision(traits) && style != TextFieldBorderStyle::None) {
        return televisionInset;
    }
    switch (style) {
        case TextFieldBorderStyle::None:
            return 0;
        case TextFieldBorderStyle::Line:
            return lineInset;
        default:
            return roundedRectInset;
    }
}

// shortcut: an emoji shows a bullet for each of its UTF-16 units, so offsets need no translation; map them
// when secrets with emoji matter.
std::string bullets(size_t count) {
    std::string result;
    while (count-- > 0) {
        result += "\u2022";
    }
    return result;
}

// A line that is wider at the top and the left, as if its light came from there.
Shape bezel() {
    return Shape::custom("bezel", [](lightmorph::Rect rect, const std::vector<double> &) {
        constexpr double wide = 2;
        constexpr double thin = 1;
        const double right = rect.origin.x + rect.size.width;
        const double bottom = rect.origin.y + rect.size.height;
        const auto corners = [](lightmorph::Path &path, std::array<lightmorph::path::Vec2, 4> points) {
            path.moveToPoint(points[0]);
            std::for_each(points.begin() + 1, points.end(), [&](const auto &point) {
                path.addLineToPoint(point);
            });
            path.closeSubpath();
        };
        lightmorph::Path path;
        const double x = rect.origin.x;
        const double y = rect.origin.y;
        corners(path, {{{x, y}, {right, y}, {right, bottom}, {x, bottom}}});
        // The other way around, so that it is a hole.
        corners(
            path,
            {{{x + wide, y + wide},
              {x + wide, bottom - thin},
              {right - thin, bottom - thin},
              {right - thin, y + wide}}}
        );
        return path;
    });
}

// In the dark it is as what is behind it, which can be glass; on the desktop a little darker.
Color boxColor() {
    return Color::dynamic([](const TraitCollection &traits) {
        if (detail::isTelevision(traits)) {
            // Over the white plate of the focus it has none.
            return traits.userInterfaceStyle == UserInterfaceStyle::Dark ? Color::withWhite(0, 0.32f)
                                                                         : Color::withWhite(1, 0.5f);
        }
        return traits.userInterfaceStyle != UserInterfaceStyle::Dark  ? Color::white()
               : traits.userInterfaceIdiom == UserInterfaceIdiom::Mac ? Color::withWhite(0.088f, 0.88f)
                                                                      : Color::clear();
    });
}

Color borderColor() {
    return Color::dynamic([](const TraitCollection &traits) {
        if (traits.userInterfaceIdiom != UserInterfaceIdiom::Mac) {
            return Color::label().withAlphaComponent(0.2f);
        }
        return traits.userInterfaceStyle == UserInterfaceStyle::Dark ? Color::withWhite(1, 0.05f)
                                                                     : Color::withWhite(0, 0.08f);
    });
}

constexpr double caretWidth = 2;
constexpr double clearButtonSide = 28;
// How much further in it is than where its own margins leave it, and how much further the text ends.
constexpr double borderedClearButtonInset = 1.0 + 1.0 / 6;
constexpr double borderedClearButtonGap = 6.0 + 2.0 / 3;
// The text of a bezel is under the middle, away from its wider line.
constexpr double bezelTopInset = 3;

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

} // namespace

TextField::TextField()
    : editor_(std::make_unique<detail::TextEditor>()),
      boxView_(ShapeView::create(Shape::rectangle(), boxColor())), clipView_(std::make_shared<View>()),
      label_(std::make_shared<Label>()), placeholderLabel_(std::make_shared<Label>()),
      caretView_(std::make_shared<View>()), clearButton_(std::make_shared<Button>()) {
    editor_->didUndo = [this] { textDidChange(true); };
    editor_->isBoundary = [this](size_t offset) {
        const auto &lines = layout();
        return !lines || lines->typesetLayout().caretOffsets(0, offset).has_value();
    };
    boxView_->setUserInteractionEnabled(false);
    clipView_->setUserInteractionEnabled(false);
    clipView_->setClipsToBounds(true);
    placeholderLabel_->setTextColor(Color::placeholderText());
    caretView_->layer()->setCornerRadius(caretWidth / 2);
    for (const std::shared_ptr<View> &view :
         {std::static_pointer_cast<View>(placeholderLabel_),
          std::static_pointer_cast<View>(label_),
          caretView_}) {
        clipView_->addSubview(view);
    }
    clearButton_->setTintColor(Color::dynamic([](const TraitCollection &traits) {
        const bool dark = traits.userInterfaceStyle == UserInterfaceStyle::Dark;
        if (traits.accessibilityContrast == AccessibilityContrast::High) {
            return dark ? Color(174 / 255.0f, 174 / 255.0f, 178 / 255.0f, 1)
                        : Color(99 / 255.0f, 99 / 255.0f, 102 / 255.0f, 1);
        }
        return Color::withWhite(dark ? 1 : 0, 0.2f);
    }));
    clearButton_->setImage(Image::systemNamed("xmark.circle.fill"));
    clearButton_->setAccessibilityLabel(Localization::text("Clear Text"));
    clearButton_->setAction([this](const auto &) {
        editor_->setText({});
        textDidChange(true);
    });
    setFont(Font());
    setBorderStyle(TextFieldBorderStyle::None);
    enablePointerInteractionWhenCreated();
}

TextField::~TextField() {
    if (blinkTimer_) {
        blinkTimer_->invalidate();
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

std::optional<FocusEffect> TextField::focusEffect() const {
    const auto size = bounds().size;
    if (detail::isTelevision(traitCollection())) {
        if (const auto row =
                borderStyle_ == TextFieldBorderStyle::None ? detail::rowFocusEffect(*this) : std::nullopt) {
            return row;
        }
        auto effect = detail::capsuleFocusEffect(*this);
        effect.style = FocusStyle::Row;
        if (borderStyle_ == TextFieldBorderStyle::None) {
            // As big as if it had one, around the text.
            const double height = std::max(size.height, detail::television::rowHeight);
            effect.rect = {
                -televisionInset, (size.height - height) / 2, size.width + 2 * televisionInset, height
            };
            effect.cornerRadius = height / 2;
        }
        return effect;
    }
    if (borderStyle_ == TextFieldBorderStyle::None) {
        return std::nullopt;
    }
    return FocusEffect{
        {0, 0, size.width, size.height},
        borderStyle_ == TextFieldBorderStyle::Line ? 0 : macRadius(size.height)
    };
}

void TextField::setBorderStyle(TextFieldBorderStyle style) {
    borderStyle_ = style;
    updateBorder();
    setNeedsLayout();
}

void TextField::updateBorder() {
    const auto traits = traitCollection();
    const bool mac = traits.userInterfaceIdiom == UserInterfaceIdiom::Mac;
    // On the desktop a bezel is the rounded border.
    if (borderStyle_ == TextFieldBorderStyle::Bezel && !mac && !detail::isTelevision(traits)) {
        boxView_->setShape(bezel());
        boxView_->setFill(Color(0.5f, 0.5f, 0.5f, 1));
        boxView_->setStroke(std::nullopt);
        return;
    }
    if (detail::isTelevision(traits)) {
        // The only one that a television has.
        boxView_->setShape(Shape::capsule());
        boxView_->setFill(boxColor());
        boxView_->setStroke(std::nullopt);
        return;
    }
    const bool line = borderStyle_ == TextFieldBorderStyle::Line;
    if (line) {
        boxView_->setShape(Shape::rectangle());
    }
    boxView_->setFill(line ? std::nullopt : std::optional<ShapeView::Paint>(boxColor()));
    boxView_->setStroke(
        !line ? borderColor()
        : mac ? Color::label().withAlphaComponent(0.25f)
              : Color::label()
    );
    boxView_->setStrokeStyle(
        {.lineWidth = line || mac ? 1 : 1 / std::max(1.0, traits.displayScale), .isInside = true}
    );
}

void TextField::setClearButtonMode(TextFieldViewMode mode) {
    clearButtonMode_ = mode;
    setNeedsLayout();
}

void TextField::setLeftView(std::shared_ptr<View> view, TextFieldViewMode mode) {
    if (leftView_ && leftView_ != view) {
        leftView_->removeFromSuperview();
    }
    leftView_ = std::move(view);
    leftViewMode_ = mode;
    invalidateIntrinsicContentSize();
    setNeedsLayout();
}

void TextField::setRightView(std::shared_ptr<View> view, TextFieldViewMode mode) {
    if (rightView_ && rightView_ != view) {
        rightView_->removeFromSuperview();
    }
    rightView_ = std::move(view);
    rightViewMode_ = mode;
    invalidateIntrinsicContentSize();
    setNeedsLayout();
}

void TextField::setContentInsets(double leading, double trailing) {
    leadingInset_ = leading;
    trailingInset_ = trailing;
    setNeedsLayout();
}

void TextField::setPlaceholderColor(Color color) {
    placeholderLabel_->setTextColor(std::move(color));
}

void TextField::setClearButtonColor(Color color) {
    clearButton_->setTintColor(std::move(color));
}

bool TextField::showsClearButton() const {
    return !editor_->text().empty() && shows(clearButtonMode_);
}

double TextField::widthOf(const std::shared_ptr<View> &view, TextFieldViewMode mode) const {
    if (!view || !shows(mode)) {
        return 0;
    }
    const double scale = std::max(1.0, static_cast<double>(traitCollection().displayScale));
    return std::ceil(view->sizeThatFits({}).width * scale - 0.01) / scale;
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
    const size_t length = editor_->text().size();
    const size_t start = std::min(range.location, length);
    editor_->select(start, start + std::min(range.length, length - start));
    selectionDidChange();
}

lightmorph::Rect TextField::textRect() const {
    // It is laid out during animations of its size, so it goes by where they end.
    const auto size = detail::ViewAnimationState::finalBounds(*this).size;
    const double inset = insetOf(borderStyle_, traitCollection());
    const double left = widthOf(leftView_, leftViewMode_);
    const double right = widthOf(rightView_, rightViewMode_);
    const double leading = leadingInset_ + (left > 0 ? left : inset);
    const bool mac = traitCollection().userInterfaceIdiom == UserInterfaceIdiom::Mac;
    const double clear = clearButtonSide + (drawsBorder() && !mac ? borderedClearButtonGap : 0);
    const double trailing = trailingInset_ + (showsClearButton() ? clear : right > 0 ? right : inset);
    const bool mirrored =
        effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    const double top =
        borderStyle_ == TextFieldBorderStyle::Bezel && !mac && !detail::isTelevision(traitCollection())
            ? std::min(bezelTopInset, size.height)
            : 0;
    return {
        mirrored ? trailing : leading, top, std::max(0.0, size.width - leading - trailing), size.height - top
    };
}

lightmorph::Size TextField::sizeThatFits(lightmorph::Size) const {
    const auto measured = editor_->text().empty() ? placeholderLabel_->sizeThatFits({unlimited, unlimited})
                                                  : label_->sizeThatFits({unlimited, unlimited});
    const double line = std::ceil(font().lineHeight());
    const double left = widthOf(leftView_, leftViewMode_);
    const double right = widthOf(rightView_, rightViewMode_);
    if (borderStyle_ == TextFieldBorderStyle::None) {
        return {
            measured.width + caretWidth + left + right + leadingInset_ + trailingInset_,
            detail::isTelevision(traitCollection()) ? std::max(detail::television::rowHeight, line) : line
        };
    }
    if (detail::isTelevision(traitCollection())) {
        return {
            measured.width + caretWidth + std::max(left, televisionInset) + std::max(right, televisionInset),
            std::max(detail::television::rowHeight, line)
        };
    }
    const double trailing = clearButtonMode_ != TextFieldViewMode::Never ? clearButtonSide : roundedRectInset;
    return {
        measured.width + caretWidth + std::max(left, roundedRectInset) + std::max(right, trailing),
        traitCollection().userInterfaceIdiom == UserInterfaceIdiom::Mac
            ? line + 2 * macVerticalInset
            : std::max(roundedRectHeight, line + 2 * roundedRectVerticalInset)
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
    return secure_ ? std::string() : editor_->textInRange(editor_->selection());
}

lightmorph::Rect TextField::lineAt(size_t offset) const {
    const auto area = textRect();
    const double height = font().lineHeight();
    return {
        area.origin.x + textOrigin_ + positionOf(offset),
        area.origin.y + (area.size.height - height) / 2,
        caretWidth,
        height
    };
}

lightmorph::Rect TextField::caretRect() const {
    auto rect = lineAt(editor_->head());
    rect.origin = convertPointToView(rect.origin, window()).value_or(rect.origin);
    return rect;
}

size_t TextField::textLength() const {
    return editor_->text().size();
}

std::string TextField::textInRange(TextRange range) const {
    const size_t length = editor_->text().size();
    return secure_ ? bullets(std::min(range.length, length - std::min(range.location, length)))
                   : editor_->textInRange(range);
}

std::optional<TextRange> TextField::markedTextRange() const {
    return editor_->markedRange();
}

lightmorph::Rect TextField::firstRectForRange(TextRange range) const {
    const size_t length = editor_->text().size();
    auto rect = lineAt(std::min(range.location, length));
    const double end = lineAt(std::min(range.end(), length)).origin.x;
    rect.size.width = std::abs(end - rect.origin.x);
    rect.origin.x = std::min(end, rect.origin.x);
    rect.origin = convertPointToView(rect.origin, window()).value_or(rect.origin);
    return rect;
}

size_t TextField::closestOffsetToPoint(lightmorph::Point point) {
    const auto window = this->window();
    return offsetAt(window ? window->convertPointToView(point, shared_from_this()).value_or(point) : point);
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
    if (selection_) {
        selection_->dismiss();
    }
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

bool TextField::handleKeyEvent(const KeyEvent &event) {
    // A remote goes over it, and up and down leave it while it writes as well. The window tells who moves the
    // focus: the field may have the shapes of a phone.
    const auto window = this->window();
    const bool leaves =
        window && detail::isTelevision(window->traitCollection()) &&
        (!isFirstResponder() || ((event.key == Key::Up || event.key == Key::Down) && !hasMarkedText()));
    if (!event.pressed || leaves) {
        return View::handleKeyEvent(event);
    }
    if (selection_) {
        selection_->dismiss();
    }
    // An input method is composing: these keys are its own.
    if (editor_->markedRange() && event.key != Key::Unknown && event.key != Key::Tab) {
        return true;
    }
    if (detail::handleEditingShortcut(*this, event)) {
        return true;
    }
    const bool extends = (event.modifiers & Shift) != 0;
    // The words of a secret are secret too.
    const Unit word = secure_ ? Unit::Everything : Unit::Word;
    const Unit unit = (event.modifiers & detail::lineModifiers)   ? Unit::Everything
                      : (event.modifiers & detail::wordModifiers) ? word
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
            return View::handleKeyEvent(event);
    }
}

bool TextField::canPerformAction(std::string_view action, const std::shared_ptr<Responder> &sender) const {
    if (action == "cut" || action == "copy") {
        return !secure_ && editor_->selection().length > 0;
    }
    if (action == "paste") {
        return isEnabled() && Pasteboard::general().hasString();
    }
    if (action == "selectAll") {
        return editor_->selection().length < editor_->text().size();
    }
    if (action == "undo") {
        return isEnabled() && editor_->undoManager()->canUndo();
    }
    if (action == "redo") {
        return isEnabled() && editor_->undoManager()->canRedo();
    }
    return Control::canPerformAction(action, sender);
}

std::shared_ptr<UndoManager> TextField::undoManager() {
    return editor_->undoManager();
}

void TextField::performAction(
    std::string_view action, const std::shared_ptr<Responder> &sender, const Event *event
) {
    if (!detail::performEditingAction(*this, action, sender)) {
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

bool TextField::pointInside(lightmorph::Point point) const {
    return Control::pointInside(point) || (selection_ && selection_->containsHandle(point));
}

bool TextField::beginTracking(const std::shared_ptr<Touch> &touch, const Event &event) {
    return selection_ && selection_->begin(touch, event);
}

bool TextField::continueTracking(const std::shared_ptr<Touch> &touch, const Event &) {
    selection_->move(touch);
    return true;
}

void TextField::endTracking(const std::shared_ptr<Touch> &touch, const Event &event) {
    selection_->end();
    Control::endTracking(touch, event);
}

// MARK: Layout

std::string TextField::displayedText() const {
    if (!secure_) {
        return text();
    }
    return bullets(editor_->text().size());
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

size_t TextField::offsetAt(lightmorph::Point point) const {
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
    if (selection_) {
        selection_->dismiss();
    }
    layout_.reset();
    label_->setText(displayedText());
    selectionDidChange();
    if (byUser) {
        sendActionsForEvents(ControlEvent::EditingChanged, nullptr);
    }
}

void TextField::selectionDidChange() {
    setNeedsLayout();
    detail::resetCaretBlink(
        blinkTimer_, caretView_, editing_ && !editor_->selection().length ? window() : nullptr
    );
}

void TextField::layoutSubviews() {
    Control::layoutSubviews();
    if (!menuInteraction_) {
        // They need shared ownership, which a constructor does not have.
        addSubview(boxView_);
        addSubview(clipView_);
        addSubview(clearButton_);
        menuDelegate_ = std::make_shared<detail::TextEditMenu<TextField>>(
            std::static_pointer_cast<TextField>(shared_from_this())
        );
        menuInteraction_ = std::make_shared<detail::SecondaryClickMenuInteraction>(menuDelegate_);
        addInteraction(menuInteraction_);
        addInteraction(std::make_shared<DropInteraction>(menuDelegate_));
        selection_ = std::make_shared<detail::TextSelection>(
            *editor_,
            [this](size_t offset) { return lineAt(offset); },
            [this](bool start) {
                const auto range = editor_->selection();
                auto edge = lineAt(start ? range.location : range.end());
                const auto outset = detail::lineOutsetOf(*this);
                edge.origin.y -= outset.above;
                edge.size.height += outset.above + outset.below;
                return edge;
            },
            [this](lightmorph::Point point) { return offsetAt(point); },
            [this] { selectionDidChange(); }
        );
        selection_->install(shared_from_this());
    }
    const auto size = detail::ViewAnimationState::finalBounds(*this).size;
    const auto area = textRect();
    const double scale = std::max(1.0, traitCollection().displayScale);
    boxView_->setHidden(!drawsBorder());
    boxView_->setFrame({0, 0, size.width, size.height});
    const bool mac = traitCollection().userInterfaceIdiom == UserInterfaceIdiom::Mac;
    const bool tv = detail::isTelevision(traitCollection());
    if (!tv && (borderStyle_ == TextFieldBorderStyle::RoundedRect ||
                (borderStyle_ == TextFieldBorderStyle::Bezel && mac))) {
        boxView_->setShape(Shape::roundedRectangle(mac ? macRadius(size.height) : roundedRectRadius));
    }

    const bool empty = editor_->text().empty();
    const bool mirrored =
        effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    clearButton_->setHidden(!showsClearButton());
    const auto placeSide = [&](const std::shared_ptr<View> &view, TextFieldViewMode mode, bool leading) {
        if (!view) {
            return;
        }
        if (view->superview().get() != this) {
            addSubview(view);
        }
        const double width = widthOf(view, mode);
        const double inset = leading ? leadingInset_ : trailingInset_;
        view->setHidden(width <= 0 || (!leading && showsClearButton()));
        const double height = std::min(size.height, view->sizeThatFits({}).height);
        view->setFrame(
            {leading != mirrored ? inset : size.width - inset - width,
             (size.height - height) / 2,
             width,
             height}
        );
    };
    placeSide(leftView_, leftViewMode_, true);
    placeSide(rightView_, rightViewMode_, false);
    const double clearInset = trailingInset_ + (drawsBorder() && !mac ? borderedClearButtonInset : 0);
    clearButton_->setFrame(
        {mirrored ? clearInset : size.width - clearInset - clearButtonSide,
         (size.height - clearButtonSide) / 2,
         clearButtonSide,
         clearButtonSide}
    );
    clipView_->setFrame(area);
    placeholderLabel_->setHidden(!empty || hidesPlaceholder());
    // As wide as its text, which would stretch while a field with another width is animated.
    const double wanted = std::ceil(placeholderLabel_->sizeThatFits({unlimited, unlimited}).width);
    const double shown =
        wanted <= area.size.width || area.size.width < clearButtonSide ? wanted : area.size.width;
    const bool right =
        textAlignment_ == TextAlignment::Right || (textAlignment_ == TextAlignment::Natural && mirrored);
    placeholderLabel_->setFrame(
        {textAlignment_ == TextAlignment::Center ? (area.size.width - shown) / 2
         : right                                 ? area.size.width - shown
                                                 : 0,
         0,
         shown,
         area.size.height}
    );

    const auto &lines = layout();
    const double width =
        std::max({lines ? lines->size().width : 0.0, positionOf(0), positionOf(editor_->text().size())});
    const double room = std::max(0.0, area.size.width - caretWidth);
    const double caret = positionOf(editor_->head());
    const bool fits = width <= room;
    if (fits) {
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

    auto line = lineAt(editor_->head());
    line.origin.x -= area.origin.x;
    const auto outset = detail::lineOutsetOf(*this);
    const double top = std::round((line.origin.y - outset.above) * scale) / scale;
    const double height = std::ceil((line.size.height + outset.above + outset.below) * scale) / scale;
    const auto rects = [&](TextRange range, double y, double height) {
        std::vector<lightmorph::Rect> result;
        if (range.length > 0 && lines) {
            for (const auto &[left, right] :
                 detail::spansOfRange(lines->typesetLayout(), 0, range, editor_->text())) {
                result.push_back({textOrigin_ + left, y, right - left, height});
            }
        }
        return result;
    };
    const auto selection = editor_->selection();
    detail::showBands(
        *clipView_,
        selectionBands_,
        rects(editing_ ? selection : TextRange{}, top, height),
        detail::textColorsOf(*this).selection
    );
    detail::showBands(
        *clipView_,
        markedBands_,
        rects(editor_->markedRange().value_or(TextRange{}), top + height - outset.below - 1, 1),
        tintColor()
    );
    caretView_->setHidden(!editing_ || selection.length > 0);
    caretView_->setBackgroundColor(detail::textColorsOf(*this).caret);
    // Whole at the ends of the text too.
    auto caretFrame = detail::caretFrame(*this, line);
    caretFrame.origin.x = std::clamp(caretFrame.origin.x, 0.0, room);
    caretView_->setFrame(caretFrame);
    selection_->layout();
}

void TextField::traitCollectionDidChange(const TraitCollection &previous) {
    Control::traitCollectionDidChange(previous);
    const auto fitting = defaultFont(traitCollection());
    auto other = traitCollection();
    other.userInterfaceIdiom =
        detail::isTelevision(other) ? UserInterfaceIdiom::Phone : UserInterfaceIdiom::TV;
    if (font() != fitting && font() == defaultFont(other)) {
        setFont(fitting);
        invalidateIntrinsicContentSize();
    }
    updateBorder();
    layout_.reset();
    setNeedsLayout();
}

void TextField::tintColorDidChange() {
    Control::tintColorDidChange();
    setNeedsLayout();
}
} // namespace morphglass
