//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/View/View.h"
#include <chrono>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace morphglass {
class Timer;

// The dates at which a timeline changes.
class TimelineSchedule {
    public:
    using Date = std::chrono::system_clock::time_point;

    // Every frame, or no more often than the interval in seconds.
    static TimelineSchedule animation(double minimumInterval = 0);

    // Throws std::invalid_argument unless the interval in seconds is positive.
    static TimelineSchedule periodic(Date start, double interval);

    // When each minute begins.
    static TimelineSchedule everyMinute();

    static TimelineSchedule dates(std::vector<Date> dates);

    bool isAnimation() const {
        return kind_ == Kind::Animation;
    }

    double interval() const {
        return interval_;
    }

    // The first change after a date, or none if there are no more.
    std::optional<Date> next(Date date) const;

    private:
    enum class Kind { Animation, Periodic, Dates };

    Kind kind_ = Kind::Animation;
    double interval_ = 0;
    std::vector<Date> dates_;
};

// Updates its content at the dates of a schedule while it is in a window. Between them nothing is drawn.
class TimelineView final : public View {
    public:
    using Date = TimelineSchedule::Date;
    using Update = std::function<void(Date)>;

    // The content fills the view.
    static std::shared_ptr<TimelineView>
    create(TimelineSchedule schedule, std::shared_ptr<View> content, Update update);

    ~TimelineView() override;

    void setSchedule(TimelineSchedule schedule);

    bool isPaused() const {
        return paused_;
    }

    void setPaused(bool paused);

    const std::shared_ptr<View> &contentView() const {
        return content_;
    }

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override;

    protected:
    void layoutSubviews() override;

    void didMoveToWindow() override;

    bool advanceAnimations(double timestamp) override;

    private:
    TimelineView(TimelineSchedule schedule, std::shared_ptr<View> content, Update update);

    void stop();

    void start();

    // Shows a date and waits for the next.
    void show(Date date);

    TimelineSchedule schedule_;
    std::shared_ptr<View> content_;
    Update update_;
    std::shared_ptr<Timer> timer_;
    std::optional<double> lastFrame_;
    bool paused_ = false;
};
} // namespace morphglass
