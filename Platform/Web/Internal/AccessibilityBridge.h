//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Source/Accessibility/AccessibilityTree.h"
#include <optional>
#include <string>
#include <vector>

namespace morphglass::detail {
// Tells the browser what the scene has with elements over the canvas that are not seen, as readers know only
// of elements, and does what they are asked for. A page cannot know whether there is a reader, so they are
// always there.
class AccessibilityBridge {
    public:
    AccessibilityBridge(std::string selector, int host) : selector_(std::move(selector)), host_(host) {}

    void announce(const std::string &announcement) {
        announcements_.push_back(announcement);
    }

    // After each layout, at `time` in seconds.
    void update(WindowScene &scene, double time);

    // `address` and `part` are an element's in the page.
    void click(uint32_t address, uint32_t part) const;

    void focus(uint32_t address, uint32_t part) const;

    private:
    const AccessibilityNode *node(uint32_t address, uint32_t part) const;

    std::string selector_;
    int host_;
    // The one the page has.
    std::optional<AccessibilityTree> tree_;
    std::string message_;
    std::vector<std::string> announcements_;
    double nextTime_ = 0;
    bool pending_ = false;
};
} // namespace morphglass::detail
