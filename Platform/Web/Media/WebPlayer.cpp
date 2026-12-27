//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Images/Image.h"
#include "Morphglass/Media/MediaPlayer/MediaPlayer.h"
#include "Scene/ImageContent.h"
#include "Scene/VideoFrame.h"
#include <emscripten/emscripten.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <utility>

// The browser plays the video in an element that is not in the page, and Morphglass draws its pictures. What
// happens to the element comes through the exported function below. A browser only lets a page sound after
// the person uses it: play() from a tap does, and one it refuses is seen as a pause.

extern "C" {
EMSCRIPTEN_KEEPALIVE void morphglass_video_changed(int video);
}

// clang-format off
EM_JS(int, morphglass_video_open, (const char *text), {
    var source = UTF8ToString(text);
    var videos = globalThis.morphglassVideos || (globalThis.morphglassVideos = []);
    var element = document.createElement("video");
    var video = {element: element, context: null, fresh: false, whole: false, loading: false, address: ""};
    var id = videos.push(video) - 1;
    // Where the engine takes its pictures from.
    (globalThis["lightmorphVideos"] || (globalThis["lightmorphVideos"] = []))[id] = element;
    var changed = function() {
        if (videos[id]) {
            _morphglass_video_changed(id);
        }
    };
    var show = function() {
        video.fresh = true;
        // While it plays, each frame of the page asks.
        if (element.paused) {
            changed();
        }
    };
    // A browser goes to another place only if the server delivers parts of the file, and Safari plays nothing
    // without them. Then it takes the file whole.
    // shortcut: the file stays in memory. A long video needs a server that delivers parts.
    var takeWhole = function() {
        video.whole = video.loading = true;
        fetch(source).then(function(answer) {
            return answer.ok ? answer.blob() : Promise.reject(answer.status);
        }).then(function(file) {
            video.loading = false;
            if (videos[id]) {
                var time = element.currentTime;
                var plays = !element.paused;
                video.address = URL.createObjectURL(file);
                element.src = video.address;
                element.currentTime = time;
                if (plays) {
                    element.play().catch(function() {});
                }
            }
        }).catch(function() {
            video.loading = false;
            changed();
        });
    };
    element.addEventListener("loadedmetadata", function() {
        var places = element.seekable;
        if (!video.whole && element.duration > 0 && element.duration < Infinity && !(places.length && places.end(0) > 0)) {
            takeWhole();
        }
    });
    element.addEventListener("error", function() {
        if (!video.whole && element.error && element.error.code == 4) {
            takeWhole();
        }
    });
    ["loadedmetadata", "durationchange", "play", "playing", "pause", "waiting", "seeking", "ended", "error"].forEach(function(name) {
        element.addEventListener(name, changed);
    });
    ["loadeddata", "seeked"].forEach(function(name) {
        element.addEventListener(name, show);
    });
    if (element["requestVideoFrameCallback"]) {
        var next = function() {
            if (videos[id]) {
                show();
                element["requestVideoFrameCallback"](next);
            }
        };
        element["requestVideoFrameCallback"](next);
    } else {
        element.addEventListener("timeupdate", show);
    }
    // Without the permission of another site its pictures cannot be read.
    element.crossOrigin = "anonymous";
    element.playsInline = true;
    element.preload = "auto";
    element.src = source;
    return id;
});

EM_JS(void, morphglass_video_close, (int id), {
    var video = globalThis.morphglassVideos[id];
    var element = video.element;
    globalThis.morphglassVideos[id] = globalThis["lightmorphVideos"][id] = null;
    if (video.address) {
        URL.revokeObjectURL(video.address);
    }
    element.pause();
    element.removeAttribute("src");
    element.load();
});

// Its duration, time, size, how much it has, and whether it is paused, ended or seeking, or failed.
EM_JS(void, morphglass_video_state, (int id, double *out), {
    var video = globalThis.morphglassVideos[id];
    var element = video.element;
    [element.duration || 0, element.currentTime, element.videoWidth, element.videoHeight, element.readyState,
        element.paused, element.ended, element.seeking, element.error && !video.loading ? element.error.code : 0].forEach(function(value, index) {
        HEAPF64[(out >> 3) + index] = Number(value);
    });
});

EM_JS(void, morphglass_video_play, (int id, int plays), {
    var element = globalThis.morphglassVideos[id].element;
    if (plays) {
        // A pause follows if it is not allowed.
        element.play().catch(function() {});
    } else {
        element.pause();
    }
});

EM_JS(void, morphglass_video_seek, (int id, double time), {
    globalThis.morphglassVideos[id].element.currentTime = time;
});

EM_JS(void, morphglass_video_sound, (int id, double speed, double volume, int muted), {
    var element = globalThis.morphglassVideos[id].element;
    element.defaultPlaybackRate = element.playbackRate = speed;
    element.volume = volume;
    element.muted = muted != 0;
});

EM_JS(void, morphglass_video_repeat, (int id, int repeats), {
    globalThis.morphglassVideos[id].element.loop = repeats != 0;
});

// Whether there is a picture that was not shown yet.
EM_JS(int, morphglass_video_take, (int id), {
    var video = globalThis.morphglassVideos[id];
    var isReady = video.fresh && video.element.readyState >= 2 && video.element.videoWidth > 0;
    if (isReady) {
        video.fresh = false;
    }
    return isReady;
});

