//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Media/MediaPlayer/MediaPlayer.h"
#include "Morphglass/Views/View/View.h"
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace morphglass::testing {
// A player whose time only moves when the test says so.
struct Media final : MediaPlayer {
    double length = 120;
    double time = 40;
    bool playing = false;
    bool waits = false;
    double fast = 1;
    double loudness = 0.8;
    bool muted = false;
    std::vector<std::string> texts;
    std::optional<size_t> text;
    std::string words;
    std::shared_ptr<const Image> picture;
    // What its pictures would be chosen for.
    double seenAt = 0;

    void update() override {
        seenAt = displayTime().value_or(0);
    }

    std::shared_ptr<const Image> frame() const override {
        return picture;
    }

    double duration() const override {
        return length;
    }

    double currentTime() const override {
        return time;
    }

    void seek(double to) override {
        time = to;
        didChange();
    }

    bool isPlaying() const override {
        return playing;
    }

    bool isWaiting() const override {
        return waits;
    }

    void play() override {
        playing = true;
        didChange();
    }

    void pause() override {
        playing = false;
        didChange();
    }

    double speed() const override {
        return fast;
    }

    void setSpeed(double speed) override {
        fast = speed;
        didChange();
    }

    double volume() const override {
        return loudness;
    }

    void setVolume(double volume) override {
        loudness = volume;
        didChange();
    }

    bool isMuted() const override {
        return muted;
    }

    void setMuted(bool mute) override {
        muted = mute;
        didChange();
    }

    std::vector<std::string> subtitles() const override {
        return texts;
    }

    std::optional<size_t> selectedSubtitles() const override {
        return text;
    }

    void selectSubtitles(std::optional<size_t> index) override {
        text = index;
        didChange();
    }

    std::string subtitleText() const override {
        return text ? words : "";
    }
};

template <typename T> std::vector<std::shared_ptr<T>> all(const std::shared_ptr<View> &view) {
    std::vector<std::shared_ptr<T>> found;
    const std::function<void(const std::shared_ptr<View> &)> visit = [&](const auto &view) {
        if (const auto match = std::dynamic_pointer_cast<T>(view)) {
            found.push_back(match);
        }
        for (const auto &subview : view->allSubviews()) {
            visit(subview);
        }
    };
    visit(view);
    return found;
}
} // namespace morphglass::testing
