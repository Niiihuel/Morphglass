//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Platform/SDL/Internal/AccessibilityBridge.h"
#include "Source/Accessibility/AccessibilityTree.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Application/WindowScene.h"
#include "Morphglass/Views/CollectionView/CollectionViewCell.h"
#include "Morphglass/Views/TextView/TextView.h"
#include <SDL3/SDL.h>
#include <accesskit.h>
#include <algorithm>
#include <mutex>
#include <ranges>
#include <string>
#include <utility>
#include <vector>

namespace morphglass::detail {
namespace {
using enum AccessibilityTraits;

// While something moves the tree changes at every frame, which is more than a reader can tell.
constexpr double updateInterval = 0.1;

struct Request {
    accesskit_action action;
    uint64_t node;
    std::optional<double> value;
};

// What AccessKit's thread shares with this one.
struct Mailbox {
    std::mutex mutex;
    // Whether an assistive technology listens.
    bool active = false;
    std::vector<Request> requests;
    // Empty once the bridge is gone.
    std::function<void()> wake;
};

accesskit_tree_update *activated(void *data) {
    auto &mailbox = *static_cast<Mailbox *>(data);
    const std::lock_guard lock(mailbox.mutex);
    mailbox.active = true;
    if (mailbox.wake) {
        mailbox.wake();
    }
    // The views belong to the UI thread, which sends the tree.
    return nullptr;
}

void deactivated(void *data) {
    auto &mailbox = *static_cast<Mailbox *>(data);
    const std::lock_guard lock(mailbox.mutex);
    mailbox.active = false;
}

void requested(accesskit_action_request *request, void *data) {
    auto &mailbox = *static_cast<Mailbox *>(data);
    Request copy{request->action, request->target_node, std::nullopt};
    if (request->data.has_value && request->data.value.tag == ACCESSKIT_ACTION_DATA_NUMERIC_VALUE) {
        copy.value = request->data.value.numeric_value;
    }
    accesskit_action_request_free(request);
    const std::lock_guard lock(mailbox.mutex);
    if (mailbox.wake) {
        mailbox.requests.push_back(copy);
        mailbox.wake();
    }
}

accesskit_rect rectOf(const lightmorph::Rect &rect) {
    return {rect.origin.x, rect.origin.y, rect.origin.x + rect.size.width, rect.origin.y + rect.size.height};
}

bool isMenuItem(const AccessibilityNode &node, const AccessibilityNode &parent) {
    return node.activate && parent.container == AccessibilityContainerType::Menu;
}

accesskit_role roleOf(const AccessibilityNode &node, const AccessibilityNode &parent) {
    if (!node.isElement) {
        switch (node.container) {
            case AccessibilityContainerType::List:
                return ACCESSKIT_ROLE_LIST;
            case AccessibilityContainerType::TabBar:
                return ACCESSKIT_ROLE_TAB_LIST;
            case AccessibilityContainerType::Menu:
                return ACCESSKIT_ROLE_MENU;
            case AccessibilityContainerType::None:
                return node.isDialog ? ACCESSKIT_ROLE_DIALOG : ACCESSKIT_ROLE_GROUP;
        }
    }
    if (node.activate && parent.container == AccessibilityContainerType::TabBar) {
        return ACCESSKIT_ROLE_TAB;
    }
    if (isMenuItem(node, parent)) {
        return hasAny(node.traits, Selected) ? ACCESSKIT_ROLE_MENU_ITEM_CHECK_BOX : ACCESSKIT_ROLE_MENU_ITEM;
    }
    const auto view = node.view.lock();
    if (hasAny(node.traits, SecureTextEntry)) {
        return ACCESSKIT_ROLE_PASSWORD_INPUT;
    }
    if (hasAny(node.traits, SearchField)) {
        return ACCESSKIT_ROLE_SEARCH_INPUT;
    }
    if (hasAny(node.traits, TextEntry)) {
        return dynamic_cast<const TextView *>(view.get()) ? ACCESSKIT_ROLE_MULTILINE_TEXT_INPUT
                                                          : ACCESSKIT_ROLE_TEXT_INPUT;
    }
    if (hasAny(node.traits, ToggleButton)) {
        return hasAny(node.traits, Button) ? ACCESSKIT_ROLE_BUTTON : ACCESSKIT_ROLE_SWITCH;
    }
    if (hasAny(node.traits, Adjustable)) {
        return ACCESSKIT_ROLE_SLIDER;
    }
    if (hasAny(node.traits, Link)) {
        return ACCESSKIT_ROLE_LINK;
    }
    if (dynamic_cast<const CollectionViewCell *>(view.get())) {
        return ACCESSKIT_ROLE_LIST_ITEM;
    }
    if (hasAny(node.traits, Button)) {
        return ACCESSKIT_ROLE_BUTTON;
    }
    if (hasAny(node.traits, Header)) {
        return ACCESSKIT_ROLE_HEADING;
    }
    if (hasAny(node.traits, Image)) {
        return ACCESSKIT_ROLE_IMAGE;
    }
    return node.range ? ACCESSKIT_ROLE_PROGRESS_INDICATOR : ACCESSKIT_ROLE_LABEL;
}

// The text of a field in runs of characters: one for each paragraph, or more for the long ones.
// shortcut: a line that wraps is not told apart from the next, ask the layout for them if it matters.
class TextRuns {
    public:
    TextRuns(accesskit_tree_update &update, const AccessibilityNode &field, accesskit_node &fieldNode)
        : update_(update), field_(field), fieldNode_(fieldNode) {
        const auto selection = field.selection.value_or(TextRange{});
        const std::string &text = field.value;
        size_t offset = 0;
        bool inWord = false;
        for (size_t at = 0; at < text.size();) {
            if (lengths_.size() == maximumLength && runs_ + 1 < AccessibilityNode::maximumParts) {
                endRun(true);
            }
            const auto byte = static_cast<unsigned char>(text[at]);
            const size_t length = std::min<size_t>(
                byte < 0x80   ? 1
                : byte < 0xE0 ? 2
                : byte < 0xF0 ? 3
                              : 4,
                text.size() - at
            );
            mark(selection, offset);
            const bool isSpace = byte == ' ' || byte == '\n' || byte == '\t';
            if (!isSpace && !inWord && lengths_.size() < maximumLength) {
                wordStarts_.push_back(static_cast<uint8_t>(lengths_.size()));
            }
            inWord = !isSpace;
            value_.append(text, at, length);
            lengths_.push_back(static_cast<uint8_t>(length));
            offset += length == 4 ? 2 : 1;
            at += length;
            if (byte == '\n' && runs_ + 1 < AccessibilityNode::maximumParts) {
                endRun(false);
            }
        }
        mark(selection, offset);
        endRun(false);
        accesskit_node_set_text_selection(&fieldNode_, {anchor_, focus_});
    }

