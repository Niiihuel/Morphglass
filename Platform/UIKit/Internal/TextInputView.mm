//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#import "Platform/UIKit/Internal/TextInputView.h"
#import <os/log.h>
#include "Platform/Apple/Text/TextInputBridge.h"
#include <functional>
#include <utility>

using morphglass::Key;
using morphglass::TextInput;
using morphglass::TextInputTraits;
using morphglass::TextRange;
using morphglass::detail::rangeFrom;
using morphglass::detail::TextInputState;
using morphglass::detail::utf8From;

#if TARGET_OS_TV
// Morphglass draws the field that has the focus.
@interface MorphglassHiddenField : UITextField
@end

@implementation MorphglassHiddenField

- (BOOL)canBecomeFocused {
    return NO;
}

@end
#else
@interface MorphglassTextPosition : UITextPosition
@property(nonatomic, readonly) NSUInteger offset;
@end

@implementation MorphglassTextPosition

+ (instancetype)positionAt:(NSUInteger)offset {
    MorphglassTextPosition *position = [self new];
    position->_offset = offset;
    return position;
}

- (BOOL)isEqual:(id)other {
    return [other isKindOfClass:MorphglassTextPosition.class] &&
           static_cast<MorphglassTextPosition *>(other).offset == _offset;
}

- (NSUInteger)hash {
    return _offset;
}

@end

@interface MorphglassTextRange : UITextRange
@property(nonatomic, readonly) NSRange range;
@end

@implementation MorphglassTextRange

+ (instancetype)rangeWith:(NSRange)range {
    MorphglassTextRange *result = [self new];
    result->_range = range;
    return result;
}

- (UITextPosition *)start {
    return [MorphglassTextPosition positionAt:_range.location];
}

- (UITextPosition *)end {
    return [MorphglassTextPosition positionAt:NSMaxRange(_range)];
}

- (BOOL)isEmpty {
    return _range.length == 0;
}

- (BOOL)isEqual:(id)other {
    return [other isKindOfClass:MorphglassTextRange.class] &&
           NSEqualRanges(static_cast<MorphglassTextRange *>(other).range, _range);
}

- (NSUInteger)hash {
    return _range.location ^ (_range.length << 16);
}

@end

namespace {
NSUInteger offsetOf(UITextPosition *position) {
    return static_cast<MorphglassTextPosition *>(position).offset;
}

TextRange rangeOf(UITextRange *range) {
    return rangeFrom(static_cast<MorphglassTextRange *>(range).range);
}

CGRect rectFrom(lightmorph::Rect rect) {
    return {{rect.origin.x, rect.origin.y}, {rect.size.width, rect.size.height}};
}
} // namespace
#endif

@implementation MorphglassTextInputView {
    std::shared_ptr<morphglass::WindowScene> _scene;
    dispatch_block_t _changed;
    // The one that the keyboard is open for, and what the keyboard knows of it.
    std::weak_ptr<TextInput> _input;
    TextInputTraits _traits;
    BOOL _secure;
#if TARGET_OS_TV
    UITextField *_field;
    NSString *_text;
    BOOL _returned;
#else
    BOOL _wantsKeyboard;
    UIView *_emptyKeyboard;
    TextInputState _state;
    // The focus left first.
    BOOL _closing;
    UITextInputStringTokenizer *_tokenizer;
    __weak id<UITextInputDelegate> _inputDelegate;
    // Where the caret and the finger were as the space bar began to move it.
    CGPoint _cursorOffset;
#endif
}

- (instancetype)initWithScene:(std::shared_ptr<morphglass::WindowScene>)scene
                      changed:(dispatch_block_t)changed {
    if ((self = [super initWithFrame:CGRectZero])) {
        _scene = std::move(scene);
        _changed = changed;
#if TARGET_OS_TV
        _field = [[MorphglassHiddenField alloc] initWithFrame:CGRectZero];
        _field.delegate = self;
        _field.alpha = 0;
        [self addSubview:_field];
#else
        _tokenizer = [[UITextInputStringTokenizer alloc] initWithTextInput:self];
        _emptyKeyboard = [[UIView alloc] initWithFrame:CGRectZero];
#endif
        self.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
        self.userInteractionEnabled = NO;
        self.accessibilityElementsHidden = YES;
    }
    return self;
}

