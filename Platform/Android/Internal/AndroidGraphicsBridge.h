//
//  Created by ktiays on 2026/11/18.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include <jni.h>
#include <string>

namespace morphglass::android {

// Registers the process JVM and static `io.github.niiihuel.morphglass.AndroidPlatformGraphics` class for
// Morphglass's Android platform services (default writing direction, path rasterization, image decoding
// fallback, and Typeset text rendering).
void setJavaGraphicsBridge(JavaVM *vm, jclass graphicsClass);

JavaVM *javaVM();

JNIEnv *currentJNIEnv();

jclass graphicsBridgeClass();

void clearJNIException(JNIEnv *env);

// Between UTF-8 and Java's text. JNI's own UTF-8 spells emoji in a way of its own.
jstring javaString(JNIEnv *env, const std::string &text);

std::string stringFrom(JNIEnv *env, jstring text);

// Connects Pasteboard, FilePicker and Application::openURL to the device's.
void connectToSystem();

} // namespace morphglass::android