    private:
    // The starts of the words are bytes.
    static constexpr size_t maximumLength = 255;

    void mark(const TextRange &selection, size_t offset) {
        const accesskit_text_position position{
            AccessibilityNode::part(field_.identifier, runs_), lengths_.size()
        };
        if (offset <= selection.location) {
            anchor_ = position;
        }
        if (offset <= selection.location + selection.length) {
            focus_ = position;
        }
    }

    void endRun(bool continues) {
        const auto identifier = AccessibilityNode::part(field_.identifier, runs_);
        auto *node = accesskit_node_new(ACCESSKIT_ROLE_TEXT_RUN);
        accesskit_node_set_value(node, value_.c_str());
        accesskit_node_set_character_lengths(node, lengths_.size(), lengths_.data());
        accesskit_node_set_word_starts(node, wordStarts_.size(), wordStarts_.data());
        accesskit_node_set_text_direction(node, ACCESSKIT_TEXT_DIRECTION_LEFT_TO_RIGHT);
        if (field_.frame) {
            accesskit_node_set_bounds(node, rectOf(*field_.frame));
        }
        if (continued_) {
            accesskit_node_set_previous_on_line(node, AccessibilityNode::part(field_.identifier, runs_ - 1));
        }
        if (continues) {
            accesskit_node_set_next_on_line(node, AccessibilityNode::part(field_.identifier, runs_ + 1));
        }
        accesskit_tree_update_push_node(&update_, identifier, node);
        accesskit_node_push_child(&fieldNode_, identifier);
        continued_ = continues;
        value_.clear();
        lengths_.clear();
        wordStarts_.clear();
        ++runs_;
    }

