//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Views/TimelineView/TimelineView.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Events/EventDispatcher.h"
#include "Morphglass/Events/Timer/Timer.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace morphglass {
namespace {
using Date = TimelineSchedule::Date;
using Seconds = std::chrono::duration<double>;

double validated(double interval) {
    if (!std::isfinite(interval) || interval < 0) {
        throw std::invalid_argument("The interval of a timeline must be finite and nonnegative");
    }
    return interval;
}
} // namespace

TimelineSchedule TimelineSchedule::animation(double minimumInterval) {
    TimelineSchedule result;
    result.interval_ = validated(minimumInterval);
    return result;
}

TimelineSchedule TimelineSchedule::periodic(Date start, double interval) {
    if (validated(interval) == 0) {
        throw std::invalid_argument("The interval of a periodic timeline must be positive");
    }
    TimelineSchedule result;
    result.kind_ = Kind::Periodic;
    result.interval_ = interval;
    result.dates_ = {start};
    return result;
}

TimelineSchedule TimelineSchedule::everyMinute() {
    // Minutes begin at the same time in every time zone.
    return periodic({}, 60);
}

TimelineSchedule TimelineSchedule::dates(std::vector<Date> dates) {
    TimelineSchedule result;
    result.kind_ = Kind::Dates;
    result.dates_ = std::move(dates);
    std::sort(result.dates_.begin(), result.dates_.end());
    return result;
}

std::optional<Date> TimelineSchedule::next(Date date) const {
    if (kind_ == Kind::Periodic) {
        const Date start = dates_.front();
        if (date < start) {
            return start;
        }
        const auto at = [&](double count) {
            return start + std::chrono::duration_cast<Date::duration>(Seconds(count * interval_));
        };
        double count = std::floor(Seconds(date - start).count() / interval_) + 1;
        // The division may leave the date itself.
        while (at(count) <= date) {
            ++count;
        }
        return at(count);
    }
    const auto found = std::upper_bound(dates_.begin(), dates_.end(), date);
    return found != dates_.end() ? std::optional(*found) : std::nullopt;
}

TimelineView::TimelineView(TimelineSchedule schedule, std::shared_ptr<View> content, Update update)
    : schedule_(std::move(schedule)), content_(std::move(content)), update_(std::move(update)) {}

TimelineView::~TimelineView() {
    stop();
}

std::shared_ptr<TimelineView>
TimelineView::create(TimelineSchedule schedule, std::shared_ptr<View> content, Update update) {
    if (!content || !update) {
        throw std::invalid_argument("A timeline needs a view and something to update");
    }
    const std::shared_ptr<TimelineView> view(
        new TimelineView(std::move(schedule), std::move(content), std::move(update))
    );
    view->addSubview(view->content_);
    view->update_(std::chrono::system_clock::now());
    return view;
}

void TimelineView::setSchedule(TimelineSchedule schedule) {
    schedule_ = std::move(schedule);
    start();
}

void TimelineView::setPaused(bool paused) {
    if (paused != paused_) {
        paused_ = paused;
        start();
    }
}

void TimelineView::stop() {
    if (timer_) {
        timer_->invalidate();
        timer_.reset();
    }
    lastFrame_.reset();
}

void TimelineView::start() {
    stop();
    if (paused_ || !window()) {
        return;
    }
    if (schedule_.isAnimation()) {
        setNeedsAnimationUpdate();
    } else {
        show(std::chrono::system_clock::now());
    }
}

void TimelineView::show(Date date) {
    update_(date);
    const auto window = this->window();
    const auto next = schedule_.next(date);
    if (paused_ || !window || !next) {
        return;
    }
    const auto weak = weak_from_this();
    timer_ = Timer::create(Seconds(*next - date).count(), false, [weak, date = *next](Timer &) {
        if (const auto self = std::static_pointer_cast<TimelineView>(weak.lock())) {
            // Late if the computer slept: what was missed is not shown.
            self->show(std::max(date, std::chrono::system_clock::now()));
        }
    });
    window->eventDispatcher()->addTimer(timer_);
}

lightmorph::Size TimelineView::sizeThatFits(lightmorph::Size size) const {
    return content_->sizeThatFits(size);
}

void TimelineView::layoutSubviews() {
    View::layoutSubviews();
    content_->setFrame({0, 0, bounds().size.width, bounds().size.height});
}

void TimelineView::didMoveToWindow() {
    View::didMoveToWindow();
    start();
}

bool TimelineView::advanceAnimations(double timestamp) {
    const bool goesOn = View::advanceAnimations(timestamp);
    if (paused_ || !window() || !schedule_.isAnimation()) {
        return goesOn;
    }
    // Half a frame early is the same frame.
    if (!lastFrame_ || timestamp - *lastFrame_ >= schedule_.interval() - 0.004) {
        lastFrame_ = timestamp;
        update_(std::chrono::system_clock::now());
    }
    return true;
}
} // namespace morphglass
