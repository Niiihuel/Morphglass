//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Media/MediaPlayer/MediaPlayer.h"
#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace morphglass {
// Plays a file or an address with FFmpeg, and its sound through SDL. It is opened and decoded on a thread of
// its own: until it is open it has no duration, and it never has one if it cannot be.
class FFmpegPlayer final : public MediaPlayer {
    public:
    static std::shared_ptr<FFmpegPlayer> open(std::string source);

    ~FFmpegPlayer() override;

    std::string error() const override;

    double duration() const override;

    double currentTime() const override;

    void seek(double time) override;

    bool isPlaying() const override;

    void play() override;

    void pause() override;

    double speed() const override;

    void setSpeed(double speed) override;

    double volume() const override;

    void setVolume(double volume) override;

    bool isMuted() const override;

    void setMuted(bool muted) override;

    std::shared_ptr<const Image> frame() const override;

    bool isWaiting() const override;

    void update() override;

    std::vector<std::string> subtitles() const override;

    std::optional<size_t> selectedSubtitles() const override;

    void selectSubtitles(std::optional<size_t> index) override;

    std::string subtitleText() const override;

    std::vector<std::string> audioTracks() const override;

    size_t selectedAudioTrack() const override;

    void selectAudioTrack(size_t index) override;

    private:
    struct Decoder;

    explicit FFmpegPlayer(std::string source);

    void hold();

    void ask(double time, std::optional<size_t> track = std::nullopt);

    void updateSound();

    std::unique_ptr<Decoder> decoder_;
    std::shared_ptr<const Image> frame_;
    // The time it had at a moment, from which it goes on while it plays.
    double time_ = 0;
    std::chrono::steady_clock::time_point since_ = std::chrono::steady_clock::now();
    // The last `update`, which a window that is hidden does not ask for.
    std::chrono::steady_clock::time_point updated_ = std::chrono::steady_clock::now();
    // How far the sound is from it, on average.
    double apart_ = 0;
    // The last place it was asked to go to, and the last one a picture was shown of.
    uint64_t asked_ = 0;
    uint64_t seen_ = 0;
    bool waiting_ = false;
    std::optional<double> late_;
    bool open_ = false;
    bool seenInWindow_ = false;
    bool playing_ = false;
    double speed_ = 1;
    double volume_ = 1;
    bool muted_ = false;
    std::optional<size_t> subtitles_;
};
} // namespace morphglass