#if TARGET_OS_TV
// The keyboard fills the screen with a text of its own, and gives it back once it is done.
- (void)update {
    const auto input = _scene->textInput();
    if (input == _input.lock()) {
        return;
    }
    _input = input;
    if (!input) {
        [_field resignFirstResponder];
        return;
    }
    _traits = input->textInputTraits();
    _secure = input->isSecureTextEntry();
    _text = _secure ? @"" : @(input->textInRange({0, input->textLength()}).c_str());
    _returned = NO;
    _field.text = _text;
    _field.keyboardType = self.keyboardType;
    _field.returnKeyType = self.returnKeyType;
    _field.autocapitalizationType = self.autocapitalizationType;
    _field.autocorrectionType = self.autocorrectionType;
    _field.secureTextEntry = _secure;
    _field.textContentType = self.textContentType;
    [_field becomeFirstResponder];
}

- (BOOL)textFieldShouldReturn:(UITextField *)field {
    _returned = YES;
    [field resignFirstResponder];
    return YES;
}

- (void)textFieldDidEndEditing:(UITextField *)field {
    const auto input = _input.lock();
    if (!input || input != _scene->textInput()) {
        return;
    }
    if (![field.text isEqualToString:_text]) {
        [self _type:[&](TextInput &text) {
            morphglass::detail::replaceText(text, {0, text.textLength()}, utf8From(field.text));
        }];
    }
    if (_returned) {
        [self _press:Key::Return];
    }
    if (const auto responder = std::dynamic_pointer_cast<morphglass::Responder>(input)) {
        responder->resignFirstResponder();
    }
    _changed();
}
#else
- (void)update {
    const auto input = _scene->textInput();
    if (!input) {
        _input.reset();
        if (self.isFirstResponder) {
            _closing = YES;
            [self resignFirstResponder];
            _closing = NO;
            // A hardware keyboard goes on with the host.
            [self.nextResponder becomeFirstResponder];
        }
        return;
    }
    const auto traits = input->textInputTraits();
    const BOOL secure = input->isSecureTextEntry();
    const TextInputState state(*input);
    const bool isAnother = _input.lock() != input;
    const BOOL wantsKeyboard = _scene->wantsSystemKeyboard();
    const bool isOther =
        isAnother || traits != _traits || secure != _secure || wantsKeyboard != _wantsKeyboard;
    const bool textChanged = isAnother || state.length != _state.length || state.before != _state.before;
    const bool selectionChanged = state.selection != _state.selection;
    _input = input;
    _traits = traits;
    _secure = secure;
    _wantsKeyboard = wantsKeyboard;
    _state = state;
    if (!self.isFirstResponder) {
        [self becomeFirstResponder];
        return;
    }
    // It may ask while it is told, so it is told once everything is in its place.
    if (textChanged) {
        [_inputDelegate textWillChange:self];
        [_inputDelegate textDidChange:self];
    }
    if (textChanged || selectionChanged) {
        [_inputDelegate selectionWillChange:self];
        [_inputDelegate selectionDidChange:self];
    }
    if (isOther) {
        [self reloadInputViews];
    }
}

// MARK: The responder

- (BOOL)canBecomeFirstResponder {
    return _scene && _scene->textInput() != nullptr;
}

// The application's own keyboard is drawn with the page. An empty view in place of the system's hides it.
- (UIView *)inputView {
    return _wantsKeyboard ? nil : _emptyKeyboard;
}

- (BOOL)resignFirstResponder {
    const BOOL resigned = [super resignFirstResponder];
    if (resigned && !_closing) {
        // The keyboard's own key closed it, or another view of the app took its place.
        if (const auto responder = std::dynamic_pointer_cast<morphglass::Responder>(_input.lock())) {
            responder->resignFirstResponder();
            _changed();
        }
    }
    return resigned;
}
#endif

- (void)_type:(const std::function<void(TextInput &)> &)action {
    const auto input = _scene->textInput();
    if (!input) {
        return;
    }
    try {
        action(*input);
    } catch (const std::exception &error) {
        os_log_error(OS_LOG_DEFAULT, "Morphglass text input failed: %{public}s", error.what());
    }
    _changed();
}

// The keyboard's keys that are keys to Morphglass too: a field sends its actions for Return, and Delete
// takes the tokens of a search.
- (void)_press:(Key)key {
    [self _type:[&](TextInput &) {
        _scene->dispatchKey({key, true, false, 0, ""});
        _scene->dispatchKey({key, false, false, 0, ""});
    }];
}

#if !TARGET_OS_TV
// MARK: UIKeyInput

- (BOOL)hasText {
    const auto input = _scene->textInput();
    return input && input->textLength() > 0;
}

