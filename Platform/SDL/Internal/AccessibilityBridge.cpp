//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Platform/SDL/Internal/AccessibilityBridge.h"
#include "Source/Accessibility/AccessibilityTree.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Application/WindowScene.h"
#include <SDL3/SDL.h>
#include <accesskit.h>
#include <algorithm>
#include <cmath>
#include <mutex>
#include <ranges>
#include <string>
#include <utility>
#include <vector>

namespace morphglass::detail {
namespace {
using enum AccessibilityTraits;

#if defined(_WIN32)
constexpr bool isWindows = true;
using Adapter = accesskit_windows_subclassing_adapter;
#else
constexpr bool isWindows = false;
using Adapter = accesskit_unix_adapter;
#endif

// While something moves the tree changes at every frame, which is more than a reader can tell.
constexpr double updateInterval = 0.1;

struct Request {
    accesskit_action action;
    uint64_t node;
    std::optional<double> value;
    std::optional<accesskit_text_selection> selection;
    std::optional<std::string> text;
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

[[maybe_unused]] void deactivated(void *data) {
    auto &mailbox = *static_cast<Mailbox *>(data);
    const std::lock_guard lock(mailbox.mutex);
    mailbox.active = false;
}

void requested(accesskit_action_request *request, void *data) {
    auto &mailbox = *static_cast<Mailbox *>(data);
    Request copy{request->action, request->target_node, std::nullopt, std::nullopt, std::nullopt};
    if (const auto &[hasValue, data] = request->data; hasValue) {
        if (data.tag == ACCESSKIT_ACTION_DATA_NUMERIC_VALUE) {
            copy.value = data.numeric_value;
        } else if (data.tag == ACCESSKIT_ACTION_DATA_SET_TEXT_SELECTION) {
            copy.selection = data.set_text_selection;
        } else if (data.tag == ACCESSKIT_ACTION_DATA_VALUE && data.value) {
            copy.text = data.value;
        }
    }
    accesskit_action_request_free(request);
    const std::lock_guard lock(mailbox.mutex);
    if (mailbox.wake) {
        mailbox.requests.push_back(std::move(copy));
        mailbox.wake();
    }
}

Adapter *makeAdapter([[maybe_unused]] SDL_Window *window, Mailbox *mailbox) {
#if defined(_WIN32)
    const auto handle = static_cast<HWND>(
        SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr)
    );
    // It takes no window that shows: a reader may already have asked that one.
    // shortcut: the window of an application is read only if it is hidden when the host takes it, answer
    // WM_GETOBJECT here for the others.
    return handle && !IsWindowVisible(handle)
               ? accesskit_windows_subclassing_adapter_new(handle, &activated, mailbox, &requested, mailbox)
               : nullptr;
#else
    return accesskit_unix_adapter_new(&activated, mailbox, &requested, mailbox, &deactivated, mailbox);
#endif
}

void freeAdapter(Adapter *adapter) {
#if defined(_WIN32)
    if (adapter) {
        accesskit_windows_subclassing_adapter_free(adapter);
    }
#else
    accesskit_unix_adapter_free(adapter);
#endif
}

accesskit_rect rectOf(const lightmorph::Rect &rect) {
    return {rect.origin.x, rect.origin.y, rect.origin.x + rect.size.width, rect.origin.y + rect.size.height};
}

accesskit_role roleOf(const AccessibilityNode &node) {
    switch (node.role) {
        case AccessibilityRole::Window:
            return ACCESSKIT_ROLE_WINDOW;
        case AccessibilityRole::Group:
            return ACCESSKIT_ROLE_GROUP;
        case AccessibilityRole::Dialog:
            return ACCESSKIT_ROLE_DIALOG;
        case AccessibilityRole::List:
            return ACCESSKIT_ROLE_LIST;
        case AccessibilityRole::ListItem:
            return ACCESSKIT_ROLE_LIST_ITEM;
        case AccessibilityRole::TabBar:
            return ACCESSKIT_ROLE_TAB_LIST;
        case AccessibilityRole::Tab:
            return ACCESSKIT_ROLE_TAB;
        case AccessibilityRole::Menu:
            return ACCESSKIT_ROLE_MENU;
        case AccessibilityRole::MenuItem:
            return hasAny(node.traits, Selected) ? ACCESSKIT_ROLE_MENU_ITEM_CHECK_BOX
                                                 : ACCESSKIT_ROLE_MENU_ITEM;
        case AccessibilityRole::PasswordField:
            return ACCESSKIT_ROLE_PASSWORD_INPUT;
        case AccessibilityRole::SearchField:
            return ACCESSKIT_ROLE_SEARCH_INPUT;
        case AccessibilityRole::TextField:
            return ACCESSKIT_ROLE_TEXT_INPUT;
        case AccessibilityRole::TextArea:
            return ACCESSKIT_ROLE_MULTILINE_TEXT_INPUT;
        case AccessibilityRole::Button:
        case AccessibilityRole::ToggleButton:
            return ACCESSKIT_ROLE_BUTTON;
        case AccessibilityRole::Switch:
            return ACCESSKIT_ROLE_SWITCH;
        case AccessibilityRole::Slider:
            return ACCESSKIT_ROLE_SLIDER;
        case AccessibilityRole::Link:
            return ACCESSKIT_ROLE_LINK;
        case AccessibilityRole::Header:
            return ACCESSKIT_ROLE_HEADING;
        case AccessibilityRole::Image:
            return ACCESSKIT_ROLE_IMAGE;
        case AccessibilityRole::ProgressIndicator:
            return ACCESSKIT_ROLE_PROGRESS_INDICATOR;
        case AccessibilityRole::Text:
            return ACCESSKIT_ROLE_LABEL;
    }
    return ACCESSKIT_ROLE_UNKNOWN;
}

// Where a character of a field's text is among its runs.
struct Character {
    size_t run = 0;
    size_t index = 0;
    size_t byte = 0;
    size_t length = 0;
    // In UTF-16, as the selection.
    size_t offset = 0;

