//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "UiUi/Animation/MatchedGeometry.h"
#include "Source/Animation/ViewAnimation/Internal/ViewAnimationState.h"
#include "UiUi/Application/Window.h"
#include "UiUi/Views/View/View.h"
#include <algorithm>
#include <optional>
#include <stdexcept>
#include <utility>

namespace uiui {
namespace {
struct Geometry {
    ipr::Point center;
    ipr::Size size;
};

// The place as the superview of another view has it.
std::optional<Geometry> converted(const Geometry &geometry, const View &from, const View &to) {
    const auto source = from.superview();
    const auto target = to.superview();
    const auto center = source && target ? source->convertPointToView(geometry.center, target) : std::nullopt;
    return center ? std::optional(Geometry{*center, geometry.size}) : std::nullopt;
}

Geometry shownGeometry(const View &view) {
    return {view.center(), view.bounds().size};
}

Geometry finalGeometry(const View &view) {
    return {
        detail::ViewAnimationState::finalCenter(view), detail::ViewAnimationState::finalBounds(view).size
    };
}

void place(View &view, const Geometry &geometry) {
    const auto origin = view.bounds().origin;
    view.setBounds(
        {origin.x, origin.y, std::max(0.0, geometry.size.width), std::max(0.0, geometry.size.height)}
    );
    view.setCenter(geometry.center);
}
} // namespace

std::shared_ptr<MatchedGeometry>
MatchedGeometry::create(std::vector<std::shared_ptr<View>> views, size_t shown) {
    if (shown >= views.size() || std::ranges::any_of(views, [](const auto &view) { return !view; })) {
        throw std::invalid_argument("A matched geometry needs views, and to show one of them");
    }
    return std::shared_ptr<MatchedGeometry>(new MatchedGeometry(std::move(views), shown));
}

MatchedGeometry::MatchedGeometry(std::vector<std::shared_ptr<View>> views, size_t shown)
    : views_(views.begin(), views.end()), rests_(views.size()), shown_(shown), turns_(views.size()) {
    for (size_t index = 0; index < views.size(); ++index) {
        views[index]->setHidden(index != shown);
    }
}

void MatchedGeometry::show(
    size_t index,
    const Animation &animation,
    const std::function<void()> &changes,
    std::function<void(bool)> completion
) {
    if (index >= views_.size()) {
        throw std::out_of_range("There is no such view");
    }
    const auto to = views_[index].lock();
    const auto from = views_[shown_].lock();
    if (index == shown_ || !to || !from) {
        animation.perform(changes ? changes : [] {}, std::move(completion));
        return;
    }
    const size_t left = std::exchange(shown_, index);
    ++turns_[index];
    const auto turn = ++turns_[left];
    const auto start = converted(shownGeometry(*from), *from, *to);
    if (to->isHidden()) {
        View::performWithoutAnimation([&] {
            to->setAlpha(0);
            to->setHidden(false);
        });
    }
    const auto before = shownGeometry(*to);
    // What else changes, which may give both views another place.
    animation.perform([&] {
        // One that was leaving goes back where it belongs.
        if (const auto rest = std::exchange(rests_[index], std::nullopt)) {
            place(*to, {rest->center, rest->size});
        }
        if (changes) {
            changes();
        }
        for (const auto &view : {from, to}) {
            if (const auto window = view->window()) {
                window->layoutIfNeeded();
            }
        }
    });
    const auto end = finalGeometry(*to);
    const auto rest = finalGeometry(*from);
    rests_[left] = Rest{rest.center, rest.size};
    if (start) {
        // It is seen where the other is: the animations of its place that run already add to this one.
        View::performWithoutAnimation([&] {
            place(
                *to,
                {{end.center.x + start->center.x - before.center.x,
                  end.center.y + start->center.y - before.center.y},
                 matchesSize_ ? ipr::Size{end.size.width + start->size.width - before.size.width,
                                          end.size.height + start->size.height - before.size.height}
                              : end.size}
            );
        });
    }
    animation.perform(
        [&] {
            place(*to, end);
            to->setAlpha(1);
            if (const auto target = converted(end, *to, *from)) {
                place(*from, {target->center, matchesSize_ ? target->size : rest.size});
            }
            from->setAlpha(0);
        },
        [self = shared_from_this(), left, turn, completion = std::move(completion)](bool finished) {
            const auto view = self->views_[left].lock();
            if (view && self->turns_[left] == turn) {
                View::performWithoutAnimation([&] {
                    view->setHidden(true);
                    view->setAlpha(1);
                    if (const auto rest = std::exchange(self->rests_[left], std::nullopt)) {
                        place(*view, {rest->center, rest->size});
                    }
                });
            }
            if (completion) {
                completion(finished);
            }
        }
    );
}
} // namespace uiui
