//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Views/SplitView/SplitView.h"
#include "Source/Animation/ViewAnimation/Internal/ViewAnimationState.h"
#include "Morphglass/Gestures/PanGestureRecognizer/PanGestureRecognizer.h"
#include <algorithm>
#include <numeric>
#include <stdexcept>

namespace morphglass {
namespace {
constexpr double thickness = 1;
// As far as a finger or a pointer is from the line, it still takes it.
constexpr double handleThickness = 13;
} // namespace

std::shared_ptr<SplitView> SplitView::create(Axis axis, std::vector<Pane> panes) {
    if (axis != Axis::Horizontal && axis != Axis::Vertical) {
        throw std::invalid_argument("A split view goes along one axis");
    }
    if (std::ranges::any_of(panes, [](const Pane &pane) { return !pane.view; })) {
        throw std::invalid_argument("A pane needs a view");
    }
    auto view = std::make_shared<SplitView>();
    view->install(axis, std::move(panes));
    return view;
}

void SplitView::install(Axis axis, std::vector<Pane> panes) {
    axis_ = axis;
    panes_ = std::move(panes);
    for (const auto &pane : panes_) {
        pane.view->setClipsToBounds(true);
        addSubview(pane.view);
    }
    const auto self = std::static_pointer_cast<SplitView>(shared_from_this());
    for (size_t index = 1; index < panes_.size(); ++index) {
        Divider divider{std::make_shared<View>(), std::make_shared<View>()};
        divider.line->setBackgroundColor(Color::separator());
        divider.line->setUserInteractionEnabled(false);
        divider.handle->addSubview(divider.line);
        auto pan = std::make_shared<PanGestureRecognizer>();
        pan->setHysteresis(2);
        pan->addTarget(self, &SplitView::dragged);
        divider.handle->addGestureRecognizer(pan);
        addSubview(divider.handle);
        dividers_.push_back(std::move(divider));
    }
}

double SplitView::room() const {
    const auto size = detail::ViewAnimationState::finalBounds(*this).size;
    const double dividers = thickness * static_cast<double>(dividers_.size());
    return std::max(0.0, (axis_ == Axis::Horizontal ? size.width : size.height) - dividers);
}

std::vector<double> SplitView::lengths() const {
    const double room = this->room();
    std::vector<double> parts = parts_;
    if (parts.empty()) {
        // The ones without a length share what the others leave.
        double rest = room;
        size_t sharing = 0;
        for (const auto &pane : panes_) {
            rest -= pane.length.value_or(0);
            sharing += pane.length ? 0 : 1;
        }
        for (const auto &pane : panes_) {
            parts.push_back(
                std::max(pane.length.value_or(rest / static_cast<double>(std::max<size_t>(sharing, 1))), 1.0)
            );
        }
    }
    // Each takes its part, and those out of their limits take the limit first.
    std::vector<double> lengths(panes_.size());
    std::vector<bool> settled(panes_.size());
    double left = room;
    double sum = std::accumulate(parts.begin(), parts.end(), 0.0);
    for (bool changed = true; changed;) {
        changed = false;
        const double unit = sum > 0 ? left / sum : 0;
        double over = 0;
        for (size_t index = 0; index < panes_.size(); ++index) {
            if (!settled[index]) {
                const auto &pane = panes_[index];
                const double wanted = parts[index] * unit;
                lengths[index] =
                    std::max(std::min(wanted, pane.maximumLength.value_or(wanted)), pane.minimumLength);
                over += lengths[index] - wanted;
            }
        }
        for (size_t index = 0; index < panes_.size(); ++index) {
            // The limits on the side that has too much hold, and the rest is shared again.
            const double difference = lengths[index] - parts[index] * unit;
            if (!settled[index] && difference != 0 && (over == 0 || (difference > 0) == (over > 0))) {
                settled[index] = true;
                left -= lengths[index];
                sum -= parts[index];
                changed = true;
            }
        }
    }
    return lengths;
}

void SplitView::setLength(size_t pane, double length) {
    if (pane + 1 >= panes_.size()) {
        return;
    }
    auto lengths = this->lengths();
    const double both = lengths[pane] + lengths[pane + 1];
    const auto &first = panes_[pane];
    const auto &second = panes_[pane + 1];
    const double least = std::max(first.minimumLength, both - second.maximumLength.value_or(both));
    const double most = std::min(both - second.minimumLength, first.maximumLength.value_or(both));
    if (least > most) {
        return;
    }
    lengths[pane] = std::clamp(length, least, most);
    lengths[pane + 1] = both - lengths[pane];
    parts_ = std::move(lengths);
    setNeedsLayout();
}

void SplitView::dragged(PanGestureRecognizer &pan) {
    const auto found = std::ranges::find(dividers_, pan.view(), &Divider::handle);
    const auto pane = static_cast<size_t>(found - dividers_.begin());
    if (pan.state() == GestureState::Began) {
        draggedLength_ = lengths()[pane];
    }
    if (pan.state() != GestureState::Began && pan.state() != GestureState::Changed) {
        return;
    }
    const auto way = pan.translationInView(shared_from_this()).value_or(lightmorph::Point{});
    const bool reversed =
        effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    setLength(pane, draggedLength_ + (axis_ == Axis::Vertical ? way.y : reversed ? -way.x : way.x));
    if (const auto handler = handler_) {
        handler();
    }
}

void SplitView::layoutSubviews() {
    View::layoutSubviews();
    const auto size = detail::ViewAnimationState::finalBounds(*this).size;
    const auto lengths = this->lengths();
    if (parts_.empty() && room() > 0) {
        parts_ = lengths;
    }
    const bool horizontal = axis_ == Axis::Horizontal;
    const bool reversed =
        horizontal && effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    const auto frame = [&](double start, double length) {
        if (!horizontal) {
            return lightmorph::Rect{0, start, size.width, length};
        }
        return lightmorph::Rect{reversed ? size.width - start - length : start, 0, length, size.height};
    };
    double place = 0;
    for (size_t index = 0; index < panes_.size(); ++index) {
        panes_[index].view->setFrame(frame(place, lengths[index]));
        place += lengths[index];
        if (index < dividers_.size()) {
            const double around = (handleThickness - thickness) / 2;
            dividers_[index].handle->setFrame(frame(place - around, handleThickness));
            dividers_[index].line->setFrame(
                horizontal ? lightmorph::Rect{around, 0, thickness, size.height}
                           : lightmorph::Rect{0, around, size.width, thickness}
            );
            place += thickness;
        }
    }
}
} // namespace morphglass
