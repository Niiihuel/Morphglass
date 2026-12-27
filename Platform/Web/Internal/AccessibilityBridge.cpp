//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Platform/Web/Internal/AccessibilityBridge.h"
#include "Morphglass/Application/WindowScene.h"
#include <cmath>
#include <emscripten.h>

extern "C" void morphglass_canvas_wake(int host);

// clang-format off
// `text` is JSON: the key of the element with the focus, the announcements, and the elements, each after the
// one it is in. An element is [key, key of the one it is in, role, text, x, y, width, height, attributes].
EM_JS(void, morphglass_canvas_set_accessibility, (const char *selectorText, int host, const char *text), {
    var canvas = document.querySelector(UTF8ToString(selectorText));
    if (!canvas || !canvas.parentNode) {
        return;
    }
    var state = canvas.morphglassAccessibility;
    if (!state) {
        var hidden = "position:absolute;overflow:hidden;pointer-events:none;opacity:0;margin:0;padding:0;border:0;";
        state = canvas.morphglassAccessibility = {root: document.createElement("div"),
            live: document.createElement("div"), elements: new Map(), focus: "", moves: false};
        state.root.style.cssText = hidden;
        state.live.style.cssText = hidden + "width:1px;height:1px;";
        state.live.setAttribute("aria-live", "polite");
        canvas.parentNode.insertBefore(state.root, canvas.nextSibling);
        canvas.parentNode.insertBefore(state.live, state.root.nextSibling);
        var act = function(focuses) {
            return function(event) {
                var key = event.target.getAttribute("data-key");
                if (key && !(focuses && state.moves)) {
                    var numbers = key.split(".");
                    _morphglass_canvas_accessibility_action(host, +numbers[0], +numbers[1], focuses);
                }
            };
        };
        state.root.addEventListener("click", act(0));
        state.root.addEventListener("focusin", act(1));
    }
    var message = JSON.parse(UTF8ToString(text));
    state.root.style.left = canvas.offsetLeft + "px";
    state.root.style.top = canvas.offsetTop + "px";
    state.root.style.width = canvas.offsetWidth + "px";
    state.root.style.height = canvas.offsetHeight + "px";
    message[1].forEach(function(announcement) {
        var element = document.createElement("div");
        element.textContent = announcement;
        state.live.appendChild(element);
        setTimeout(function() {
            element.remove();
        }, 5000);
    });
    var before = state.elements;
    state.elements = new Map();
    // The element that comes next in each one.
    var next = new Map([[state.root, state.root.firstChild]]);
    message[2].forEach(function(entry) {
        var element = before.get(entry[0]);
        if (!element) {
            element = document.createElement("div");
            element.style.position = "absolute";
            element.setAttribute("data-key", entry[0]);
            // The scene has its own order for Tab.
            element.tabIndex = -1;
        }
        state.elements.set(entry[0], element);
        var parent = state.elements.get(entry[1]) || state.root;
        var place = next.get(parent) || null;
        if (place === element) {
            next.set(parent, element.nextSibling);
        } else {
            parent.insertBefore(element, place);
        }
        next.set(element, element.firstElementChild);
        ["left", "top", "width", "height"].forEach(function(side, index) {
            element.style[side] = entry[4 + index] + "px";
        });
        var attributes = new Map(entry[8]);
        if (entry[2]) {
            attributes.set("role", entry[2]);
        }
        Array.from(element.attributes).forEach(function(attribute) {
            if ((attribute.name == "role" || attribute.name.startsWith("aria-")) && !attributes.has(attribute.name)) {
                element.removeAttribute(attribute.name);
            }
        });
        attributes.forEach(function(value, name) {
            if (element.getAttribute(name) !== value) {
                element.setAttribute(name, value);
            }
        });
        var label = element.firstChild;
        if (!label || label.nodeType != 3) {
            label = element.insertBefore(document.createTextNode(""), label);
        }
        if (label.data !== entry[3]) {
            label.data = entry[3];
        }
    });
    before.forEach(function(element, key) {
        if (!state.elements.has(key)) {
            element.remove();
        }
    });
    // The reader follows the page's focus, which goes with the scene's unless something else of the page has it.
    var element = state.elements.get(message[0]);
    var active = document.activeElement;
    var input = canvas.morphglassTextInput;
    if (input && active === input) {
        input.setAttribute("aria-label", element && element.getAttribute("aria-label") || "");
        input.setAttribute("aria-description", element && element.textContent || "");
    } else if (element && element !== active && (state.focus !== message[0] || state.root.contains(active)) &&
        (!active || active === document.body || active === canvas || state.root.contains(active))) {
        state.moves = true;
        element.focus({preventScroll: true});
        state.moves = false;
    }
    state.focus = message[0];
});
// clang-format on

