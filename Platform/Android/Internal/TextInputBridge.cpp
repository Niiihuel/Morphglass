//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Platform/Android/Internal/TextInputBridge.h"
#include "Platform/Android/Internal/AndroidGraphicsBridge.h"
#include "Platform/Internal/TextInputActions.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Views/View/View.h"
#include <algorithm>
#include <iterator>
#include <utility>
#include <vector>

namespace morphglass::detail {
namespace {
TextRange rangeFrom(jint start, jint end) {
    const auto [first, last] = std::minmax({std::max(start, 0), std::max(end, 0)});
    return {static_cast<size_t>(first), static_cast<size_t>(last - first)};
}

// Makes text that is there the composition, as a keyboard does to correct a word. The caret stays.
void mark(TextInput &input, TextRange range) {
    const auto text = input.textInRange(range);
    // What a secret gives is not its text.
    if (text.empty() || input.isSecureTextEntry()) {
        return;
    }
    const size_t caret = std::clamp(input.selectedTextRange().end(), range.location, range.end());
    input.setSelectedTextRange(range);
    input.setMarkedText(text, {caret - range.location, 0});
}

// The names of Android and of its androidx.autofill for what a field is; empty for what they have no name
// for.
const char *autofillHint(TextContentType type) {
    using enum TextContentType;
    switch (type) {
        case Name:
            return "personName";
        case NamePrefix:
            return "personNamePrefix";
        case GivenName:
            return "personGivenName";
        case MiddleName:
            return "personMiddleName";
        case FamilyName:
            return "personFamilyName";
        case NameSuffix:
            return "personNameSuffix";
        case FullStreetAddress:
            return "postalAddress";
        case StreetAddressLine1:
            return "streetAddress";
        case StreetAddressLine2:
            return "extendedAddress";
        case AddressCity:
            return "addressLocality";
        case AddressState:
            return "addressRegion";
        case CountryName:
            return "addressCountry";
        case PostalCode:
            return "postalCode";
        case TelephoneNumber:
            return "phoneNumber";
        case EmailAddress:
            return "emailAddress";
        case CreditCardNumber:
            return "creditCardNumber";
        case Username:
            return "username";
        case Password:
            return "password";
        case NewPassword:
            return "newPassword";
        case OneTimeCode:
            return "smsOTPCode";
        case Unspecified:
        case Nickname:
        case JobTitle:
        case OrganizationName:
        case URL:
            break;
    }
    return "";
}
} // namespace

TextInputBridge::TextInputBridge(
    JNIEnv *env, jobject hostView, const WindowScene &scene, Edit edit, KeyboardMoved keyboardMoved
)
    : view_(env->NewGlobalRef(hostView)), scene_(scene), edit_(std::move(edit)),
      keyboardMoved_(std::move(keyboardMoved)) {
    const auto type = env->GetObjectClass(hostView);
    using Env = JNIEnv *;
    const JNINativeMethod methods[] = {
        // The ranges, and then the traits.
        {"textState", "(J)[I", reinterpret_cast<void *>(+[](Env env, jclass, jlong handle) -> jintArray {
             const auto input = reinterpret_cast<TextInputBridge *>(handle)->scene_.textInput();
             if (!input) {
                 return nullptr;
             }
             const auto ranges = rangesOf(*input);
             const auto traits = input->textInputTraits();
             const jint state[] = {
                 ranges[0],
                 ranges[1],
                 ranges[2],
                 ranges[3],
                 static_cast<jint>(traits.keyboardType),
                 static_cast<jint>(traits.returnKeyType),
                 static_cast<jint>(traits.autocapitalization),
                 traits.autocorrects,
             };
             const auto result = env->NewIntArray(static_cast<jsize>(std::size(state)));
             env->SetIntArrayRegion(result, 0, static_cast<jsize>(std::size(state)), state);
             return result;
         })},
        {"textIn",
         "(JII)Ljava/lang/String;",
         reinterpret_cast<void *>(+[](Env env, jclass, jlong handle, jint start, jint end) {
             const auto input = reinterpret_cast<TextInputBridge *>(handle)->scene_.textInput();
             return android::javaString(
                 env, input ? input->textInRange(rangeFrom(start, end)) : std::string()
             );
         })},
        {"deleteText",
         "(JII)V",
         reinterpret_cast<void *>(+[](Env, jclass, jlong handle, jint start, jint end) {
             reinterpret_cast<TextInputBridge *>(handle)->edit_([&](TextInput &input) {
                 replaceText(input, rangeFrom(start, end), "");
             });
         })},
        {"selectText",
         "(JII)V",
         reinterpret_cast<void *>(+[](Env, jclass, jlong handle, jint start, jint end) {
             reinterpret_cast<TextInputBridge *>(handle)->edit_([&](TextInput &input) {
                 input.setSelectedTextRange(rangeFrom(start, end));
             });
         })},
        {"markText", "(JII)V", reinterpret_cast<void *>(+[](Env, jclass, jlong handle, jint start, jint end) {
             reinterpret_cast<TextInputBridge *>(handle)->edit_([&](TextInput &input) {
                 mark(input, rangeFrom(start, end));
             });
         })},
        {"performAction",
         "(JLjava/lang/String;)Z",
         reinterpret_cast<void *>(+[](Env env, jclass, jlong handle, jstring action) -> jboolean {
             auto &bridge = *reinterpret_cast<TextInputBridge *>(handle);
             bool performed = false;
             bridge.edit_([&](TextInput &) {
                 performed = performEditingAction(bridge.scene_, android::stringFrom(env, action));
             });
             return performed;
         })},
        // The number of each, its frame in points, and whether it is secret.
        {"fillableFields",
         "(J)[F",
         reinterpret_cast<void *>(+[](Env env, jclass, jlong handle) -> jfloatArray {
             auto &bridge = *reinterpret_cast<TextInputBridge *>(handle);
             std::vector<jfloat> fields;
             for (const auto &[number, field] : bridge.fillableFields()) {
                 const auto view = field.lock();
                 const auto window = view ? view->window() : nullptr;
                 const auto bounds = view ? view->bounds() : lightmorph::Rect{};
                 const auto origin = window ? view->convertPointToView(bounds.origin, window) : std::nullopt;
                 if (!origin) {
                     continue;
                 }
                 const bool secret = dynamic_cast<const TextInput &>(*view).isSecureTextEntry();
                 for (const double value :
                      {double(number),
                       origin->x,
                       origin->y,
                       bounds.size.width,
                       bounds.size.height,
                       double(secret)}) {
                     fields.push_back(static_cast<jfloat>(value));
                 }
             }
             const auto result = env->NewFloatArray(static_cast<jsize>(fields.size()));
             env->SetFloatArrayRegion(result, 0, static_cast<jsize>(fields.size()), fields.data());
             return result;
         })},
        // The number of the one with the focus, or -1.
        {"focusedField", "(J)I", reinterpret_cast<void *>(+[](Env, jclass, jlong handle) -> jint {
             auto &bridge = *reinterpret_cast<TextInputBridge *>(handle);
             const auto focused = std::dynamic_pointer_cast<View>(bridge.scene_.textInput());
             for (const auto &[number, field] : bridge.fillableFields()) {
                 if (focused && field.lock() == focused) {
                     return number;
                 }
             }
             return -1;
         })},
        {"fieldHint",
         "(JI)Ljava/lang/String;",
         reinterpret_cast<void *>(+[](Env env, jclass, jlong handle, jint number) -> jstring {
             const auto field = reinterpret_cast<TextInputBridge *>(handle)->fillableField(number);
             const auto *input = dynamic_cast<const TextInput *>(field.get());
             return android::javaString(
                 env, input ? autofillHint(input->textInputTraits().textContentType) : ""
             );
         })},
        {"fillField",
         "(JILjava/lang/String;)V",
         reinterpret_cast<void *>(+[](Env env, jclass, jlong handle, jint number, jstring text) {
             auto &bridge = *reinterpret_cast<TextInputBridge *>(handle);
             const auto field = bridge.fillableField(number);
             auto *input = dynamic_cast<TextInput *>(field.get());
             if (input && input->isEditable()) {
                 bridge.edit_([&](TextInput &) {
                     input->unmarkText();
                     replaceText(*input, {0, input->textLength()}, android::stringFrom(env, text));
                 });
             }
         })},
        {"keyboardMoved", "(JD)V", reinterpret_cast<void *>(+[](Env, jclass, jlong handle, jdouble height) {
             reinterpret_cast<TextInputBridge *>(handle)->keyboardMoved_(height);
         })},
    };
    env->RegisterNatives(type, methods, static_cast<jint>(std::size(methods)));
    env->DeleteLocalRef(type);
    android::clearJNIException(env);
    call("connectTextInput", "(J)V", reinterpret_cast<jlong>(this));
}

TextInputBridge::~TextInputBridge() {
    call("connectTextInput", "(J)V", jlong{0});
    if (auto *env = android::currentJNIEnv()) {
        env->DeleteGlobalRef(view_);
    }
}

template <typename... Arguments>
void TextInputBridge::call(const char *name, const char *signature, Arguments... arguments) const {
    auto *env = android::currentJNIEnv();
    if (!env) {
        return;
    }
    const auto type = env->GetObjectClass(view_);
    if (const auto method = env->GetMethodID(type, name, signature)) {
        env->CallVoidMethod(view_, method, arguments...);
    }
    env->DeleteLocalRef(type);
    android::clearJNIException(env);
}

void TextInputBridge::restart(bool active, bool secure, bool showsKeyboard) const {
    call(
        "restartTextInput",
        "(ZZZ)V",
        static_cast<jboolean>(active),
        static_cast<jboolean>(secure),
        static_cast<jboolean>(showsKeyboard)
    );
}

std::map<jint, std::weak_ptr<View>> &TextInputBridge::fillableFields() {
    std::map<jint, std::weak_ptr<View>> known;
    std::swap(known, fillable_);
    const auto collect = [&](const auto &self, const std::shared_ptr<View> &view) -> void {
        if (view->isHidden()) {
            return;
        }
        const auto *input = dynamic_cast<const TextInput *>(view.get());
        if (input && *autofillHint(input->textInputTraits().textContentType)) {
            const auto found =
                std::ranges::find_if(known, [&](const auto &entry) { return entry.second.lock() == view; });
            fillable_.emplace(found != known.end() ? found->first : nextFillable_++, view);
        }
        for (const auto &child : view->subviews()) {
            self(self, child);
        }
    };
    if (const auto window = scene_.keyWindow()) {
        collect(collect, window);
    }
    return fillable_;
}

std::shared_ptr<View> TextInputBridge::fillableField(jint number) const {
    const auto found = fillable_.find(number);
    return found == fillable_.end() ? nullptr : found->second.lock();
}

void TextInputBridge::show() const {
    call("showKeyboard", "()V");
}

void TextInputBridge::update() {
    const auto input = scene_.textInput();
    if (!input) {
        return;
    }
    const auto ranges = rangesOf(*input);
    if (std::exchange(reported_, ranges) != ranges) {
        call("reportSelection", "()V");
    }
}

TextInputBridge::Ranges TextInputBridge::rangesOf(const TextInput &input) {
    const auto selection = input.selectedTextRange();
    const auto marked = input.markedTextRange();
    return {
        static_cast<jint>(selection.location),
        static_cast<jint>(selection.end()),
        marked ? static_cast<jint>(marked->location) : -1,
        marked ? static_cast<jint>(marked->end()) : -1,
    };
}
} // namespace morphglass::detail
