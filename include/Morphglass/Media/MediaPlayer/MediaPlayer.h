//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Images/Image.h"
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace morphglass {
// What plays a video or a song, whoever decodes it: the views that show and control it only need this. Its
// functions are called on the thread of the interface.
class MediaPlayer {
    public:
    // Opens a file or an address with what the platform plays videos with. It is in the platform's library:
    // Morphglass::AppKit, UIKit, Android or Web, or Morphglass::FFmpeg on the desktop. Until it is open it
    // has no duration, and it never has one if it cannot be.
    static std::shared_ptr<MediaPlayer> open(std::string source);

    MediaPlayer() = default;

    virtual ~MediaPlayer();

    MediaPlayer(const MediaPlayer &) = delete;
    MediaPlayer &operator=(const MediaPlayer &) = delete;

    // In seconds: zero until it is known, and infinite for what is live.
    virtual double duration() const = 0;

    virtual double currentTime() const = 0;

    virtual void seek(double time) = 0;

    virtual bool isPlaying() const = 0;

    virtual void play() = 0;

    virtual void pause() = 0;

    // How fast it plays, whether it does now or not.
    virtual double speed() const = 0;

    virtual void setSpeed(double speed) = 0;

    // Whether it goes on from its beginning when it reaches its end, instead of stopping there.
    bool isRepeating() const {
        return repeating_;
    }

    // One of your own that has an end asks isRepeating() there.
    virtual void setRepeating(bool repeating);

    // From 0 to 1.
    virtual double volume() const = 0;

    virtual void setVolume(double volume) = 0;

    virtual bool isMuted() const = 0;

    virtual void setMuted(bool muted) = 0;

    // The picture of now; null for what only sounds.
    virtual std::shared_ptr<const Image> frame() const {
        return nullptr;
    }

    // Whether it stopped to load.
    virtual bool isWaiting() const {
        return false;
    }

    // Why it does not play; empty while it does.
    virtual std::string error() const {
        return {};
    }

    // Called before each frame of a view that shows it: the moment to say what happened on other threads.
    virtual void update() {}

    // When what the next update() leaves will be seen, on the clock of the host's frames: a picture chosen
    // for the time update() is called at trembles with it. A view that shows the player says it before each
    // one.
    void setDisplayTime(double time) {
        displayTime_ = time;
    }

    // The names of the subtitles it has, and the text of the chosen ones for now.
    virtual std::vector<std::string> subtitles() const {
        return {};
    }

    virtual std::optional<size_t> selectedSubtitles() const {
        return std::nullopt;
    }

    virtual void selectSubtitles(std::optional<size_t>) {}

    virtual std::string subtitleText() const {
        return {};
    }

    // The names of the languages it speaks.
    virtual std::vector<std::string> audioTracks() const {
        return {};
    }

    virtual size_t selectedAudioTrack() const {
        return 0;
    }

    virtual void selectAudioTrack(size_t) {}

    // Calls `changed` when anything but the time does, while `owner` lives. An owner has one: another takes
    // its place, as when a view comes back to a player that it had.
    void addObserver(const std::shared_ptr<void> &owner, std::function<void()> changed);

    protected:
    void didChange();

    std::optional<double> displayTime() const {
        return displayTime_;
    }

    private:
    bool repeating_ = false;
    std::optional<double> displayTime_;
    std::vector<std::pair<std::weak_ptr<void>, std::function<void()>>> observers_;
};
} // namespace morphglass
