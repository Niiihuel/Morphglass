//
//  Created by ktiays on 2026/11/18.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Diagnostics/Diagnostics.h"
#include "KitGallery/Darwin/KitGallery/Components/Alert/AlertDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/GalleryScene.h"
#include "KitGallery/Darwin/KitGalleryIOS/Gallery/GalleryListViewController.h"
#include "KitGallery/Darwin/KitGalleryIOS/Gallery/GalleryPages.h"
#include "Platform/Android/Internal/AndroidGraphicsBridge.h"
#include "Platform/Android/include/MorphglassAndroidHost.h"
#include "Source/Resources/Internal/ResourceLocation.h"
#include "Source/Text/TextEditing/TextEditor.h"
#include "Vulkan/Device.h"
#include "Vulkan/LayerRenderer.h"
#include <android/native_window_jni.h>
#include <jni.h>
#include <algorithm>
#include <cctype>
#include <memory>
#include <optional>
#include <string>

namespace morphglass::detail {
std::span<const uint8_t> kitGalleryResourceArchive();
} // namespace morphglass::detail

namespace {

constexpr const char *kLogCategory = "KitGalleryAndroid";

struct Session {
    std::shared_ptr<morphglass::AndroidHost> host;
    std::shared_ptr<morphglass::SplitViewController> splitController;
    jobject hostViewGlobalRef = nullptr;
    jmethodID scheduleFrameMethod = nullptr;
    jmethodID hapticMethod = nullptr;
    jmethodID statusBarStyleMethod = nullptr;
    jmethodID homeIndicatorMethod = nullptr;
    jmethodID drawsPointerMethod = nullptr;
    jmethodID textInputMethod = nullptr;
    std::string pendingAlertName;
    std::optional<size_t> pendingComponentIndex;
    bool alertPresented = false;
    uint64_t lastLoggedFrame = 0;

    ~Session() {
        if (hostViewGlobalRef) {
            if (JNIEnv *env = morphglass::android::currentJNIEnv()) {
                env->DeleteGlobalRef(hostViewGlobalRef);
            }
            hostViewGlobalRef = nullptr;
        }
    }
};

std::string toStdString(JNIEnv *env, jstring str) {
    if (!env || !str) {
        return {};
    }
    const char *utf = env->GetStringUTFChars(str, nullptr);
    if (!utf) {
        return {};
    }
    std::string result(utf);
    env->ReleaseStringUTFChars(str, utf);
    return result;
}

// What the user typed. JNI's own UTF-8 spells emoji in a way of its own.
std::string typedText(JNIEnv *env, jstring str) {
    if (!env || !str) {
        return {};
    }
    std::u16string units(static_cast<size_t>(env->GetStringLength(str)), 0);
    env->GetStringRegion(
        str, 0, static_cast<jsize>(units.size()), reinterpret_cast<jchar *>(units.data())
    );
    return morphglass::detail::utf8FromUTF16(units);
}

bool equalsIgnoreCase(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) {
        return false;
    }
    for (size_t i = 0; i < a.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) !=
            std::tolower(static_cast<unsigned char>(b[i]))) {
            return false;
        }
    }
    return true;
}

std::optional<size_t> resolveComponentIndex(std::string_view requested) {
    if (requested.empty()) {
        return std::nullopt;
    }
    for (size_t index = 0; index < galleryComponentCount(); ++index) {
        if (equalsIgnoreCase(galleryComponentName(index), requested)) {
            return index;
        }
    }
    return std::nullopt;
}

Session *sessionFromHandle(jlong handle) {
    return reinterpret_cast<Session *>(handle);
}

void applyPendingComponent(Session &session) {
    if (!session.pendingComponentIndex || !session.splitController || !session.host) {
        return;
    }
    const auto navigation = std::dynamic_pointer_cast<morphglass::NavigationController>(
        session.splitController->viewController(morphglass::SplitViewController::Column::Primary)
    );
    if (!navigation || navigation->viewControllers().empty() || navigation->isTransitioning()) {
        return;
    }
    const auto list =
        std::dynamic_pointer_cast<GalleryListViewController>(navigation->viewControllers().front());
    if (!list) {
        session.pendingComponentIndex.reset();
        return;
    }
    const size_t index = *session.pendingComponentIndex;
    session.pendingComponentIndex.reset();
    try {
        list->setActiveComponent(index);
        if (session.splitController->isCollapsed()) {
            navigation->setViewControllers({list, makeGalleryPage(index)}, false);
        } else {
            list->showComponent(index, false);
        }
        if (auto *renderer = session.host->renderer()) {
            renderer->setNeedsRedraw();
        }
    } catch (const std::exception &error) {
        LIGHTMORPH_REPORT_ERROR(kLogCategory, "Component navigation failed: ", error.what());
    }
}

} // namespace

