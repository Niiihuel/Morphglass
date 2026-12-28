//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Application/WindowScene.h"
#include "Morphglass/Text/TextInput/TextInput.h"
#include <jni.h>
#include <array>
#include <functional>
#include <map>
#include <memory>

namespace morphglass::detail {
// Gives the keyboard, through MorphglassHostView, the text that has the focus.
class TextInputBridge {
    public:
    // Runs what changes the text in the host, which follows the composition and asks for a frame.
    using Edit = std::function<void(const std::function<void(TextInput &)> &)>;

    // How much of the page's bottom the keyboard covers now.
    using KeyboardMoved = std::function<void(double height)>;

    TextInputBridge(
        JNIEnv *env, jobject hostView, const WindowScene &scene, Edit edit, KeyboardMoved keyboardMoved
    );
    ~TextInputBridge();

    TextInputBridge(const TextInputBridge &) = delete;
    TextInputBridge &operator=(const TextInputBridge &) = delete;

    // The keyboard should show, hide or start over. The text may have one of the application's instead.
    void restart(bool active, bool secure, bool showsKeyboard) const;

    // The person may have put the keyboard away while the text kept its focus.
    void show() const;

    // After each update: tells the keyboard when the caret moved.
    void update();

    private:
    // The selection and the composition, -1 without one, as Android counts them.
    using Ranges = std::array<jint, 4>;

    static Ranges rangesOf(const TextInput &input);

    // The fields in sight that say what they are, each with a number of its own while it lives.
    std::map<jint, std::weak_ptr<View>> &fillableFields();

    std::shared_ptr<View> fillableField(jint number) const;

    template <typename... Arguments>
    void call(const char *name, const char *signature, Arguments... arguments) const;

    jobject view_ = nullptr;
    const WindowScene &scene_;
    Edit edit_;
    KeyboardMoved keyboardMoved_;
    Ranges reported_{};
    std::map<jint, std::weak_ptr<View>> fillable_;
    jint nextFillable_ = 0;
};
} // namespace morphglass::detail