- (void)insertText:(NSString *)text {
    if ([text isEqualToString:@"\n"]) {
        [self unmarkText];
        [self _press:Key::Return];
        return;
    }
    [self _type:[&](TextInput &input) {
        const auto replaced = input.markedTextRange().value_or(input.selectedTextRange());
        const size_t length = input.textLength() - replaced.length + text.length;
        input.insertText(utf8From(text));
        const TextInputState state(input);
        // An app that rewrites what is typed, such as a telephone number, leaves the keyboard to be told.
        if (state.length == length && state.selection == TextRange{replaced.location + text.length, 0}) {
            _state = state;
        }
    }];
}

- (void)deleteBackward {
    [self _press:Key::Delete];
    if (const auto input = _scene->textInput()) {
        _state = TextInputState(*input);
    }
}

// MARK: UITextInput

- (id<UITextInputDelegate>)inputDelegate {
    return _inputDelegate;
}

- (void)setInputDelegate:(id<UITextInputDelegate>)delegate {
    _inputDelegate = delegate;
}

- (id<UITextInputTokenizer>)tokenizer {
    return _tokenizer;
}

- (UIView *)textInputView {
    return self;
}

- (NSString *)textInRange:(UITextRange *)range {
    const auto input = _scene->textInput();
    return input ? @(input->textInRange(rangeOf(range)).c_str()) : nil;
}

- (void)replaceRange:(UITextRange *)range withText:(NSString *)text {
    [self _type:[&](TextInput &input) {
        morphglass::detail::replaceText(input, rangeOf(range), utf8From(text));
        _state = TextInputState(input);
    }];
}

- (UITextRange *)selectedTextRange {
    const auto input = _scene->textInput();
    return input ? [MorphglassTextRange rangeWith:rangeFrom(input->selectedTextRange())] : nil;
}

- (void)setSelectedTextRange:(UITextRange *)range {
    if (!range) {
        return;
    }
    [self _type:[&](TextInput &input) {
        input.setSelectedTextRange(rangeOf(range));
        _state = TextInputState(input);
    }];
}

- (UITextRange *)markedTextRange {
    const auto input = _scene->textInput();
    const auto range = input ? input->markedTextRange() : std::nullopt;
    return range ? [MorphglassTextRange rangeWith:rangeFrom(*range)] : nil;
}

- (NSDictionary<NSAttributedStringKey, id> *)markedTextStyle {
    return nil;
}

- (void)setMarkedTextStyle:(NSDictionary<NSAttributedStringKey, id> *)style {
}

- (void)setMarkedText:(NSString *)text selectedRange:(NSRange)selection {
    [self _type:[&](TextInput &input) {
        input.setMarkedText(utf8From(text), rangeFrom(selection));
        _state = TextInputState(input);
    }];
}

- (void)unmarkText {
    [self _type:[&](TextInput &input) {
        input.unmarkText();
        _state = TextInputState(input);
    }];
}

- (UITextPosition *)beginningOfDocument {
    return [MorphglassTextPosition positionAt:0];
}

- (UITextPosition *)endOfDocument {
    const auto input = _scene->textInput();
    return [MorphglassTextPosition positionAt:input ? input->textLength() : 0];
}

- (UITextRange *)textRangeFromPosition:(UITextPosition *)from toPosition:(UITextPosition *)to {
    const NSUInteger start = std::min(offsetOf(from), offsetOf(to));
    return [MorphglassTextRange rangeWith:NSMakeRange(start, std::max(offsetOf(from), offsetOf(to)) - start)];
}

- (UITextPosition *)positionFromPosition:(UITextPosition *)position offset:(NSInteger)offset {
    const NSInteger result = static_cast<NSInteger>(offsetOf(position)) + offset;
    if (result < 0 || result > static_cast<NSInteger>(offsetOf(self.endOfDocument))) {
        return nil;
    }
    return [MorphglassTextPosition positionAt:result];
}

- (UITextPosition *)positionFromPosition:(UITextPosition *)position
                             inDirection:(UITextLayoutDirection)direction
                                  offset:(NSInteger)offset {
    if (direction == UITextLayoutDirectionLeft || direction == UITextLayoutDirectionRight) {
        return [self positionFromPosition:position
                                   offset:direction == UITextLayoutDirectionLeft ? -offset : offset];
    }
    const auto input = _scene->textInput();
    if (!input) {
        return nil;
    }
    const auto caret = input->firstRectForRange({offsetOf(position), 0});
    const double lines = (direction == UITextLayoutDirectionUp ? -offset : offset) + 0.5;
    return [MorphglassTextPosition
        positionAt:input->closestOffsetToPoint({caret.origin.x, caret.origin.y + lines * caret.size.height})];
}