    accesskit_tree_update &update_;
    const AccessibilityNode &field_;
    accesskit_node &fieldNode_;
    accesskit_text_position anchor_{};
    accesskit_text_position focus_{};
    size_t runs_ = 0;
    bool continued_ = false;
    std::string value_;
    std::vector<uint8_t> lengths_;
    std::vector<uint8_t> wordStarts_;
};

void push(accesskit_tree_update &update, const AccessibilityNode &node, const AccessibilityNode &parent) {
    const auto role = roleOf(node, parent);
    auto *result = accesskit_node_new(role);
    if (node.frame) {
        accesskit_node_set_bounds(result, rectOf(*node.frame));
    }
    accesskit_node_set_children(result, node.children.size(), node.children.data());
    auto description = node.hint;
    if (role == ACCESSKIT_ROLE_LABEL) {
        // The text of a label is its value.
        const auto separator = node.label.empty() || node.value.empty() ? "" : ", ";
        accesskit_node_set_value(result, (node.label + separator + node.value).c_str());
    } else {
        // Without a name, such as a wheel, its value tells more than nothing.
        if (const auto &name = node.label.empty() && !node.selection ? node.value : node.label;
            !name.empty()) {
            accesskit_node_set_label(result, name.c_str());
        }
        if (node.selection) {
            TextRuns(update, node, *result);
        } else if (hasAny(node.traits, ToggleButton)) {
            accesskit_node_set_toggled(
                result,
                node.value == "mixed" ? ACCESSKIT_TOGGLED_MIXED
                : node.value == "1"   ? ACCESSKIT_TOGGLED_TRUE
                                      : ACCESSKIT_TOGGLED_FALSE
            );
        } else if (!node.value.empty()) {
            accesskit_node_set_value(result, node.value.c_str());
            // Linux's readers ask only what has a number or a text for its value.
            if (!node.label.empty()) {
                description = description.empty() ? node.value : node.value + ", " + description;
            }
        }
    }
    if (!description.empty()) {
        accesskit_node_set_description(result, description.c_str());
    }
    const bool selected = hasAny(node.traits, Selected);
    if (role == ACCESSKIT_ROLE_MENU_ITEM_CHECK_BOX) {
        accesskit_node_set_toggled(result, ACCESSKIT_TOGGLED_TRUE);
    } else if (selected && role == ACCESSKIT_ROLE_BUTTON) {
        // Linux's readers do not tell that a button is selected, but that it is pressed.
        accesskit_node_set_toggled(result, ACCESSKIT_TOGGLED_TRUE);
    } else if (selected || role == ACCESSKIT_ROLE_TAB) {
        accesskit_node_set_selected(result, selected);
    }
    if (node.isDialog) {
        accesskit_node_set_modal(result);
    }
    const bool enabled = !hasAny(node.traits, NotEnabled);
    if (!enabled) {
        accesskit_node_set_disabled(result);
    }
    if (node.range) {
        accesskit_node_set_numeric_value(result, node.range->value);
        accesskit_node_set_min_numeric_value(result, node.range->minimum);
        accesskit_node_set_max_numeric_value(result, node.range->maximum);
        accesskit_node_set_numeric_value_step(result, node.range->step);
        if (enabled && hasAny(node.traits, Adjustable)) {
            accesskit_node_add_action(result, ACCESSKIT_ACTION_SET_VALUE);
            accesskit_node_add_action(result, ACCESSKIT_ACTION_INCREMENT);
            accesskit_node_add_action(result, ACCESSKIT_ACTION_DECREMENT);
        }
    } else if (enabled && node.isElement && isOperable(node.traits)) {
        accesskit_node_add_action(result, ACCESSKIT_ACTION_CLICK);
    }
    if (enabled && node.canBecomeFocused) {
        accesskit_node_add_action(result, ACCESSKIT_ACTION_FOCUS);
    }
    accesskit_tree_update_push_node(&update, node.identifier, result);
}

struct Snapshot {
    const AccessibilityTree &tree;
    const char *title;
    // In points.
    lightmorph::Size size;
    double scale;
};

accesskit_tree_update *makeUpdate(void *data) {
    const auto &[tree, title, size, scale] = *static_cast<const Snapshot *>(data);
    auto *update = accesskit_tree_update_with_capacity_and_focus(tree.nodes.size(), tree.focus);
    auto *info = accesskit_tree_info_new(AccessibilityTree::root);
    accesskit_tree_info_set_toolkit_name(info, "Morphglass");
    accesskit_tree_update_set_tree_info(update, info);
    const auto &scene = tree.nodes.front();
    auto *window = accesskit_node_new(ACCESSKIT_ROLE_WINDOW);
    accesskit_node_set_label(window, title);
    accesskit_node_set_children(window, scene.children.size(), scene.children.data());
    // All the frames are in points.
    accesskit_node_set_transform(window, accesskit_affine_scale(scale));
    accesskit_node_set_bounds(window, {0, 0, size.width, size.height});
    accesskit_tree_update_push_node(update, AccessibilityTree::root, window);
    for (const auto &node : tree.nodes | std::views::drop(1)) {
        push(*update, node, tree.nodes[node.parent]);
    }
    return update;
}
} // namespace

struct AccessibilityBridge::State {
    SDL_Window *window;
    // Never freed, as AccessKit's thread may still call it after the adapter is.
    Mailbox *mailbox = new Mailbox;
    accesskit_unix_adapter *adapter = nullptr;
    // The one the reader knows, which its requests are about.
    std::optional<AccessibilityTree> tree;
    double nextTime = 0;
    bool pending = false;

