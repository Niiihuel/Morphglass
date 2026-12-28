//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Source/Accessibility/AccessibilityTree.h"
#include <jni.h>
#include <functional>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace morphglass::detail {
// Tells HostAccessibility.java what the scene has, while something listens, and does what a reader asks it.
class AccessibilityBridge {
    public:
    // `wake` asks for a frame.
    AccessibilityBridge(JNIEnv *env, jobject hostView, std::function<void()> wake);
    ~AccessibilityBridge();

    AccessibilityBridge(const AccessibilityBridge &) = delete;
    AccessibilityBridge &operator=(const AccessibilityBridge &) = delete;

    // Whether there is a reader, and not another service that looks at the screen.
    bool hasReader() const {
        return hasReader_;
    }

    // Whether the device is set to a higher contrast.
    bool increasesContrast() const;

    void announce(const std::string &announcement) const;

    // After each layout, at `time` in seconds.
    void update(WindowScene &scene, double time);

    private:
    template <typename Action> static void perform(jlong handle, jint identifier, Action &&action);

    std::string describe(const AccessibilityNode &node);

    template <typename... Arguments>
    void call(const char *name, const char *signature, Arguments... arguments) const;

    jobject peer_ = nullptr;
    std::function<void()> wake_;
    bool isEnabled_ = false;
    bool hasReader_ = false;
    std::optional<AccessibilityTree> tree_;
    // Android's are of 32 bits.
    std::unordered_map<uint64_t, int> identifiers_;
    int lastIdentifier_ = 0;
    std::string description_;
    double nextTime_ = 0;
    bool pending_ = false;
};
} // namespace morphglass::detail