namespace morphglass::detail {
namespace {
constexpr double updateInterval = 0.1;
// The part of a row that is the item of the list, as a button cannot hold others.
constexpr uint32_t itemPart = 0xFFFF;

std::string keyOf(uint64_t identifier, uint32_t part) {
    return std::to_string(static_cast<uint32_t>(identifier)) + "." + std::to_string(part);
}

std::string keyOf(uint64_t identifier) {
    return keyOf(identifier, static_cast<uint32_t>(identifier >> 48));
}

std::string_view roleOf(const AccessibilityNode &node) {
    switch (node.role) {
        case AccessibilityRole::Window:
        case AccessibilityRole::Text:
            return "";
        case AccessibilityRole::Group:
            return "group";
        case AccessibilityRole::Dialog:
            return "dialog";
        case AccessibilityRole::List:
            return "list";
        case AccessibilityRole::TabBar:
            return "tablist";
        case AccessibilityRole::Tab:
            return "tab";
        case AccessibilityRole::Menu:
            return "menu";
        case AccessibilityRole::MenuItem:
            return hasAny(node.traits, AccessibilityTraits::Selected) ? "menuitemcheckbox" : "menuitem";
        case AccessibilityRole::SearchField:
            return "searchbox";
        case AccessibilityRole::PasswordField:
        case AccessibilityRole::TextField:
        case AccessibilityRole::TextArea:
            return "textbox";
        case AccessibilityRole::ListItem:
            return hasAny(node.traits, AccessibilityTraits::Button) ? "button" : "group";
        case AccessibilityRole::Button:
        case AccessibilityRole::ToggleButton:
            return "button";
        case AccessibilityRole::Switch:
            return "switch";
        case AccessibilityRole::Slider:
            return "slider";
        case AccessibilityRole::Link:
            return "link";
        case AccessibilityRole::Header:
            return "heading";
        case AccessibilityRole::Image:
            return "img";
        case AccessibilityRole::ProgressIndicator:
            return "progressbar";
    }
    return "";
}

class Message {
    public:
    explicit Message(const AccessibilityTree &tree) : tree_(tree), holders_(tree.nodes.size()) {
        for (size_t index = 1; index < tree.nodes.size(); ++index) {
            add(index);
        }
    }

    std::string elements;

    private:
    // What the elements within a node are in.
    struct Holder {
        std::string key;
        lightmorph::Point origin;
    };

    void add(size_t index) {
        const auto &node = tree_.nodes[index];
        auto holder = holders_[node.parent];
        const auto frame = node.frame.value_or(lightmorph::Rect{holder.origin.x, holder.origin.y, 0, 0});
        if (node.role == AccessibilityRole::ListItem) {
            append(keyOf(node.identifier, itemPart), holder, "listitem", "", frame, "");
            holder = {keyOf(node.identifier, itemPart), frame.origin};
        }
        const auto key = keyOf(node.identifier);
        const bool isText = node.role == AccessibilityRole::Text;
        const auto separator = node.label.empty() || node.value.empty() ? "" : ", ";
        append(
            key,
            holder,
            roleOf(node),
            isText           ? node.label + separator + node.value
            : node.selection ? node.value
                             : std::string(),
            frame,
            isText ? std::string() : attributes(node)
        );
        holders_[index] = node.isElement ? holder : Holder{key, frame.origin};
    }

    void append(
        const std::string &key,
        const Holder &holder,
        std::string_view role,
        std::string_view text,
        const lightmorph::Rect &frame,
        const std::string &attributes
    ) {
        elements += elements.empty() ? "[" : ",[";
        for (const auto &value : {std::string_view(key), std::string_view(holder.key), role, text}) {
            elements += quoted(value) + ',';
        }
        for (const double value :
             {frame.origin.x - holder.origin.x,
              frame.origin.y - holder.origin.y,
              frame.size.width,
              frame.size.height}) {
            elements += numberText(value) + ',';
        }
        elements += "[" + attributes + "]]";
    }