// Its picture, in RGBA, through the memory of the page.
EM_JS(int, morphglass_video_read, (int id, int width, int height, uint8_t *pixels), {
    var video = globalThis.morphglassVideos[id];
    if (!video) {
        return 0;
    }
    if (!video.context) {
        video.context = new OffscreenCanvas(width, height).getContext("2d", {willReadFrequently: true, alpha: false});
    }
    var canvas = video.context.canvas;
    if (canvas.width != width || canvas.height != height) {
        canvas.width = width;
        canvas.height = height;
    }
    try {
        video.context.drawImage(video.element, 0, 0, width, height);
        HEAPU8.set(video.context.getImageData(0, 0, width, height).data, pixels);
        return 1;
    } catch (error) {
        return 0;
    }
});
// clang-format on

namespace morphglass {
namespace {
// What the element shows, which the engine copies to a texture without reading it.
// shortcut: a picture kept from before is seen as what the element shows when it is first drawn. A strip of
// pictures of one video needs them apart, as frames of WebCodecs.
class ElementSource final : public lightmorph::ImageSource {
    public:
    ElementSource(int video, uint32_t width, uint32_t height) {
        frame_.element = video;
        frame_.width = width;
        frame_.height = height;
    }

    lightmorph::Size pixelSize() const override {
        return {static_cast<double>(frame_.width), static_cast<double>(frame_.height)};
    }

    bool isOpaque() const override {
        return true;
    }

    const lightmorph::VideoFrame *videoFrame() const override {
        return &frame_;
    }

    bool
    rasterize(size_t width, size_t height, lightmorph::Size, std::vector<uint8_t> &pixels) const override {
        pixels.resize(width * height * 4);
        if (pixels.empty() ||
            !morphglass_video_read(
                frame_.element, static_cast<int>(width), static_cast<int>(height), pixels.data()
            )) {
            return false;
        }
        for (size_t index = 0; index < pixels.size(); index += 4) {
            std::swap(pixels[index], pixels[index + 2]);
        }
        return true;
    }

    private:
    lightmorph::VideoFrame frame_;
};

// shortcut: it has neither subtitles nor languages. Most browsers do not say which ones a file has: an
// application that needs them passes its own to the player, once there is a way to.
class WebPlayer final : public MediaPlayer {
    public:
    explicit WebPlayer(const std::string &source) : video_(morphglass_video_open(source.c_str())) {
        players()[video_] = this;
    }

    ~WebPlayer() override {
        players().erase(video_);
        morphglass_video_close(video_);
    }

    static void changed(int video) {
        if (const auto player = players().find(video); player != players().end()) {
            player->second->didChange();
        }
    }

    std::string error() const override {
        static constexpr std::array reasons{
            "", "It was stopped", "It cannot be loaded", "It cannot be decoded", "It cannot be played here"
        };
        return reasons[std::min(static_cast<size_t>(state().failure), reasons.size() - 1)];
    }

    double duration() const override {
        return state().duration;
    }

    double currentTime() const override {
        return state().time;
    }

    void seek(double time) override {
        if (const double length = duration(); length > 0 && std::isfinite(length)) {
            morphglass_video_seek(video_, std::clamp(time, 0.0, length));
            didChange();
        }
    }

    bool isPlaying() const override {
        const auto now = state();
        return !now.paused && !now.ended && now.failure == 0;
    }

    void play() override {
        if (state().failure == 0) {
            morphglass_video_play(video_, true);
            didChange();
        }
    }

    void pause() override {
        morphglass_video_play(video_, false);
        didChange();
    }

    double speed() const override {
        return speed_;
    }

    void setSpeed(double speed) override {
        if (speed > 0) {
            speed_ = speed;
            updateSound();
        }
    }

    double volume() const override {
        return volume_;
    }

    void setVolume(double volume) override {
        volume_ = std::clamp(volume, 0.0, 1.0);
        updateSound();
    }

    bool isMuted() const override {
        return muted_;
    }

    void setMuted(bool muted) override {
        muted_ = muted;
        updateSound();
    }

    void setRepeating(bool repeating) override {
        morphglass_video_repeat(video_, repeating);
        MediaPlayer::setRepeating(repeating);
    }

    std::shared_ptr<const Image> frame() const override {
        return frame_;
    }

    // A telephone can load nothing but its duration until it plays.
    bool isWaiting() const override {
        constexpr double hasMetadata = 1;
        constexpr double hasFuture = 3;
        const auto now = state();
        return now.failure == 0 && !now.ended &&
               (now.seeking || now.ready < (now.paused ? hasMetadata : hasFuture));
    }

    void update() override {
        if (morphglass_video_take(video_)) {
            const auto now = state();
            frame_ = Image::fromSource(
                std::make_shared<ElementSource>(
                    video_, static_cast<uint32_t>(now.width), static_cast<uint32_t>(now.height)
                )
            );
        }
    }

    private:
    // As morphglass_video_state gives it.
    struct State {
        double duration;
        double time;
        double width;
        double height;
        double ready;
        double paused;
        double ended;
        double seeking;
        double failure;
    };

    static std::map<int, WebPlayer *> &players() {
        static std::map<int, WebPlayer *> all;
        return all;
    }

    State state() const {
        State result{};
        morphglass_video_state(video_, &result.duration);
        return result;
    }

    void updateSound() {
        morphglass_video_sound(video_, speed_, volume_, muted_);
        didChange();
    }

    int video_;
    std::shared_ptr<const Image> frame_;
    double speed_ = 1;
    double volume_ = 1;
    bool muted_ = false;
};
} // namespace

std::shared_ptr<MediaPlayer> MediaPlayer::open(std::string source) {
    return std::make_shared<WebPlayer>(source);
}
} // namespace morphglass

void morphglass_video_changed(int video) {
    morphglass::WebPlayer::changed(video);
}