- (NSComparisonResult)comparePosition:(UITextPosition *)position toPosition:(UITextPosition *)other {
    return offsetOf(position) < offsetOf(other)   ? NSOrderedAscending
           : offsetOf(position) > offsetOf(other) ? NSOrderedDescending
                                                  : NSOrderedSame;
}

- (NSInteger)offsetFromPosition:(UITextPosition *)from toPosition:(UITextPosition *)to {
    return static_cast<NSInteger>(offsetOf(to)) - static_cast<NSInteger>(offsetOf(from));
}

- (UITextPosition *)positionWithinRange:(UITextRange *)range
                    farthestInDirection:(UITextLayoutDirection)direction {
    return direction == UITextLayoutDirectionLeft || direction == UITextLayoutDirectionUp ? range.start
                                                                                          : range.end;
}

- (UITextRange *)characterRangeByExtendingPosition:(UITextPosition *)position
                                       inDirection:(UITextLayoutDirection)direction {
    UITextPosition *other = [self positionFromPosition:position inDirection:direction offset:1];
    return other ? [self textRangeFromPosition:position toPosition:other] : nil;
}

- (NSWritingDirection)baseWritingDirectionForPosition:(UITextPosition *)position
                                          inDirection:(UITextStorageDirection)direction {
    return NSWritingDirectionNatural;
}

- (void)setBaseWritingDirection:(NSWritingDirection)direction forRange:(UITextRange *)range {
}

- (CGRect)firstRectForRange:(UITextRange *)range {
    const auto input = _scene->textInput();
    return input ? rectFrom(input->firstRectForRange(rangeOf(range))) : CGRectNull;
}

- (CGRect)caretRectForPosition:(UITextPosition *)position {
    const auto input = _scene->textInput();
    return input ? rectFrom(input->firstRectForRange({offsetOf(position), 0})) : CGRectNull;
}

// Morphglass draws the selection.
- (NSArray<UITextSelectionRect *> *)selectionRectsForRange:(UITextRange *)range {
    return @[];
}

- (UITextPosition *)closestPositionToPoint:(CGPoint)point {
    const auto input = _scene->textInput();
    return [MorphglassTextPosition positionAt:input ? input->closestOffsetToPoint({point.x, point.y}) : 0];
}

- (UITextPosition *)closestPositionToPoint:(CGPoint)point withinRange:(UITextRange *)range {
    const NSUInteger offset = offsetOf([self closestPositionToPoint:point]);
    return [MorphglassTextPosition positionAt:std::clamp(offset, offsetOf(range.start), offsetOf(range.end))];
}

- (UITextRange *)characterRangeAtPoint:(CGPoint)point {
    return [self characterRangeByExtendingPosition:[self closestPositionToPoint:point]
                                       inDirection:UITextLayoutDirectionRight];
}

// MARK: The space bar as a trackpad

- (void)beginFloatingCursorAtPoint:(CGPoint)point {
    const CGRect caret = [self caretRectForPosition:self.selectedTextRange.end];
    _cursorOffset = CGPointMake(CGRectGetMinX(caret) - point.x, CGRectGetMidY(caret) - point.y);
}

- (void)updateFloatingCursorAtPoint:(CGPoint)point {
    UITextPosition *position =
        [self closestPositionToPoint:CGPointMake(point.x + _cursorOffset.x, point.y + _cursorOffset.y)];
    self.selectedTextRange = [self textRangeFromPosition:position toPosition:position];
}

- (void)endFloatingCursor {
}
#endif

// MARK: UITextInputTraits

- (UIKeyboardType)keyboardType {
    switch (_traits.keyboardType) {
        case morphglass::KeyboardType::Default:
            return UIKeyboardTypeDefault;
        case morphglass::KeyboardType::ASCII:
            return UIKeyboardTypeASCIICapable;
        case morphglass::KeyboardType::NumbersAndPunctuation:
            return UIKeyboardTypeNumbersAndPunctuation;
        case morphglass::KeyboardType::URL:
            return UIKeyboardTypeURL;
        case morphglass::KeyboardType::NumberPad:
            return UIKeyboardTypeNumberPad;
        case morphglass::KeyboardType::PhonePad:
            return UIKeyboardTypePhonePad;
        case morphglass::KeyboardType::EmailAddress:
            return UIKeyboardTypeEmailAddress;
        case morphglass::KeyboardType::DecimalPad:
            return UIKeyboardTypeDecimalPad;
        case morphglass::KeyboardType::WebSearch:
            return UIKeyboardTypeWebSearch;
    }
}

