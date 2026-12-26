//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Tips/Tip.h"
#include <stdexcept>
#include <utility>

namespace morphglass {
std::shared_ptr<Tip> Tip::create(std::string identifier, Content content) {
    if (identifier.empty() || content.title.empty()) {
        throw std::invalid_argument("A tip needs an identifier and a title");
    }
    return std::shared_ptr<Tip>(new Tip(std::move(identifier), std::move(content)));
}

Tip::Tip(std::string identifier, Content content)
    : identifier_(std::move(identifier)), content_(std::move(content)) {}

void Tip::setRule(std::function<bool()> rule) {
    rule_ = std::move(rule);
    updateStatus();
}

void Tip::updateStatus() {
    if (status_ != Status::Invalidated) {
        setStatus(!rule_ || rule_() ? Status::Available : Status::Pending);
    }
}

void Tip::invalidate(InvalidationReason) {
    setStatus(Status::Invalidated);
}

void Tip::setStatus(Status status) {
    if (status_ == status) {
        return;
    }
    const auto self = shared_from_this();
    status_ = status;
    // A handler may remove itself.
    const auto handlers = handlers_;
    for (const auto &[identifier, handler] : handlers) {
        if (handlers_.contains(identifier)) {
            handler(*this);
        }
    }
}

uint64_t Tip::addStatusHandler(std::function<void(Tip &)> handler) {
    handlers_[++nextHandler_] = std::move(handler);
    return nextHandler_;
}

void Tip::removeStatusHandler(uint64_t identifier) {
    handlers_.erase(identifier);
}

void Tip::displayBegan() {
    ++displayCount_;
}

void Tip::displayEnded() {
    if (maximumDisplayCount_ != 0 && displayCount_ >= maximumDisplayCount_) {
        invalidate(InvalidationReason::DisplayCountExceeded);
    }
}
} // namespace morphglass