    size_t nextOffset() const {
        return offset + (length == 4 ? 2 : 1);
    }
};

// The starts of the words of a run are bytes.
constexpr size_t maximumRunLength = 255;

// Splits the text of a field in runs of characters: one for each paragraph, or more for the long ones. Calls
// `body` with each character and returns the place after the last.
// shortcut: a line that wraps is not told apart from the next, ask the layout for them if it matters.
template <typename Body> Character splitInRuns(const std::string &text, Body &&body) {
    Character character;
    while (character.byte < text.size()) {
        const auto byte = static_cast<unsigned char>(text[character.byte]);
        const size_t length = byte < 0x80 ? 1 : byte < 0xE0 ? 2 : byte < 0xF0 ? 3 : 4;
        character.length = std::min(length, text.size() - character.byte);
        body(std::as_const(character));
        character.offset = character.nextOffset();
        character.byte += character.length;
        ++character.index;
        const bool isFull = character.index == maximumRunLength && character.byte < text.size();
        if ((byte == '\n' || isFull) && character.run + 1 < AccessibilityNode::maximumParts) {
            ++character.run;
            character.index = 0;
        }
    }
    return character;
}

// In UTF-16, where the reader's position is in the field's text.
size_t offsetOf(const accesskit_text_position &position, const AccessibilityNode &field) {
    size_t result = 0;
    const auto isIn = [&](const Character &character) {
        return AccessibilityNode::part(field.identifier, character.run) == position.node;
    };
    const auto end = splitInRuns(field.value, [&](const Character &character) {
        if (isIn(character) && character.index <= position.character_index) {
            result = character.index < position.character_index ? character.nextOffset() : character.offset;
        }
    });
    return isIn(end) && end.index <= position.character_index ? end.offset : result;
}

class TextRuns {
    public:
    TextRuns(accesskit_tree_update &update, const AccessibilityNode &field, accesskit_node &fieldNode)
        : update_(update), field_(field), fieldNode_(fieldNode) {
        const std::string &text = field.value;
        bool inWord = false;
        const auto end = splitInRuns(text, [&](const Character &character) {
            if (character.run != runs_) {
                endRun(text[character.byte - 1] != '\n');
            }
            mark(character);
            const char byte = text[character.byte];
            const bool isSpace = byte == ' ' || byte == '\n' || byte == '\t';
            if (!isSpace && !inWord && lengths_.size() < maximumRunLength) {
                wordStarts_.push_back(static_cast<uint8_t>(lengths_.size()));
            }
            inWord = !isSpace;
            value_.append(text, character.byte, character.length);
            lengths_.push_back(static_cast<uint8_t>(character.length));
        });
        if (end.run != runs_) {
            endRun(false);
        }
        mark(end);
        endRun(false);
        accesskit_node_set_text_selection(&fieldNode_, {anchor_, focus_});
    }