- (UIReturnKeyType)returnKeyType {
    switch (_traits.returnKeyType) {
        case morphglass::ReturnKeyType::Default:
            return UIReturnKeyDefault;
        case morphglass::ReturnKeyType::Go:
            return UIReturnKeyGo;
        case morphglass::ReturnKeyType::Join:
            return UIReturnKeyJoin;
        case morphglass::ReturnKeyType::Next:
            return UIReturnKeyNext;
        case morphglass::ReturnKeyType::Route:
            return UIReturnKeyRoute;
        case morphglass::ReturnKeyType::Search:
            return UIReturnKeySearch;
        case morphglass::ReturnKeyType::Send:
            return UIReturnKeySend;
        case morphglass::ReturnKeyType::Done:
            return UIReturnKeyDone;
        case morphglass::ReturnKeyType::Continue:
            return UIReturnKeyContinue;
    }
}

- (UITextAutocapitalizationType)autocapitalizationType {
    switch (_traits.autocapitalization) {
        case morphglass::AutocapitalizationType::None:
            return UITextAutocapitalizationTypeNone;
        case morphglass::AutocapitalizationType::Words:
            return UITextAutocapitalizationTypeWords;
        case morphglass::AutocapitalizationType::Sentences:
            return UITextAutocapitalizationTypeSentences;
        case morphglass::AutocapitalizationType::AllCharacters:
            return UITextAutocapitalizationTypeAllCharacters;
    }
}

- (UITextAutocorrectionType)autocorrectionType {
    return _traits.autocorrects ? UITextAutocorrectionTypeDefault : UITextAutocorrectionTypeNo;
}

- (BOOL)isSecureTextEntry {
    return _secure;
}

- (UITextContentType)textContentType {
    using enum morphglass::TextContentType;
    switch (_traits.textContentType) {
        case Unspecified:
            return nil;
        case Name:
            return UITextContentTypeName;
        case NamePrefix:
            return UITextContentTypeNamePrefix;
        case GivenName:
            return UITextContentTypeGivenName;
        case MiddleName:
            return UITextContentTypeMiddleName;
        case FamilyName:
            return UITextContentTypeFamilyName;
        case NameSuffix:
            return UITextContentTypeNameSuffix;
        case Nickname:
            return UITextContentTypeNickname;
        case JobTitle:
            return UITextContentTypeJobTitle;
        case OrganizationName:
            return UITextContentTypeOrganizationName;
        case FullStreetAddress:
            return UITextContentTypeFullStreetAddress;
        case StreetAddressLine1:
            return UITextContentTypeStreetAddressLine1;
        case StreetAddressLine2:
            return UITextContentTypeStreetAddressLine2;
        case AddressCity:
            return UITextContentTypeAddressCity;
        case AddressState:
            return UITextContentTypeAddressState;
        case CountryName:
            return UITextContentTypeCountryName;
        case PostalCode:
            return UITextContentTypePostalCode;
        case TelephoneNumber:
            return UITextContentTypeTelephoneNumber;
        case EmailAddress:
            return UITextContentTypeEmailAddress;
        case URL:
            return UITextContentTypeURL;
        case CreditCardNumber:
            return UITextContentTypeCreditCardNumber;
        case Username:
            return UITextContentTypeUsername;
        case Password:
            return UITextContentTypePassword;
        case NewPassword:
            return UITextContentTypeNewPassword;
        case OneTimeCode:
            return UITextContentTypeOneTimeCode;
    }
    return nil;
}

#if !TARGET_OS_TV
// Morphglass has no gray text for them after the caret.
- (UITextInlinePredictionType)inlinePredictionType API_AVAILABLE(ios(17.0)) {
    return UITextInlinePredictionTypeNo;
}

// MARK: The standard actions, of a hardware keyboard and of the bar over the screen's

- (BOOL)canPerformAction:(SEL)action withSender:(id)sender {
    static const std::pair<SEL, const char *> actions[] = {
        {@selector(cut:), "cut"},
        {@selector(copy:), "copy"},
        {@selector(paste:), "paste"},
        {@selector(selectAll:), "selectAll"}
    };
    for (const auto &[selector, name] : actions) {
        if (action == selector) {
            return morphglass::detail::responderFor(*_scene, name) != nullptr;
        }
    }
    return [super canPerformAction:action withSender:sender];
}

- (void)cut:(id)sender {
    [self _edit:"cut"];
}

- (void)copy:(id)sender {
    [self _edit:"copy"];
}

- (void)paste:(id)sender {
    [self _edit:"paste"];
}

- (void)selectAll:(id)sender {
    [self _edit:"selectAll"];
}

// The keyboard is told of what it changes with the next update.
- (void)_edit:(const char *)action {
    [self _type:[&](TextInput &) { morphglass::detail::performEditingAction(*_scene, action); }];
}
#endif

@end
