//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Media/MediaPlayer/MediaPlayer.h"
#include <algorithm>
#include <chrono>

// Something that plays as far as its clock goes: it is neither seen nor heard.
class DemoPlayer : public morphglass::MediaPlayer {
    public:
    explicit DemoPlayer(double duration, double time = 0) : duration_(duration), time_(time) {}

    double duration() const override {
        return duration_;
    }

    double currentTime() const override {
        const std::chrono::duration<double> passed = std::chrono::steady_clock::now() - since_;
        return std::min(duration(), time_ + (playing_ ? passed.count() * speed_ : 0));
    }

    void seek(double time) override {
        time_ = std::clamp(time, 0.0, duration());
        since_ = std::chrono::steady_clock::now();
        didChange();
    }

    bool isPlaying() const override {
        return playing_ && currentTime() < duration();
    }

    void play() override {
        hold();
        playing_ = true;
        didChange();
    }

    void pause() override {
        hold();
        playing_ = false;
        didChange();
    }

    double speed() const override {
        return speed_;
    }

    void setSpeed(double speed) override {
        hold();
        speed_ = speed;
        didChange();
    }

    double volume() const override {
        return volume_;
    }

    void setVolume(double volume) override {
        volume_ = volume;
        didChange();
    }

    bool isMuted() const override {
        return muted_;
    }

    void setMuted(bool muted) override {
        muted_ = muted;
        didChange();
    }

    private:
    // The time goes on from here with what changes.
    void hold() {
        time_ = currentTime();
        since_ = std::chrono::steady_clock::now();
    }

    double duration_;
    double time_;
    double speed_ = 1;
    double volume_ = 0.8;
    bool playing_ = false;
    bool muted_ = false;
    std::chrono::steady_clock::time_point since_ = std::chrono::steady_clock::now();
};