extern "C" {

JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM *vm, void *) {
    JNIEnv *env = nullptr;
    if (vm->GetEnv(reinterpret_cast<void **>(&env), JNI_VERSION_1_6) != JNI_OK || !env) {
        return JNI_ERR;
    }
    jclass graphicsClass = env->FindClass("io/github/niiihuel/morphglass/AndroidPlatformGraphics");
    if (graphicsClass) {
        morphglass::android::setJavaGraphicsBridge(vm, graphicsClass);
        env->DeleteLocalRef(graphicsClass);
    } else {
        env->ExceptionClear();
    }
    morphglass::detail::registerEmbeddedResource("KitGallery.resources", morphglass::detail::kitGalleryResourceArchive());
    return JNI_VERSION_1_6;
}

JNIEXPORT jlong JNICALL Java_io_github_niiihuel_kitgallery_MainActivity_nativeCreateSession(
    JNIEnv *env,
    jclass,
    jobject hostView,
    jstring componentExtra,
    jstring alertExtra,
    jstring appearanceExtra,
    jstring cacheDirectory,
    jboolean enablesValidation
) {
    JavaVM *vm = nullptr;
    env->GetJavaVM(&vm);
    jclass graphicsClass = env->FindClass("io/github/niiihuel/morphglass/AndroidPlatformGraphics");
    if (graphicsClass) {
        morphglass::android::setJavaGraphicsBridge(vm, graphicsClass);
        env->DeleteLocalRef(graphicsClass);
    } else {
        env->ExceptionClear();
    }

    const std::string requestedComponent = toStdString(env, componentExtra);
    const std::string requestedAlert = toStdString(env, alertExtra);
    const std::string requestedAppearance = toStdString(env, appearanceExtra);

    morphglass::AndroidHost::Options options;
    options.enablesValidation = enablesValidation == JNI_TRUE;
    options.pipelineCacheDirectory = toStdString(env, cacheDirectory);
    if (equalsIgnoreCase(requestedAppearance, "dark")) {
        options.appearanceOverride = morphglass::UserInterfaceStyle::Dark;
    } else if (equalsIgnoreCase(requestedAppearance, "light")) {
        options.appearanceOverride = morphglass::UserInterfaceStyle::Light;
    }

    std::optional<size_t> componentIndex = resolveComponentIndex(requestedComponent);
    if (!componentIndex && !requestedAlert.empty()) {
        componentIndex = resolveComponentIndex("Alert");
    }

    auto session = std::make_unique<Session>();
    session->pendingAlertName = requestedAlert;
    if (hostView) {
        session->hostViewGlobalRef = env->NewGlobalRef(hostView);
        jclass viewClass = env->GetObjectClass(hostView);
        if (viewClass) {
            session->scheduleFrameMethod = env->GetMethodID(viewClass, "scheduleFrame", "()V");
            session->hapticMethod = env->GetMethodID(viewClass, "performMorphglassHaptic", "(ID)V");
            session->statusBarStyleMethod = env->GetMethodID(viewClass, "onStatusBarStyleFromNative", "(I)V");
            session->drawsPointerMethod = env->GetMethodID(viewClass, "setDrawsPointer", "(Z)V");
            session->textInputMethod = env->GetMethodID(viewClass, "setTextInputFromNative", "(ZZ)V");
            session->homeIndicatorMethod =
                env->GetMethodID(viewClass, "onHomeIndicatorAutoHiddenFromNative", "(Z)V");
            env->DeleteLocalRef(viewClass);
        }
        morphglass::android::clearJNIException(env);
    }

    Session *rawSession = session.get();
    session->host = morphglass::AndroidHost::create(
        options,
        nullptr,
        [rawSession, componentIndex] {
            auto split = makeGallerySplitViewController(componentIndex);
            if (const auto navigation = std::dynamic_pointer_cast<morphglass::NavigationController>(
                    split->viewController(morphglass::SplitViewController::Column::Primary)
                )) {
                if (!navigation->viewControllers().empty()) {
                    navigation->viewControllers().front()->setTitle("Morphglass Gallery");
                }
            }
            rawSession->splitController = split;
            return split;
        }
    );

    if (!session->host) {
        return 0;
    }

    session->host->setWakeCallback([rawSession] {
        JNIEnv *cbEnv = morphglass::android::currentJNIEnv();
        if (cbEnv && rawSession->hostViewGlobalRef && rawSession->scheduleFrameMethod) {
            cbEnv->CallVoidMethod(rawSession->hostViewGlobalRef, rawSession->scheduleFrameMethod);
            morphglass::android::clearJNIException(cbEnv);
        }
    });

    session->host->windowScene()->setDrawnPointerRequestHandler([rawSession](bool draws) {
        JNIEnv *env = morphglass::android::currentJNIEnv();
        if (env && rawSession->hostViewGlobalRef && rawSession->drawsPointerMethod) {
            env->CallVoidMethod(
                rawSession->hostViewGlobalRef, rawSession->drawsPointerMethod, draws ? JNI_TRUE : JNI_FALSE
            );
            morphglass::android::clearJNIException(env);
            rawSession->host->windowScene()->setDrawsPointer(draws);
        }
    });

    session->host->setHapticCallback([rawSession](int kind, double intensity) {
        JNIEnv *cbEnv = morphglass::android::currentJNIEnv();
        if (cbEnv && rawSession->hostViewGlobalRef && rawSession->hapticMethod) {
            cbEnv->CallVoidMethod(
                rawSession->hostViewGlobalRef,
                rawSession->hapticMethod,
                static_cast<jint>(kind),
                static_cast<jdouble>(intensity)
            );
            morphglass::android::clearJNIException(cbEnv);
        }
    });

    session->host->setTextInputCallback([rawSession](bool active, bool secure) {
        JNIEnv *cbEnv = morphglass::android::currentJNIEnv();
        if (cbEnv && rawSession->hostViewGlobalRef && rawSession->textInputMethod) {
            cbEnv->CallVoidMethod(
                rawSession->hostViewGlobalRef,
                rawSession->textInputMethod,
                active ? JNI_TRUE : JNI_FALSE,
                secure ? JNI_TRUE : JNI_FALSE
            );
            morphglass::android::clearJNIException(cbEnv);
        }
    });

    session->host->setStatusBarStyleCallback([rawSession](morphglass::StatusBarStyle style) {
        JNIEnv *cbEnv = morphglass::android::currentJNIEnv();
        if (cbEnv && rawSession->hostViewGlobalRef && rawSession->statusBarStyleMethod) {
            cbEnv->CallVoidMethod(
                rawSession->hostViewGlobalRef, rawSession->statusBarStyleMethod, static_cast<jint>(style)
            );
            morphglass::android::clearJNIException(cbEnv);
        }
    });

    session->host->setHomeIndicatorAutoHiddenCallback([rawSession](bool autoHidden) {
        JNIEnv *cbEnv = morphglass::android::currentJNIEnv();
        if (cbEnv && rawSession->hostViewGlobalRef && rawSession->homeIndicatorMethod) {
            cbEnv->CallVoidMethod(
                rawSession->hostViewGlobalRef,
                rawSession->homeIndicatorMethod,
                autoHidden ? JNI_TRUE : JNI_FALSE
            );
            morphglass::android::clearJNIException(cbEnv);
        }
    });

    LIGHTMORPH_TRACE(
        kLogCategory,
        "Session created (component='",
        requestedComponent,
        "', appearance='",
        requestedAppearance,
        "', validation=",
        options.enablesValidation ? 1 : 0,
        ")"
    );
    return reinterpret_cast<jlong>(session.release());
}

