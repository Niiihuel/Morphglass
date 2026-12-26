//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace morphglass {
class Image;

// Something worth knowing about a part of the app, shown next to it until it is of no more use.
class Tip : public std::enable_shared_from_this<Tip> {
    public:
    // Pending until its rule holds, and Invalidated for good.
    enum class Status { Pending, Available, Invalidated };

    enum class InvalidationReason { ActionPerformed, Closed, DisplayCountExceeded };

    struct Action {
        std::string title;
        std::function<void(Tip &)> handler;
    };

    struct Content {
        std::string title;
        std::string message;
        // Shown in the tint color.
        std::shared_ptr<const Image> image;
        std::vector<Action> actions;
    };

    // The identifier tells the tips of an app apart, for it to remember which ones are not needed anymore.
    // Throws std::invalid_argument without one, or without a title.
    static std::shared_ptr<Tip> create(std::string identifier, Content content);

    const std::string &identifier() const {
        return identifier_;
    }

    const Content &content() const {
        return content_;
    }

    Status status() const {
        return status_;
    }

    // Whether the tip may show now. The rule is asked here and by updateStatus.
    void setRule(std::function<bool()> rule);

    // What the rule looks at changed.
    void updateStatus();

    // Shown this many times it is not shown again. Zero is no limit.
    void setMaximumDisplayCount(unsigned count) {
        maximumDisplayCount_ = count;
    }

    unsigned displayCount() const {
        return displayCount_;
    }

    // What it was about has been done, or it was closed.
    void invalidate(InvalidationReason reason);

    // Runs on every change of the status, until it is removed.
    uint64_t addStatusHandler(std::function<void(Tip &)> handler);

    void removeStatusHandler(uint64_t identifier);

    private:
    friend class TipView;

    Tip(std::string identifier, Content content);

    void setStatus(Status status);

    // A view that shows it came into sight or left.
    void displayBegan();

    void displayEnded();

    std::string identifier_;
    Content content_;
    Status status_ = Status::Available;
    std::function<bool()> rule_;
    unsigned maximumDisplayCount_ = 0;
    unsigned displayCount_ = 0;
    std::map<uint64_t, std::function<void(Tip &)>> handlers_;
    uint64_t nextHandler_ = 0;
};
} // namespace morphglass