    private:
    void mark(const Character &character) {
        const auto selection = field_.selection.value_or(TextRange{});
        const accesskit_text_position position{
            AccessibilityNode::part(field_.identifier, character.run), character.index
        };
        if (character.offset <= selection.location) {
            anchor_ = position;
        }
        if (character.offset <= selection.end()) {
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

void push(accesskit_tree_update &update, const AccessibilityNode &node) {
    const auto role = roleOf(node);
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
            // Linux's readers ask only what has a number or a text for its value, and tell the percentage.
            // Those of Windows ask all, and would say it twice.
            if (!isWindows && !node.label.empty() &&
                !(node.range &&
                  node.value == percentage(node.range->value, node.range->minimum, node.range->maximum))) {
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
        // Without the digits that come from a float, which are read aloud.
        accesskit_node_set_numeric_value(result, std::round(node.range->value * 1e5) / 1e5);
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
    // A password has other characters than those told.
    if (enabled && node.selection && !hasAny(node.traits, SecureTextEntry)) {
        accesskit_node_add_action(result, ACCESSKIT_ACTION_SET_TEXT_SELECTION);
    }
    if (takesText(node)) {
        accesskit_node_add_action(result, ACCESSKIT_ACTION_SET_VALUE);
    } else if (node.selection) {
        accesskit_node_set_read_only(result);
    }
    if (enabled && node.canBecomeFocused) {
        accesskit_node_add_action(result, ACCESSKIT_ACTION_FOCUS);
    }
    accesskit_tree_update_push_node(&update, node.identifier, result);
}

struct Snapshot {
    const AccessibilityTree &tree;
    const std::vector<std::string> &announcements;
    // How many there have been before those.
    size_t announced;
    const char *title;
    // In points.
    lightmorph::Size size;
    double scale;
};

accesskit_tree_update *makeUpdate(void *data) {
    const auto &[tree, announcements, announced, title, size, scale] = *static_cast<const Snapshot *>(data);
    auto *update = accesskit_tree_update_with_capacity_and_focus(tree.nodes.size(), tree.focus);
    auto *info = accesskit_tree_info_new(AccessibilityTree::root);
    accesskit_tree_info_set_toolkit_name(info, "Morphglass");
    accesskit_tree_update_set_tree_info(update, info);
    const auto &scene = tree.nodes.front();
    auto *window = accesskit_node_new(ACCESSKIT_ROLE_WINDOW);
    accesskit_node_set_label(window, title);
    auto children = scene.children;
    // A reader says what appears in a live region.
    for (size_t index = 0; index < announcements.size(); ++index) {
        const auto identifier = AccessibilityNode::part(
            AccessibilityTree::root, (announced + index) % AccessibilityNode::maximumParts
        );
        auto *node = accesskit_node_new(ACCESSKIT_ROLE_LABEL);
        accesskit_node_set_value(node, announcements[index].c_str());
        accesskit_node_set_live(node, ACCESSKIT_LIVE_POLITE);
        accesskit_tree_update_push_node(update, identifier, node);
        children.push_back(identifier);
    }
    accesskit_node_set_children(window, children.size(), children.data());
    // All the frames are in points.
    accesskit_node_set_transform(window, accesskit_affine_scale(scale));
    accesskit_node_set_bounds(window, {0, 0, size.width, size.height});
    accesskit_tree_update_push_node(update, AccessibilityTree::root, window);
    for (const auto &node : tree.nodes | std::views::drop(1)) {
        push(*update, node);
    }
    return update;
}
} // namespace

struct AccessibilityBridge::State {
    SDL_Window *window;
    // Never freed, as AccessKit's thread may still call it after the adapter is.
    Mailbox *mailbox = new Mailbox;
    Adapter *adapter = nullptr;
    // The one the reader knows, which its requests are about.
    std::optional<AccessibilityTree> tree;
    std::vector<std::string> announcements;
    size_t announced = 0;
    double nextTime = 0;
    bool pending = false;

    bool isActive() const {
        const std::lock_guard lock(mailbox->mutex);
        return mailbox->active;
    }

    void perform(const Request &request) const {
        const auto *node = tree ? tree->node(request.node) : nullptr;
        if (!node) {
            return;
        }
        switch (request.action) {
            case ACCESSKIT_ACTION_CLICK:
                node->click();
                break;
            case ACCESSKIT_ACTION_FOCUS:
                node->takeFocus();
                break;
            case ACCESSKIT_ACTION_INCREMENT:
                node->adjust(1);
                break;
            case ACCESSKIT_ACTION_DECREMENT:
                node->adjust(-1);
                break;
            case ACCESSKIT_ACTION_SET_VALUE:
                if (request.value) {
                    node->setValue(*request.value);
                } else if (request.text) {
                    node->setText(*request.text);
                }
                break;
            case ACCESSKIT_ACTION_SET_TEXT_SELECTION:
                if (request.selection) {
                    const size_t anchor = offsetOf(request.selection->anchor, *node);
                    const size_t focus = offsetOf(request.selection->focus, *node);
                    node->select(
                        {std::min(anchor, focus), std::max(anchor, focus) - std::min(anchor, focus)}
                    );
                }
                break;
            default:
                break;
        }
    }

    // Only X11 tells where a window is, and Windows' adapter knows.
    void updateWindowBounds() const {
#if !defined(_WIN32)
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
#endif
    }
};

AccessibilityBridge::AccessibilityBridge(SDL_Window *window, std::function<void()> wake)
    : state_(std::make_unique<State>(window)) {
    auto *mailbox = state_->mailbox;
    mailbox->wake = std::move(wake);
    state_->adapter = makeAdapter(window, mailbox);
}

AccessibilityBridge::~AccessibilityBridge() {
    {
        const std::lock_guard lock(state_->mailbox->mutex);
        state_->mailbox->wake = {};
        state_->mailbox->requests.clear();
    }
    freeAdapter(state_->adapter);
}

bool AccessibilityBridge::isActive() const {
    return state_->isActive();
}

void AccessibilityBridge::setWindowFocused([[maybe_unused]] bool focused) {
    // On Windows the adapter hears of it by itself.
#if !defined(_WIN32)
    accesskit_unix_adapter_update_window_focus_state(state_->adapter, focused);
#endif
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

void AccessibilityBridge::announce(const std::string &announcement) {
    if (state_->isActive()) {
        state_->announcements.push_back(announcement);
        state_->mailbox->wake();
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
        *state_->tree,
        state_->announcements,
        state_->announced,
        SDL_GetWindowTitle(state_->window),
        {width / scale, height / scale},
        scale
    };
#if defined(_WIN32)
    if (auto *events =
            accesskit_windows_subclassing_adapter_update_if_active(state_->adapter, &makeUpdate, &snapshot)) {
        accesskit_windows_queued_events_raise(events);
    }
#else
    accesskit_unix_adapter_update_if_active(state_->adapter, &makeUpdate, &snapshot);
#endif
    // The next one leaves them out.
    state_->pending = !state_->announcements.empty();
    state_->announced += state_->announcements.size();
    state_->announcements.clear();
}

std::optional<double> AccessibilityBridge::nextUpdate() const {
    return state_->pending ? std::optional(state_->nextTime) : std::nullopt;
}
} // namespace morphglass::detail