    bool isActive() const {
        const std::lock_guard lock(mailbox->mutex);
        return mailbox->active;
    }

    void perform(const Request &request) const {
        const auto *node = tree ? tree->node(request.node) : nullptr;
        const auto view = node ? node->view.lock() : nullptr;
        if (!view) {
            return;
        }
        switch (request.action) {
            case ACCESSKIT_ACTION_CLICK:
                if (node->activate) {
                    node->activate();
                } else {
                    view->accessibilityActivate();
                }
                break;
            case ACCESSKIT_ACTION_FOCUS:
                if (const auto host = view->window(); host && !host->focusSystem().focus(view)) {
                    view->becomeFirstResponder();
                }
                break;
            case ACCESSKIT_ACTION_SET_VALUE:
            case ACCESSKIT_ACTION_INCREMENT:
            case ACCESSKIT_ACTION_DECREMENT: {
                const auto range = view->accessibilityRange();
                if (!range || !hasAny(view->accessibilityTraits(), Adjustable) ||
                    hasAny(view->accessibilityTraits(), NotEnabled)) {
                    break;
                }
                if (request.action != ACCESSKIT_ACTION_SET_VALUE) {
                    const double step =
                        request.action == ACCESSKIT_ACTION_INCREMENT ? range->step : -range->step;
                    view->adjustAccessibilityValue(range->value + step);
                } else if (request.value) {
                    view->adjustAccessibilityValue(
                        std::clamp(*request.value, range->minimum, range->maximum)
                    );
                }
                break;
            }
            default:
                break;
        }
    }

    // Only X11 tells where a window is.
    void updateWindowBounds() const {
        int x = 0;
        int y = 0;
        int width = 0;
        int height = 0;
        if (SDL_strcmp(SDL_GetCurrentVideoDriver(), "x11") != 0 || !SDL_GetWindowPosition(window, &x, &y) ||
            !SDL_GetWindowSizeInPixels(window, &width, &height)) {
            return;
        }
        int top = 0;
        int left = 0;
        int bottom = 0;
        int right = 0;
        SDL_GetWindowBordersSize(window, &top, &left, &bottom, &right);
        const accesskit_rect inner{double(x), double(y), double(x + width), double(y + height)};
        const accesskit_rect outer{inner.x0 - left, inner.y0 - top, inner.x1 + right, inner.y1 + bottom};
        accesskit_unix_adapter_set_root_window_bounds(adapter, outer, inner);
    }
};

AccessibilityBridge::AccessibilityBridge(SDL_Window *window, std::function<void()> wake)
    : state_(std::make_unique<State>(window)) {
    auto *mailbox = state_->mailbox;
    mailbox->wake = std::move(wake);
    state_->adapter =
        accesskit_unix_adapter_new(&activated, mailbox, &requested, mailbox, &deactivated, mailbox);
}

AccessibilityBridge::~AccessibilityBridge() {
    {
        const std::lock_guard lock(state_->mailbox->mutex);
        state_->mailbox->wake = {};
        state_->mailbox->requests.clear();
    }
    accesskit_unix_adapter_free(state_->adapter);
}

void AccessibilityBridge::setWindowFocused(bool focused) {
    accesskit_unix_adapter_update_window_focus_state(state_->adapter, focused);
}

bool AccessibilityBridge::hasRequests() const {
    const std::lock_guard lock(state_->mailbox->mutex);
    return !state_->mailbox->requests.empty();
}

void AccessibilityBridge::performActions() {
    std::vector<Request> requests;
    {
        const std::lock_guard lock(state_->mailbox->mutex);
        requests.swap(state_->mailbox->requests);
    }
    for (const auto &request : requests) {
        state_->perform(request);
    }
}

void AccessibilityBridge::update(WindowScene &scene, double scale, double time) {
    if (!state_->isActive()) {
        state_->tree.reset();
        state_->pending = false;
        return;
    }
    state_->pending = time < state_->nextTime;
    if (state_->pending) {
        return;
    }
    state_->nextTime = time + updateInterval;
    state_->tree.emplace(scene);
    state_->updateWindowBounds();
    int width = 0;
    int height = 0;
    SDL_GetWindowSizeInPixels(state_->window, &width, &height);
    Snapshot snapshot{
        *state_->tree, SDL_GetWindowTitle(state_->window), {width / scale, height / scale}, scale
    };
    accesskit_unix_adapter_update_if_active(state_->adapter, &makeUpdate, &snapshot);
}

std::optional<double> AccessibilityBridge::nextUpdate() const {
    return state_->pending ? std::optional(state_->nextTime) : std::nullopt;
}
} // namespace morphglass::detail
