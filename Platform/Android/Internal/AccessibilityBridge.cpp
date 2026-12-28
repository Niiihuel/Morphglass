//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Platform/Android/Internal/AccessibilityBridge.h"
#include "Platform/Android/Internal/AndroidGraphicsBridge.h"
#include "Source/Text/TextEditing/TextEditor.h"
#include "Morphglass/Application/WindowScene.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include <cmath>
#include <ranges>

namespace morphglass::detail {
using android::javaString;

namespace {
constexpr double updateInterval = 0.1;

// What Android calls it by the class of its own that does the same.
const char *classOf(AccessibilityRole role) {
    switch (role) {
        case AccessibilityRole::Dialog:
            return "android.app.Dialog";
        case AccessibilityRole::List:
            return "android.widget.ListView";
        case AccessibilityRole::PasswordField:
        case AccessibilityRole::SearchField:
        case AccessibilityRole::TextField:
        case AccessibilityRole::TextArea:
            return "android.widget.EditText";
        case AccessibilityRole::Button:
        case AccessibilityRole::Link:
            return "android.widget.Button";
        case AccessibilityRole::ToggleButton:
            return "android.widget.ToggleButton";
        case AccessibilityRole::Switch:
            return "android.widget.Switch";
        case AccessibilityRole::Slider:
            return "android.widget.SeekBar";
        case AccessibilityRole::Image:
            return "android.widget.ImageView";
        case AccessibilityRole::ProgressIndicator:
            return "android.widget.ProgressBar";
        case AccessibilityRole::Header:
        case AccessibilityRole::Text:
            return "android.widget.TextView";
        default:
            return "android.view.View";
    }
}
} // namespace

template <typename Action> void AccessibilityBridge::perform(jlong handle, jint identifier, Action &&action) {
    auto &bridge = *reinterpret_cast<AccessibilityBridge *>(handle);
    for (const auto &[node, own] : bridge.identifiers_) {
        const auto *target = own == identifier && bridge.tree_ ? bridge.tree_->node(node) : nullptr;
        if (target) {
            action(*target);
            bridge.wake_();
            return;
        }
    }
}

AccessibilityBridge::AccessibilityBridge(JNIEnv *env, jobject hostView, std::function<void()> wake)
    : wake_(std::move(wake)) {
    const auto view = env->GetObjectClass(hostView);
    const auto connect = env->GetMethodID(
        view, "connectAccessibility", "(J)Lio/github/niiihuel/morphglass/HostAccessibility;"
    );
    const auto peer =
        connect ? env->CallObjectMethod(hostView, connect, reinterpret_cast<jlong>(this)) : nullptr;
    env->DeleteLocalRef(view);
    android::clearJNIException(env);
    if (!peer) {
        return;
    }
    peer_ = env->NewGlobalRef(peer);
    const auto type = env->GetObjectClass(peer);
    using Env = JNIEnv *;
    const JNINativeMethod methods[] = {
        {"setEnabled",
         "(JZZ)V",
         reinterpret_cast<void *>(+[](Env, jclass, jlong handle, jboolean enabled, jboolean reader) {
             auto &bridge = *reinterpret_cast<AccessibilityBridge *>(handle);
             bridge.isEnabled_ = enabled;
             bridge.hasReader_ = reader;
             bridge.description_.clear();
             bridge.wake_();
         })},
        {"click", "(JI)V", reinterpret_cast<void *>(+[](Env, jclass, jlong handle, jint node) {
             perform(handle, node, [](const auto &target) { target.click(); });
         })},
        {"focus", "(JI)V", reinterpret_cast<void *>(+[](Env, jclass, jlong handle, jint node) {
             perform(handle, node, [](const auto &target) { target.takeFocus(); });
         })},
        {"setValue",
         "(JID)V",
         reinterpret_cast<void *>(+[](Env, jclass, jlong handle, jint node, jdouble value) {
             perform(handle, node, [&](const auto &target) { target.setValue(value); });
         })},
        {"adjust",
         "(JID)V",
         reinterpret_cast<void *>(+[](Env, jclass, jlong handle, jint node, jdouble steps) {
             perform(handle, node, [&](const auto &target) { target.adjust(steps); });
         })},
        {"select",
         "(JIII)V",
         reinterpret_cast<void *>(+[](Env, jclass, jlong handle, jint node, jint start, jint end) {
             const auto [first, last] = std::minmax({std::max(start, 0), std::max(end, 0)});
             const TextRange range{static_cast<size_t>(first), static_cast<size_t>(last - first)};
             perform(handle, node, [&](const auto &target) { target.select(range); });
         })},
        {"setText",
         "(JILjava/lang/String;)V",
         reinterpret_cast<void *>(+[](Env environment, jclass, jlong handle, jint node, jstring text) {
             const auto written = android::stringFrom(environment, text);
             perform(handle, node, [&](const auto &target) { target.setText(written); });
         })},
        {"scroll",
         "(JIZ)V",
         reinterpret_cast<void *>(+[](Env, jclass, jlong handle, jint node, jboolean forward) {
             perform(handle, node, [&](const auto &target) { target.scroll(forward); });
         })},
    };
    env->RegisterNatives(type, methods, std::size(methods));
    env->DeleteLocalRef(type);
    env->DeleteLocalRef(peer);
    android::clearJNIException(env);
    call("start", "()V");
}

AccessibilityBridge::~AccessibilityBridge() {
    if (peer_) {
        call("stop", "()V");
        android::currentJNIEnv()->DeleteGlobalRef(peer_);
    }
}

template <typename... Arguments>
void AccessibilityBridge::call(const char *name, const char *signature, Arguments... arguments) const {
    auto *env = peer_ ? android::currentJNIEnv() : nullptr;
    if (!env) {
        return;
    }
    const auto type = env->GetObjectClass(peer_);
    if (const auto method = env->GetMethodID(type, name, signature)) {
        env->CallVoidMethod(peer_, method, arguments...);
    }
    env->DeleteLocalRef(type);
    android::clearJNIException(env);
}

bool AccessibilityBridge::increasesContrast() const {
    auto *env = peer_ ? android::currentJNIEnv() : nullptr;
    if (!env) {
        return false;
    }
    const auto type = env->GetObjectClass(peer_);
    const auto method = env->GetMethodID(type, "increasesContrast", "()Z");
    const bool increases = method && env->CallBooleanMethod(peer_, method);
    env->DeleteLocalRef(type);
    android::clearJNIException(env);
    return increases;
}

void AccessibilityBridge::announce(const std::string &announcement) const {
    if (!isEnabled_) {
        return;
    }
    auto *env = android::currentJNIEnv();
    const auto text = javaString(env, announcement);
    call("announce", "(Ljava/lang/String;)V", text);
    env->DeleteLocalRef(text);
}

void AccessibilityBridge::update(WindowScene &scene, double time) {
    if (!isEnabled_) {
        tree_.reset();
        return;
    }
    if (time < nextTime_) {
        // The host rests when nothing moves.
        if (!std::exchange(pending_, true)) {
            call("updateLater", "(J)V", static_cast<jlong>(std::ceil((nextTime_ - time) * 1000)));
        }
        return;
    }
    pending_ = false;
    nextTime_ = time + updateInterval;
    tree_.emplace(scene, true);
    std::string description = "[";
    auto before = std::exchange(identifiers_, {});
    for (const auto &node : tree_->nodes | std::views::drop(1)) {
        const auto known = before.find(node.identifier);
        identifiers_[node.identifier] = known == before.end() ? ++lastIdentifier_ : known->second;
        description += (description.size() == 1 ? "" : ",") + describe(node);
    }
    description += "]";
    if (description == description_) {
        return;
    }
    auto *env = android::currentJNIEnv();
    const auto text = javaString(env, description);
    call("update", "(Ljava/lang/String;)V", text);
    env->DeleteLocalRef(text);
    description_ = std::move(description);
}

std::string AccessibilityBridge::describe(const AccessibilityNode &node) {
    using enum AccessibilityTraits;
    const auto &parent = tree_->nodes[node.parent];
    std::string result = "{\"id\":" + std::to_string(identifiers_[node.identifier]);
    const auto set = [&](const char *name, const std::string &json) {
        result += std::string(",\"") + name + "\":" + json;
    };
    const auto mark = [&](const char *name, bool holds) {
        if (holds) {
            set(name, "true");
        }
    };
    const auto say = [&](const char *name, const std::string &text) {
        if (!text.empty()) {
            set(name, quoted(text));
        }
    };
    if (node.parent != 0) {
        set("parent", std::to_string(identifiers_[parent.identifier]));
    }
    set("class", quoted(classOf(node.role)));
    const bool toggles = hasAny(node.traits, ToggleButton);
    say("label", node.label);
    // A mixed state has no other way to be told in every version.
    say("value", toggles && node.value != "mixed" ? std::string() : node.value);
    say("hint", node.hint);
    if (const auto frame = node.frame) {
        set("frame",
            "[" + numberText(frame->origin.x) + "," + numberText(frame->origin.y) + "," +
                numberText(frame->size.width) + "," + numberText(frame->size.height) + "]");
    }
    if (node.range) {
        set("range",
            "[" + numberText(node.range->minimum) + "," + numberText(node.range->maximum) + "," +
                numberText(node.range->value) + "]");
    }
    if (node.selection) {
        set("selection",
            "[" + std::to_string(node.selection->location) + "," + std::to_string(node.selection->end()) +
                "]");
    }
    if (const auto scrollView = std::dynamic_pointer_cast<ScrollView>(node.view.lock());
        scrollView && !node.isElement) {
        const auto least = scrollView->minimumContentOffset();
        const auto most = scrollView->maximumContentOffset();
        const auto offset = scrollView->contentOffset();
        const bool vertical = most.y > least.y;
        const double length = vertical ? most.y - least.y : most.x - least.x;
        if (scrollView->isScrollEnabled() && length > 0) {
            set("scroll",
                "[" + numberText(vertical ? offset.y - least.y : offset.x - least.x) + "," +
                    numberText(length) + "]");
            mark("vertical", vertical);
        }
    }
    // Android's readers have a menu for them.
    mark("action", node.activate && parent.isElement);
    mark("element", node.isElement);
    mark("disabled", hasAny(node.traits, NotEnabled));
    mark("clickable", node.isElement && isOperable(node.traits) && !hasAny(node.traits, Adjustable));
    mark("adjustable", node.role == AccessibilityRole::Slider);
    mark("focusable", node.canBecomeFocused);
    mark("focused", node.identifier == tree_->focus);
    mark("checkable", toggles);
    mark("checked", toggles && node.value == "1");
    mark("selected", hasAny(node.traits, Selected));
    mark("heading", node.role == AccessibilityRole::Header);
    mark("dialog", node.role == AccessibilityRole::Dialog);
    mark("editable", node.selection.has_value());
    mark("writable", takesText(node));
    mark("password", node.role == AccessibilityRole::PasswordField);
    mark("multiline", node.role == AccessibilityRole::TextArea);
    mark("text", node.role == AccessibilityRole::Text || node.role == AccessibilityRole::Header);
    return result + "}";
}
} // namespace morphglass::detail