JNIEXPORT void JNICALL
Java_io_github_niiihuel_kitgallery_MainActivity_nativeDestroySession(JNIEnv *, jclass, jlong handle) {
    delete sessionFromHandle(handle);
}

JNIEXPORT void JNICALL Java_io_github_niiihuel_kitgallery_MainActivity_nativeAttachSurface(
    JNIEnv *env, jclass, jlong handle, jobject surface, jint width, jint height
) {
    Session *session = sessionFromHandle(handle);
    if (!session || !session->host || !surface) {
        return;
    }
    ANativeWindow *window = ANativeWindow_fromSurface(env, surface);
    if (!window) {
        return;
    }
    session->host->attachSurface(window, width, height);
    ANativeWindow_release(window);
}

JNIEXPORT void JNICALL Java_io_github_niiihuel_kitgallery_MainActivity_nativeResizeSurface(
    JNIEnv *, jclass, jlong handle, jint width, jint height
) {
    Session *session = sessionFromHandle(handle);
    if (!session || !session->host) {
        return;
    }
    session->host->resizeSurface(width, height);
}

JNIEXPORT void JNICALL
Java_io_github_niiihuel_kitgallery_MainActivity_nativeDetachSurface(JNIEnv *, jclass, jlong handle) {
    Session *session = sessionFromHandle(handle);
    if (!session || !session->host) {
        return;
    }
    session->host->detachSurface();
}

