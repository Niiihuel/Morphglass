//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Views/StackView/StackView.h"
#include "Source/Animation/ViewAnimation/Internal/ViewAnimationState.h"
#include "Morphglass/Views/Label/Label.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>

namespace morphglass {
namespace {
constexpr double unlimited = std::numeric_limits<double>::infinity();

double lengthOf(lightmorph::Size size, Axis axis) {
    return axis == Axis::Horizontal ? size.width : size.height;
}

lightmorph::Size sizeOf(double length, double breadth, Axis axis) {
    return axis == Axis::Horizontal ? lightmorph::Size{length, breadth} : lightmorph::Size{breadth, length};
}

// Baselines of a view of a given size: a label's lines', and the bottom of anything else.
std::pair<double, double> baselinesOf(const View &view, double height) {
    if (const auto *label = dynamic_cast<const Label *>(&view)) {
        // They are the label's at its present bounds, whose text is centered vertically.
        const double inset = (height - view.bounds().size.height) / 2;
        return {label->firstBaselineOffsetFromTop() + inset, label->lastBaselineOffsetFromTop() + inset};
    }
    return {height, height};
}
} // namespace

std::shared_ptr<StackView> StackView::create(const std::vector<std::shared_ptr<View>> &arrangedSubviews) {
    auto stack = std::make_shared<StackView>();
    for (const auto &view : arrangedSubviews) {
        stack->addArrangedSubview(view);
    }
    return stack;
}

void StackView::changed() {
    setNeedsLayout();
    invalidateIntrinsicContentSize();
}

void StackView::addArrangedSubview(const std::shared_ptr<View> &view) {
    std::erase(arranged_, view);
    insertArrangedSubview(view, arranged_.size());
}

void StackView::insertArrangedSubview(const std::shared_ptr<View> &view, size_t index) {
    if (!view) {
        throw std::invalid_argument("An arranged subview cannot be null");
    }
    if (view->superview().get() != this) {
        addSubview(view);
    }
    std::erase(arranged_, view);
    if (index > arranged_.size()) {
        throw std::out_of_range("Arranged subview index exceeds count");
    }
    arranged_.insert(arranged_.begin() + static_cast<std::ptrdiff_t>(index), view);
    arrangements_.try_emplace(view.get());
    changed();
}

void StackView::removeArrangedSubview(const std::shared_ptr<View> &view) {
    if (std::erase(arranged_, view) > 0) {
        arrangements_.erase(view.get());
        changed();
    }
}

void StackView::willRemoveSubview(View &view) {
    View::willRemoveSubview(view);
    removeArrangedSubview(view.shared_from_this());
}

void StackView::subviewIntrinsicContentSizeDidChange(View &view) {
    if (const auto found = arrangements_.find(&view); found != arrangements_.end()) {
        found->second.fixed.reset();
        changed();
    }
}

void StackView::setAxis(Axis axis) {
    if (axis != Axis::Horizontal && axis != Axis::Vertical) {
        throw std::invalid_argument("A stack view has one axis");
    }
    if (std::exchange(axis_, axis) != axis) {
        changed();
    }
}

void StackView::setDistribution(StackViewDistribution distribution) {
    if (std::exchange(distribution_, distribution) != distribution) {
        changed();
    }
}

void StackView::setAlignment(StackViewAlignment alignment) {
    if (std::exchange(alignment_, alignment) != alignment) {
        changed();
    }
}

void StackView::setSpacing(double spacing) {
    if (std::exchange(spacing_, spacing) != spacing) {
        changed();
    }
}

void StackView::setCustomSpacing(std::optional<double> spacing, const std::shared_ptr<View> &after) {
    const auto found = arrangements_.find(after.get());
    if (found == arrangements_.end()) {
        throw std::invalid_argument("Custom spacing follows an arranged subview");
    }
    if (std::exchange(found->second.spacingAfter, spacing) != spacing) {
        changed();
    }
}

std::optional<double> StackView::customSpacing(const std::shared_ptr<View> &after) const {
    const auto found = arrangements_.find(after.get());
    return found == arrangements_.end() ? std::nullopt : found->second.spacingAfter;
}

void StackView::setLayoutMarginsRelativeArrangement(bool relative) {
    if (std::exchange(marginsRelative_, relative) != relative) {
        changed();
    }
}

void StackView::layoutMarginsDidChange() {
    View::layoutMarginsDidChange();
    if (marginsRelative_) {
        changed();
    }
}

lightmorph::Size StackView::fittingSize(View &view, lightmorph::Size available) const {
    auto &arrangement = arrangements_[&view];
    // A plain view answers with its bounds, which the last layout may have set.
    if (arrangement.fixed && arrangement.assigned == detail::ViewAnimationState::finalBounds(view).size) {
        return *arrangement.fixed;
    }
    arrangement.fixed.reset();
    if (const auto size = view.sizeThatFits({unlimited, unlimited});
        size == view.bounds().size && view.sizeThatFits({}) == size) {
        arrangement.fixed = size;
        arrangement.assigned = size;
        return size;
    }
    return view.sizeThatFits(available);
}

std::vector<StackView::Item> StackView::arrange(std::optional<double> length, double breadth) const {
    std::vector<Item> items;
    for (const auto &view : arranged_) {
        if (view->isHidden() || view->isLeaving()) {
            continue;
        }
        const auto size = fittingSize(*view, sizeOf(unlimited, breadth, axis_));
        const auto custom = arrangements_[view.get()].spacingAfter;
        items.push_back({
            .view = view.get(),
            .length = std::max(0.0, lengthOf(size, axis_)),
            .breadth = std::max(0.0, lengthOf({size.height, size.width}, axis_)),
            .spacing = custom.value_or(spacing_),
        });
    }
    if (items.empty()) {
        return items;
    }
    items.back().spacing = 0;

    double gaps = 0;
    double natural = 0;
    double longest = 0;
    for (const auto &item : items) {
        gaps += item.spacing;
        natural += item.length;
        longest = std::max(longest, item.length);
    }

    // The distance between centers that keeps every gap at least its spacing.
    const auto centerDistance = [&] {
        double distance = 0;
        for (size_t index = 0; index + 1 < items.size(); ++index) {
            distance = std::max(
                distance, (items[index].length + items[index + 1].length) / 2 + items[index].spacing
            );
        }
        return distance;
    };

    // Takes `missing` from, or gives it to when negative, the views whose priority to keep their size is
    // lowest: the last of them first when shrinking, and the first of them when growing.
    const auto resize = [&](double missing) {
        const bool shrinks = missing > 0;
        std::vector<Item *> order;
        for (auto &item : items) {
            order.push_back(&item);
        }
        if (shrinks) {
            std::reverse(order.begin(), order.end());
        }
        std::stable_sort(order.begin(), order.end(), [&](const Item *a, const Item *b) {
            const auto priority = [&](const Item *item) {
                return shrinks ? item->view->contentCompressionResistancePriority(axis_)
                               : item->view->contentHuggingPriority(axis_);
            };
            return priority(a) < priority(b);
        });
        for (auto *item : order) {
            const double change = std::min(missing, item->length);
            item->length -= change;
            missing -= change;
            if (missing <= 0) {
                break;
            }
        }
    };

    switch (distribution_) {
        case StackViewDistribution::Fill:
            if (length) {
                resize(natural + gaps - *length);
            }
            break;
        case StackViewDistribution::FillEqually:
            for (auto &item : items) {
                item.length = length ? std::max(0.0, *length - gaps) / items.size() : longest;
            }
            break;
        case StackViewDistribution::FillProportionally:
            if (length) {
                for (auto &item : items) {
                    item.length = std::max(0.0, *length - gaps) *
                                  (natural > 0 ? item.length / natural : 1.0 / items.size());
                }
            }
            break;
        case StackViewDistribution::EqualSpacing:
            if (length && natural + gaps > *length) {
                resize(natural + gaps - *length);
            } else if (length && items.size() > 1) {
                const double extra = (*length - natural - gaps) / (items.size() - 1);
                for (size_t index = 0; index + 1 < items.size(); ++index) {
                    items[index].spacing += extra;
                }
            } else if (length) {
                items.front().length = *length;
            }
            break;
        case StackViewDistribution::EqualCentering: {
            if (length && items.size() == 1) {
                items.front().length = *length;
                break;
            }
            double distance = centerDistance();
            const auto total = [&] {
                return (items.front().length + items.back().length) / 2 + distance * (items.size() - 1);
            };
            if (length) {
                if (total() > *length) {
                    resize(natural + gaps - *length);
                    distance = centerDistance();
                }
                distance = std::max(
                    distance,
                    (*length - (items.front().length + items.back().length) / 2) / (items.size() - 1)
                );
            }
            for (size_t index = 0; index + 1 < items.size(); ++index) {
                items[index].spacing = distance - (items[index].length + items[index + 1].length) / 2;
            }
            break;
        }
    }

    double position = 0;
    for (auto &item : items) {
        item.position = position;
        position += item.length + item.spacing;
        // Text that wraps grows across the stack when its line is shorter than it asked for.
        if (length && axis_ == Axis::Horizontal) {
            item.breadth = fittingSize(*item.view, {item.length, breadth}).height;
        }
    }
    return items;
}

lightmorph::Size StackView::sizeThatFits(lightmorph::Size size) const {
    const auto margins = marginsRelative_ ? layoutMargins() : EdgeInsets{};
    const double horizontal = margins.left + margins.right;
    const double vertical = margins.top + margins.bottom;
    const lightmorph::Size room{
        std::max(0.0, size.width - horizontal), std::max(0.0, size.height - vertical)
    };
    const double available = lengthOf(room, axis_);
    const double breadth = lengthOf({room.height, room.width}, axis_);

    auto items = arrange(std::nullopt, breadth);
    double length = items.empty() ? 0 : items.back().position + items.back().length;
    if (length > available) {
        items = arrange(available, breadth);
        length = available;
    }
    double fitting = 0;
    double ascent = 0;
    double descent = 0;
    const bool baseline = axis_ == Axis::Horizontal && (alignment_ == StackViewAlignment::FirstBaseline ||
                                                        alignment_ == StackViewAlignment::LastBaseline);
    for (const auto &item : items) {
        fitting = std::max(fitting, item.breadth);
        if (baseline) {
            const auto [first, last] = baselinesOf(*item.view, item.breadth);
            const double offset = alignment_ == StackViewAlignment::FirstBaseline ? first : last;
            ascent = std::max(ascent, offset);
            descent = std::max(descent, item.breadth - offset);
        }
    }
    const auto result = sizeOf(length, baseline ? ascent + descent : std::min(fitting, breadth), axis_);
    return {result.width + horizontal, result.height + vertical};
}

void StackView::layoutSubviews() {
    View::layoutSubviews();
    // The view lays itself out during its own animations, so it goes by where they end.
    const auto bounds = detail::ViewAnimationState::finalBounds(*this);
    const auto margins = marginsRelative_ ? layoutMargins() : EdgeInsets{};
    const lightmorph::Rect area{
        bounds.origin.x + margins.left,
        bounds.origin.y + margins.top,
        std::max(0.0, bounds.size.width - margins.left - margins.right),
        std::max(0.0, bounds.size.height - margins.top - margins.bottom)
    };
    const bool horizontal = axis_ == Axis::Horizontal;
    const double room = horizontal ? area.size.height : area.size.width;
    const auto items = arrange(lengthOf(area.size, axis_), room);

    const double scale = std::max(1.0, traitCollection().displayScale);
    const auto pixel = [&](double value) { return std::round(value * scale) / scale; };
    const bool mirrored =
        effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;

    // The line the baselines share.
    double ascent = 0;
    const auto baselineOf = [&](const Item &item) {
        const auto [first, last] = baselinesOf(*item.view, item.breadth);
        return alignment_ == StackViewAlignment::FirstBaseline ? first : last;
    };
    if (horizontal &&
        (alignment_ == StackViewAlignment::FirstBaseline || alignment_ == StackViewAlignment::LastBaseline)) {
        for (const auto &item : items) {
            ascent = std::max(ascent, baselineOf(item));
        }
    }

    for (const auto &item : items) {
        double breadth = std::min(item.breadth, room);
        double offset = 0;
        switch (alignment_) {
            case StackViewAlignment::Fill:
                breadth = room;
                break;
            case StackViewAlignment::Leading:
                break;
            case StackViewAlignment::FirstBaseline:
            case StackViewAlignment::LastBaseline:
                offset = horizontal ? ascent - baselineOf(item) : 0;
                break;
            case StackViewAlignment::Center:
                offset = (room - breadth) / 2;
                break;
            case StackViewAlignment::Trailing:
                offset = room - breadth;
                break;
        }
        lightmorph::Rect frame = horizontal ? lightmorph::Rect{item.position, offset, item.length, breadth}
                                            : lightmorph::Rect{offset, item.position, breadth, item.length};
        if (mirrored) {
            frame.origin.x = area.size.width - frame.origin.x - frame.size.width;
        }
        // Edges are rounded rather than sizes, so that neighbors keep meeting.
        const double left = pixel(area.origin.x + frame.origin.x);
        const double top = pixel(area.origin.y + frame.origin.y);
        frame = {
            left,
            top,
            pixel(area.origin.x + frame.origin.x + frame.size.width) - left,
            pixel(area.origin.y + frame.origin.y + frame.size.height) - top
        };
        item.view->setFrame(frame);
        arrangements_[item.view].assigned = detail::ViewAnimationState::finalBounds(*item.view).size;
    }
}
} // namespace morphglass