    static std::string attributes(const AccessibilityNode &node) {
        using enum AccessibilityTraits;
        std::string result;
        const auto set = [&](std::string_view name, std::string_view value) {
            result += (result.empty() ? "[" : ",[") + quoted(name) + ',' + quoted(value) + ']';
        };
        auto description = node.hint;
        if (!node.label.empty()) {
            set("aria-label", node.label);
        } else if (!node.value.empty() && !node.selection) {
            set("aria-label", node.value);
        }
        const bool selected = hasAny(node.traits, Selected);
        const std::string_view state = node.value == "mixed" ? "mixed" : node.value == "1" ? "true" : "false";
        switch (node.role) {
            case AccessibilityRole::ToggleButton:
                set("aria-pressed", state);
                break;
            case AccessibilityRole::Switch:
                set("aria-checked", state);
                break;
            case AccessibilityRole::Dialog:
                set("aria-modal", "true");
                break;
            case AccessibilityRole::Header:
                set("aria-level", "2");
                break;
            case AccessibilityRole::TextArea:
                set("aria-multiline", "true");
                break;
            case AccessibilityRole::Tab:
                set("aria-selected", selected ? "true" : "false");
                break;
            case AccessibilityRole::MenuItem:
                if (selected) {
                    set("aria-checked", "true");
                }
                break;
            case AccessibilityRole::ListItem:
                if (selected) {
                    set("aria-current", "true");
                }
                break;
            default:
                if (selected) {
                    set("aria-pressed", "true");
                }
                break;
        }
        if (node.range) {
            set("aria-valuenow", numberText(node.range->value));
            set("aria-valuemin", numberText(node.range->minimum));
            set("aria-valuemax", numberText(node.range->maximum));
            set("aria-valuetext", node.value);
        } else if (
            !node.label.empty() && !node.value.empty() && !node.selection &&
            !hasAny(node.traits, ToggleButton)
        ) {
            description = description.empty() ? node.value : node.value + ", " + description;
        }
        if (!description.empty()) {
            set("aria-description", description);
        }
        if (hasAny(node.traits, NotEnabled)) {
            set("aria-disabled", "true");
        }
        return result;
    }

    const AccessibilityTree &tree_;
    std::vector<Holder> holders_;
};
} // namespace

void AccessibilityBridge::update(WindowScene &scene, double time) {
    if (time < nextTime_) {
        // The loop stops when nothing moves.
        if (!std::exchange(pending_, true)) {
            emscripten_async_call(
                [](void *host) {
                    morphglass_canvas_wake(static_cast<int>(reinterpret_cast<intptr_t>(host)));
                },
                reinterpret_cast<void *>(static_cast<intptr_t>(host_)),
                static_cast<int>(std::ceil((nextTime_ - time) * 1000))
            );
        }
        return;
    }
    pending_ = false;
    nextTime_ = time + updateInterval;
    tree_.emplace(scene);
    std::string message =
        "[" + quoted(tree_->focus == AccessibilityTree::root ? "" : keyOf(tree_->focus)) + ",[";
    for (const auto &announcement : announcements_) {
        message += (&announcement == announcements_.data() ? "" : ",") + quoted(announcement);
    }
    message += "],[" + Message(*tree_).elements + "]]";
    if (message != message_ || !announcements_.empty()) {
        morphglass_canvas_set_accessibility(selector_.c_str(), host_, message.c_str());
        message_ = std::move(message);
    }
    announcements_.clear();
}

const AccessibilityNode *AccessibilityBridge::node(uint32_t address, uint32_t part) const {
    return tree_ ? tree_->node(address | (static_cast<uint64_t>(part) << 48)) : nullptr;
}

void AccessibilityBridge::click(uint32_t address, uint32_t part) const {
    if (const auto *target = node(address, part)) {
        target->click();
    }
}

void AccessibilityBridge::focus(uint32_t address, uint32_t part) const {
    if (const auto *target = node(address, part); target && target->canBecomeFocused) {
        target->takeFocus();
    }
}
} // namespace morphglass::detail