JNIEXPORT void JNICALL
Java_io_github_niiihuel_kitgallery_MainActivity_nativeTrimMemory(JNIEnv *, jclass, jlong handle) {
    Session *session = sessionFromHandle(handle);
    if (!session || !session->host) {
        return;
    }
    session->host->trimMemory();
}

JNIEXPORT jdouble JNICALL
Java_io_github_niiihuel_kitgallery_MainActivity_nativeTick(JNIEnv *, jclass, jlong handle, jdouble frameTimeSeconds) {
    Session *session = sessionFromHandle(handle);
    if (!session || !session->host) {
        return -1;
    }

    applyPendingComponent(*session);

    if (!session->pendingAlertName.empty() && !session->alertPresented && session->splitController) {
        for (const auto &sample : alertDemoSamples()) {
            if (equalsIgnoreCase(sample.name, session->pendingAlertName)) {
                if (presentDemoAlert(session->splitController, sample, nullptr)) {
                    session->alertPresented = true;
                }
                break;
            }
        }
    }

    const double nextFrame = session->host->tick(frameTimeSeconds);
    if (auto *renderer = session->host->renderer()) {
        const uint64_t submitted = renderer->submittedFrameCount();
        if (submitted > 0 && submitted != session->lastLoggedFrame &&
            (submitted == 1 || submitted % 60 == 0)) {
            session->lastLoggedFrame = submitted;
            uint64_t validationIssues = 0;
            if (auto *device = session->host->device()) {
                validationIssues = device->validationIssueCount();
            }
            LIGHTMORPH_TRACE(kLogCategory, "Presented frame=", submitted, " validationIssues=", validationIssues);
        }
    }
    return nextFrame;
}

JNIEXPORT void JNICALL Java_io_github_niiihuel_kitgallery_MainActivity_nativeUpdateEnvironment(
    JNIEnv *,
    jclass,
    jlong handle,
    jdouble displayScale,
    jboolean systemDarkMode,
    jboolean rightToLeft,
    jdouble safeTop,
    jdouble safeLeft,
    jdouble safeBottom,
    jdouble safeRight,
    jdouble displayCornerRadius
) {
    Session *session = sessionFromHandle(handle);
    if (!session || !session->host) {
        return;
    }
    session->host->updateEnvironment(
        displayScale,
        systemDarkMode == JNI_TRUE,
        rightToLeft == JNI_TRUE,
        morphglass::EdgeInsets{safeTop, safeLeft, safeBottom, safeRight},
        displayCornerRadius
    );
}

JNIEXPORT void JNICALL Java_io_github_niiihuel_kitgallery_MainActivity_nativePointerEvent(
    JNIEnv *,
    jclass,
    jlong handle,
    jint phase,
    jint pointerId,
    jint kind,
    jdouble xPoints,
    jdouble yPoints,
    jdouble pressure,
    jint buttonBits,
    jint modifierBits,
    jdouble eventTimeSeconds
) {
    Session *session = sessionFromHandle(handle);
    if (!session || !session->host || phase < 0 || phase > 3) {
        return;
    }
    const auto pointerKind = (kind == 1) ? morphglass::PointerKind::Touch
                                         : ((kind == 2) ? morphglass::PointerKind::Pen : morphglass::PointerKind::Mouse);
    session->host->pointerEvent(
        static_cast<morphglass::PointerPhase>(phase),
        pointerId,
        pointerKind,
        {xPoints, yPoints},
        pressure,
        buttonBits,
        modifierBits,
        eventTimeSeconds
    );
}

