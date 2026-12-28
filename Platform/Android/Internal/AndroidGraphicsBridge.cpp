//
//  Created by ktiays on 2026/11/18.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Platform/Android/Internal/AndroidGraphicsBridge.h"
#include "Morphglass/Application/Application.h"
#include "Morphglass/Application/FilePicker.h"
#include "Morphglass/Application/Pasteboard.h"
#include "Source/Text/TextEditing/TextEditor.h"
#include "Typeset/Platform/Android/AndroidText.h"
#include <iterator>
#include <map>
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

// What waits for the system's answer about files, all on the main thread.
struct FileRequests {
    std::map<jint, std::function<void(std::vector<PickedFile>)>> picked;
    std::map<jint, std::function<void(PickedFile::Contents)>> loaded;
    std::map<jint, FilePicker::SaveCompletion> stored;
    jint last = 0;
};

FileRequests &fileRequests() {
    static FileRequests requests;
    return requests;
}

template <typename Completion, typename Answer>
void answer(std::map<jint, Completion> &requests, jint request, Answer &&value) {
    // Those of a process that the system ended in between are not here.
    if (auto entry = requests.extract(request)) {
        entry.mapped()(std::forward<Answer>(value));
    }
}

// Calls a function of AndroidPlatformGraphics that answers to a request later, or now that it cannot.
template <typename Completion, typename Failure, typename... Arguments>
void request(
    std::map<jint, Completion> &requests,
    Completion completion,
    Failure &&failure,
    const char *name,
    const char *signature,
    const std::string &text,
    Arguments... arguments
) {
    const jint number = ++fileRequests().last;
    requests.emplace(number, std::move(completion));
    const bool asked =
        callService(name, signature, &text, false, [&](auto *env, auto services, auto method, auto argument) {
            return env->CallStaticBooleanMethod(services, method, argument, number, arguments...) == JNI_TRUE;
        });
    if (!asked) {
        answer(requests, number, std::forward<Failure>(failure));
    }
}

PickedFile pickedFile(std::string name, std::string address) {
    auto load = [address](std::function<void(PickedFile::Contents)> loaded) {
        request(
            fileRequests().loaded,
            std::move(loaded),
            PickedFile::Contents(),
            "loadFile",
            "(Ljava/lang/String;I)Z",
            address
        );
    };
    return {std::move(name), std::move(address), std::move(load)};
}

void openFiles(const FilePicker::Options &options, FilePicker::OpenCompletion completion) {
    std::string extensions;
    for (const auto &extension : options.extensions) {
        extensions += (extensions.empty() ? "" : ";") + extension;
    }
    request(
        fileRequests().picked,
        std::move(completion),
        std::vector<PickedFile>(),
        "openFiles",
        "(Ljava/lang/String;IZZ)Z",
        extensions,
        static_cast<jboolean>(options.content == FilePicker::Content::Images),
        static_cast<jboolean>(options.allowsMultipleSelection)
    );
}

void saveFile(const std::string &name, std::vector<uint8_t> contents, FilePicker::SaveCompletion completion) {
    const auto store = [contents = std::move(contents),
                        completion = std::move(completion)](const std::vector<PickedFile> &files) {
        JNIEnv *env = currentJNIEnv();
        const auto size = static_cast<jsize>(contents.size());
        const jbyteArray bytes = env && !files.empty() ? env->NewByteArray(size) : nullptr;
        if (!bytes) {
            clearJNIException(env);
            completion(false);
            return;
        }
        env->SetByteArrayRegion(bytes, 0, size, reinterpret_cast<const jbyte *>(contents.data()));
        request(
            fileRequests().stored,
            completion,
            false,
            "storeFile",
            "(Ljava/lang/String;I[B)Z",
            files.front().address,
            bytes
        );
        env->DeleteLocalRef(bytes);
    };
    request(
        fileRequests().picked,
        std::function<void(std::vector<PickedFile>)>(store),
        std::vector<PickedFile>(),
        "createFile",
        "(Ljava/lang/String;I)Z",
        name
    );
}

void connectFiles() {
    JNIEnv *env = currentJNIEnv();
    const jclass picker = callService(
        "filePicker",
        "()Ljava/lang/Class;",
        nullptr,
        jclass(),
        [](auto *env, auto services, auto method, auto) {
            return static_cast<jclass>(env->CallStaticObjectMethod(services, method));
        }
    );
    if (!picker) {
        return;
    }
    using Env = JNIEnv *;
    const JNINativeMethod methods[] = {
        {"picked",
         "(I[Ljava/lang/String;)V",
         reinterpret_cast<void *>(+[](Env env, jclass, jint request, jobjectArray files) {
             std::vector<PickedFile> result;
             const auto text = [&](jsize index) {
                 const auto string = static_cast<jstring>(env->GetObjectArrayElement(files, index));
                 auto value = stringFrom(env, string);
                 env->DeleteLocalRef(string);
                 return value;
             };
             for (jsize index = 0; index + 1 < env->GetArrayLength(files); index += 2) {
                 result.push_back(pickedFile(text(index), text(index + 1)));
             }
             answer(fileRequests().picked, request, std::move(result));
         })},
        {"loaded",
         "(I[B)V",
         reinterpret_cast<void *>(+[](Env env, jclass, jint request, jbyteArray contents) {
             PickedFile::Contents result;
             if (contents) {
                 const auto size = env->GetArrayLength(contents);
                 result.emplace(static_cast<size_t>(size));
                 env->GetByteArrayRegion(contents, 0, size, reinterpret_cast<jbyte *>(result->data()));
             }
             answer(fileRequests().loaded, request, std::move(result));
         })},
        {"stored", "(IZ)V", reinterpret_cast<void *>(+[](Env, jclass, jint request, jboolean done) {
             answer(fileRequests().stored, request, done == JNI_TRUE);
         })},
    };
    env->RegisterNatives(picker, methods, static_cast<jint>(std::size(methods)));
    env->DeleteLocalRef(picker);
    clearJNIException(env);
    FilePicker::setSystem(openFiles, saveFile);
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
    connectFiles();
}

} // namespace morphglass::android
