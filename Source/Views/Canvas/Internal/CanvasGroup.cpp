//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Views/Canvas/Internal/CanvasGroup.h"
#include <utility>

namespace morphglass::detail {
void CanvasGroup::remove(Entry &entry) {
    if (auto *path = std::get_if<PathDrawing>(&entry)) {
        path->remove();
    } else if (const auto *content = std::get_if<Content>(&entry); content && content->layer) {
        content->layer->removeFromSuperlayer();
    } else if (const auto *box = std::get_if<Box>(&entry); box && box->layer) {
        box->layer->removeFromSuperlayer();
    } else if (const auto *nested = std::get_if<Nested>(&entry); nested && nested->group) {
        nested->group->layer()->removeFromSuperlayer();
    }
}

template <typename T> T &CanvasGroup::next() {
    const size_t index = used_++;
    if (index == entries_.size()) {
        entries_.emplace_back(T());
    } else if (!std::holds_alternative<T>(entries_[index])) {
        remove(entries_[index]);
        entries_[index] = T();
    }
    return std::get<T>(entries_[index]);
}

void CanvasGroup::end() {
    for (size_t index = used_; index < entries_.size(); ++index) {
        remove(entries_[index]);
    }
    entries_.resize(used_);
    for (auto &entry : entries_) {
        if (const auto *nested = std::get_if<Nested>(&entry)) {
            nested->group->end();
        }
    }
}

PathDrawing &CanvasGroup::path() {
    return next<PathDrawing>();
}

CanvasGroup::Content &CanvasGroup::content() {
    auto &content = next<Content>();
    if (!content.layer) {
        content.layer = std::make_shared<lightmorph::Layer>();
        layer_->insertSublayer(content.layer, index());
    }
    return content;
}

lightmorph::Layer &CanvasGroup::box() {
    auto &box = next<Box>();
    if (!box.layer) {
        box.layer = std::make_shared<lightmorph::Layer>();
        layer_->insertSublayer(box.layer, index());
    }
    return *box.layer;
}

CanvasGroup &CanvasGroup::nested(lightmorph::Size size) {
    auto &nested = next<Nested>();
    if (!nested.group) {
        nested.group = std::make_unique<CanvasGroup>(std::make_shared<lightmorph::Layer>());
        layer_->insertSublayer(nested.group->layer(), index());
    }
    if (nested.mask) {
        nested.group->layer()->setMask(nullptr);
        nested.mask.reset();
    }
    nested.clip = 0;
    nested.group->layer()->setBounds({0, 0, size.width, size.height});
    nested.group->begin();
    return *nested.group;
}

CanvasGroup &CanvasGroup::clipped(
    size_t clip, const lightmorph::Path &path, lightmorph::path::FillRule rule, lightmorph::Size size
) {
    if (used_ > 0) {
        if (const auto *last = std::get_if<Nested>(&entries_[used_ - 1]); last && last->clip == clip) {
            return *last->group;
        }
    }
    auto &group = nested(size);
    auto &entry = std::get<Nested>(entries_[used_ - 1]);
    entry.clip = clip;
    entry.mask = std::make_shared<lightmorph::ShapeLayer>();
    entry.mask->setBounds({0, 0, size.width, size.height});
    entry.mask->setPosition({size.width / 2, size.height / 2});
    entry.mask->setFillRule(rule);
    entry.mask->setPath(path.data());
    group.layer()->setMask(entry.mask);
    group.layer()->setPosition({size.width / 2, size.height / 2});
    return group;
}
} // namespace morphglass::detail
