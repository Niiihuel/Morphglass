//
//  Created by ktiays on 2026/11/18.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Platform/Android/Internal/AndroidGraphicsBridge.h"
#include "Morphglass/Application/Application.h"
#include "Morphglass/Application/Pasteboard.h"
#include "Source/Text/TextEditing/TextEditor.h"
#include "Typeset/Platform/Android/AndroidText.h"
#include <mutex>
#include <utility>

namespace morphglass::android {

namespace {

struct State {
    std::mutex mutex;
    JavaVM *vm = nullptr;
    jclass graphicsClass = nullptr;
};

State &state() {
    static State instance;
    return instance;
}

// Calls a function of AndroidPlatformGraphics that takes a text or nothing.
template <typename Result, typename Call>
Result
callService(const char *name, const char *signature, const std::string *text, Result failure, Call &&call) {
    JNIEnv *env = currentJNIEnv();
    const jclass services = graphicsBridgeClass();
    const jmethodID method = env && services ? env->GetStaticMethodID(services, name, signature) : nullptr;
    if (!method) {
        clearJNIException(env);
        return failure;
    }
    const jstring argument = text ? javaString(env, *text) : nullptr;
    Result result = call(env, services, method, argument);
    if (env->ExceptionCheck()) {
        env->ExceptionClear();
        result = std::move(failure);
    }
    env->DeleteLocalRef(argument);
    return result;
}

bool ask(const char *name, const char *signature, const std::string *text = nullptr) {
    return callService(
        name, signature, text, false, [](auto *env, auto services, auto method, auto argument) {
            return env->CallStaticBooleanMethod(services, method, argument) == JNI_TRUE;
        }
    );
}

} // namespace

void setJavaGraphicsBridge(JavaVM *vm, jclass graphicsClass) {
    State &s = state();
    {
        std::lock_guard<std::mutex> lock(s.mutex);
        s.vm = vm;
        if (vm && graphicsClass) {
            JNIEnv *env = nullptr;
            if (vm->GetEnv(reinterpret_cast<void **>(&env), JNI_VERSION_1_6) == JNI_OK && env) {
                if (s.graphicsClass) {
                    env->DeleteGlobalRef(s.graphicsClass);
                }
                s.graphicsClass = static_cast<jclass>(env->NewGlobalRef(graphicsClass));
            }
        }
    }
    typeset::android::setJavaBridge(vm, graphicsClass);
}

JavaVM *javaVM() {
    State &s = state();
    std::lock_guard<std::mutex> lock(s.mutex);
    return s.vm;
}

JNIEnv *currentJNIEnv() {
    JavaVM *vm = javaVM();
    if (!vm) {
        return nullptr;
    }
    JNIEnv *env = nullptr;
    const jint status = vm->GetEnv(reinterpret_cast<void **>(&env), JNI_VERSION_1_6);
    if (status == JNI_OK) {
        return env;
    }
    if (status == JNI_EDETACHED) {
        if (vm->AttachCurrentThread(&env, nullptr) == JNI_OK) {
            return env;
        }
    }
    return nullptr;
}

jclass graphicsBridgeClass() {
    State &s = state();
    std::lock_guard<std::mutex> lock(s.mutex);
    return s.graphicsClass;
}

void clearJNIException(JNIEnv *env) {
    if (env && env->ExceptionCheck()) {
        env->ExceptionClear();
    }
}

jstring javaString(JNIEnv *env, const std::string &text) {
    const auto units = detail::utf16FromUTF8(text);
    return env->NewString(reinterpret_cast<const jchar *>(units.data()), static_cast<jsize>(units.size()));
}

std::string stringFrom(JNIEnv *env, jstring text) {
    if (!text) {
        return {};
    }
    std::u16string units(static_cast<size_t>(env->GetStringLength(text)), 0);
    env->GetStringRegion(text, 0, static_cast<jsize>(units.size()), reinterpret_cast<jchar *>(units.data()));
    return detail::utf8FromUTF16(units);
}

void connectToSystem() {
    Application::setURLOpener([](const std::string &url) {
        return ask("openAddress", "(Ljava/lang/String;)Z", &url);
    });
    Pasteboard::general().setSystem(
        [](const std::string &text) { ask("copyText", "(Ljava/lang/String;)Z", &text); },
        [](const Pasteboard::Completion &completion) {
            completion(callService(
                "copiedText",
                "()Ljava/lang/String;",
                nullptr,
                std::string(),
                [](auto *env, auto services, auto method, auto) {
                    const auto text = static_cast<jstring>(env->CallStaticObjectMethod(services, method));
                    std::string result = env->ExceptionCheck() ? std::string() : stringFrom(env, text);
                    env->DeleteLocalRef(text);
                    return result;
                }
            ));
        },
        [] { return ask("hasCopiedText", "()Z"); }
    );
}

} // namespace morphglass::android