JNIEXPORT void JNICALL Java_io_github_niiihuel_kitgallery_MainActivity_nativeHoverEvent(
    JNIEnv *,
    jclass,
    jlong handle,
    jdouble xPoints,
    jdouble yPoints,
    jboolean exited,
    jint modifierBits,
    jdouble eventTimeSeconds
) {
    Session *session = sessionFromHandle(handle);
    if (!session || !session->host) {
        return;
    }
    session->host->hoverEvent({xPoints, yPoints}, exited == JNI_TRUE, modifierBits, eventTimeSeconds);
}

JNIEXPORT void JNICALL Java_io_github_niiihuel_kitgallery_MainActivity_nativeScrollWheelEvent(
    JNIEnv *,
    jclass,
    jlong handle,
    jdouble xPoints,
    jdouble yPoints,
    jdouble deltaXPoints,
    jdouble deltaYPoints,
    jint modifierBits,
    jdouble eventTimeSeconds
) {
    Session *session = sessionFromHandle(handle);
    if (!session || !session->host) {
        return;
    }
    session->host->scrollWheelEvent(
        {xPoints, yPoints}, {deltaXPoints, deltaYPoints}, modifierBits, eventTimeSeconds
    );
}

JNIEXPORT void JNICALL Java_io_github_niiihuel_kitgallery_MainActivity_nativeKeyEvent(
    JNIEnv *env,
    jclass,
    jlong handle,
    jint key,
    jboolean pressed,
    jboolean repeats,
    jint modifierBits,
    jstring characters
) {
    Session *session = sessionFromHandle(handle);
    if (!session || !session->host || key < 0 || key > static_cast<jint>(morphglass::Key::End)) {
        return;
    }
    session->host->keyEvent(
        {static_cast<morphglass::Key>(key),
         pressed == JNI_TRUE,
         repeats == JNI_TRUE,
         static_cast<uint32_t>(modifierBits),
         typedText(env, characters)}
    );
}

JNIEXPORT void JNICALL Java_io_github_niiihuel_kitgallery_MainActivity_nativeInsertText(
    JNIEnv *env, jclass, jlong handle, jstring text
) {
    Session *session = sessionFromHandle(handle);
    if (session && session->host) {
        session->host->insertText(typedText(env, text));
    }
}

JNIEXPORT void JNICALL Java_io_github_niiihuel_kitgallery_MainActivity_nativeSetMarkedText(
    JNIEnv *env, jclass, jlong handle, jstring text, jint caret
) {
    Session *session = sessionFromHandle(handle);
    if (session && session->host && caret >= 0) {
        session->host->setMarkedText(typedText(env, text), {static_cast<size_t>(caret), 0});
    }
}

JNIEXPORT void JNICALL
Java_io_github_niiihuel_kitgallery_MainActivity_nativeUnmarkText(JNIEnv *, jclass, jlong handle) {
    Session *session = sessionFromHandle(handle);
    if (session && session->host) {
        session->host->unmarkText();
    }
}

JNIEXPORT jboolean JNICALL
Java_io_github_niiihuel_kitgallery_MainActivity_nativeHandleBackPressed(JNIEnv *, jclass, jlong handle) {
    Session *session = sessionFromHandle(handle);
    if (!session || !session->host) {
        return JNI_FALSE;
    }
    return session->host->handleBackPressed() ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT void JNICALL Java_io_github_niiihuel_kitgallery_MainActivity_nativeShowComponent(
    JNIEnv *env, jclass, jlong handle, jstring componentName
) {
    Session *session = sessionFromHandle(handle);
    if (!session || !session->splitController || !componentName) {
        return;
    }
    const std::string requested = toStdString(env, componentName);
    const auto index = resolveComponentIndex(requested);
    if (!index) {
        return;
    }
    session->pendingComponentIndex = *index;
    applyPendingComponent(*session);
    if (session->pendingComponentIndex && session->host) {
        if (auto *renderer = session->host->renderer()) {
            renderer->setNeedsRedraw();
        }
    }
}

} // extern "C"
