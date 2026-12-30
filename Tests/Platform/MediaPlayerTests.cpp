//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Images/Image.h"
#include "Morphglass/Media/MediaPlayer/MediaPlayer.h"
#include "Morphglass/Text/Localization/Localization.h"
#include <chrono>
#include <cmath>
#include <filesystem>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <thread>
#ifdef __APPLE__
#include <CoreFoundation/CoreFoundation.h>
#endif

// What MediaPlayer::open gives, playing Tests/Fixtures/Clip.mkv, or the same in Clip.mp4: four seconds of
// gray, lighter by the second, with two languages that sound and two that are read.
namespace {
using namespace morphglass;

void require(bool condition, const char *problem) {
    if (!condition) {
        throw std::runtime_error(problem);
    }
}

// As a view would, for as long as it takes.
bool until(MediaPlayer &player, const std::function<bool()> &condition, double seconds = 5) {
    const auto end = std::chrono::steady_clock::now() + std::chrono::duration<double>(seconds);
    while (std::chrono::steady_clock::now() < end) {
        player.update();
        if (condition()) {
            return true;
        }
#ifdef __APPLE__
        // The system's player tells what happens to it there.
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.004, false);
#endif
        std::this_thread::sleep_for(std::chrono::milliseconds(4));
    }
    return false;
}

std::shared_ptr<MediaPlayer> open(const std::string &path) {
    const auto player = MediaPlayer::open(path);
    require(until(*player, [&] { return !player->isWaiting(); }), "It does not open");
    return player;
}

// The second of the video that is seen.
int second(const MediaPlayer &player) {
    const auto image = player.frame();
    require(image != nullptr, "There is no picture");
    std::vector<uint8_t> pixels;
    require(image->source()->rasterize(32, 18, {32, 18}, pixels), "The picture is not drawn");
    const auto *middle = &pixels[(9 * 32 + 16) * 4];
    require(middle[3] == 255 && std::abs(middle[0] - middle[2]) < 6, "The picture is not gray");
    // From the 40, 90, 140 and 190 of its luma, which goes from 16 to 235.
    return static_cast<int>(std::lround((middle[1] * 219.0 / 255 + 16 - 40) / 50));
}

void playing(const std::string &path) {
    const auto player = open(path);
    require(
        player->error().empty() && std::abs(player->duration() - 4) < 0.2, "It does not know how long it is"
    );
    require(second(*player) == 0 && player->currentTime() == 0, "It does not begin at the beginning");
    const auto size = player->frame()->size();
    require(size.width == 64 && size.height == 36, "The picture has another size");
    int changes = 0;
    const auto owner = std::make_shared<int>();
    player->addObserver(owner, [&] { ++changes; });
    const auto start = std::chrono::steady_clock::now();
    player->play();
    require(player->isPlaying() && changes == 1, "It does not say that it plays");
    require(until(*player, [&] { return second(*player) == 1; }), "The picture does not change");
    const std::chrono::duration<double> passed = std::chrono::steady_clock::now() - start;
    require(passed.count() > 0.8 && passed.count() < 1.5, "It does not play at its speed");
    require(std::abs(player->currentTime() - 1) < 0.1, "The time is not that of the picture");

    player->setSpeed(2);
    require(until(*player, [&] { return !player->isWaiting(); }), "It does not go on faster");
    const auto faster = std::chrono::steady_clock::now();
    require(until(*player, [&] { return !player->isPlaying(); }), "It does not end");
    const std::chrono::duration<double> rest = std::chrono::steady_clock::now() - faster;
    require(rest.count() > 1 && rest.count() < 2.2, "It is not twice as fast");
    require(
        second(*player) == 3 && player->duration() - player->currentTime() < 0.05,
        "It does not end at its end"
    );
}

void repeating(const std::string &path) {
    const auto player = open(path);
    int changes = 0;
    const auto owner = std::make_shared<int>();
    player->addObserver(owner, [&] { ++changes; });
    player->setRepeating(true);
    require(player->isRepeating() && changes == 1, "It does not say that it repeats");
    player->seek(3.6);
    player->play();
    require(
        until(*player, [&] { return !player->isWaiting() && second(*player) == 0; }), "It does not repeat"
    );
    require(player->isPlaying() && player->currentTime() < 1, "It does not go on from its beginning");
    require(until(*player, [&] { return second(*player) == 1; }), "It stays at its beginning");
    player->setRepeating(false);
    player->seek(3.6);
    require(until(*player, [&] { return !player->isPlaying(); }), "It does not end any more");
    require(second(*player) == 3, "It ends somewhere else");
}

// A file that begins late can say that it is as long as where it ends, as Apple's moving covers do.
void endingEarly(const std::string &path) {
    const auto player = open(path);
    player->setRepeating(true);
    player->seek(3.6);
    player->play();
    require(
        until(*player, [&] { return !player->isWaiting() && second(*player) == 0; }),
        "It waits for more after its last picture"
    );
    require(std::abs(player->duration() - 4) < 0.2, "It is longer than what it has");
}

void seeking(const std::string &path) {
    const auto player = open(path);
    const auto arrive = [&] {
        require(until(*player, [&] { return !player->isWaiting(); }), "It does not arrive");
    };
    player->seek(2.55);
    require(std::abs(player->currentTime() - 2.55) < 0.001, "The time waits for the picture");
    arrive();
    require(
        second(*player) == 2 && std::abs(player->currentTime() - 2.55) < 0.001, "It goes to another place"
    );
    player->seek(1.05);
    arrive();
    require(second(*player) == 1, "It does not go back");
    // A finger asks for many.
    for (int step = 0; step < 40; ++step) {
        player->seek(step * 0.1);
        player->update();
    }
    arrive();
    require(second(*player) == 3, "It is not at the last place");
    player->seek(100);
    arrive();
    require(
        second(*player) == 3 && player->duration() - player->currentTime() < 0.05, "It goes beyond the end"
    );
    player->play();
    require(until(*player, [&] { return !player->isPlaying(); }), "It plays with nothing left");
}

// A window that is hidden asks for no pictures, and the video goes on.
void hiding(const std::string &path) {
    const auto player = open(path);
    player->play();
    require(until(*player, [&] { return player->currentTime() > 0.5; }), "It does not play");
    std::this_thread::sleep_for(std::chrono::milliseconds(1900));
    bool rushes = false;
    require(
        until(
            *player,
            [&] {
                rushes = rushes || second(*player) == 1;
                return second(*player) == 2;
            },
            0.5
        ),
        "It is not where it would be"
    );
    require(!rushes, "What nobody saw goes by in a hurry");
    require(std::abs(player->currentTime() - 2.45) < 0.4, "The time of a hidden video is another");
    // A pause is not that.
    player->pause();
    const double time = player->currentTime();
    std::this_thread::sleep_for(std::chrono::milliseconds(400));
    player->play();
    player->update();
    require(
        !player->isWaiting() && player->currentTime() - time < 0.1, "It looks for its place after a pause"
    );
}

void languages(const std::string &path) {
    const auto player = open(path);
    require(
        until(*player, [&] { return player->subtitles().size() == 2 && player->audioTracks().size() == 2; }),
        "It has other languages"
    );
#ifndef __APPLE__ // It names them in the language of the system.
    require(player->subtitles() == std::vector<std::string>{"English", "Español"}, "It has other subtitles");
    require(
        player->audioTracks() == std::vector<std::string>{"English", "Spanish"}, "It speaks other languages"
    );
#endif
#if defined(__linux__) && !defined(__ANDROID__) // FFmpeg, whose names are the library's.
    Localization::setLanguage("es");
    require(
        player->audioTracks() == std::vector<std::string>{"Inglés", "Español"}, "It names them in English"
    );
    Localization::setLanguage("en");
#endif
    player->selectSubtitles(0);
    player->seek(1);
    require(until(*player, [&] { return player->subtitleText() == "One"; }), "The subtitles are not read");
    player->seek(2.5);
    require(until(*player, [&] { return player->subtitleText() == "Two\nlines"; }), "They have their style");
    player->selectSubtitles(1);
    require(until(*player, [&] { return player->subtitleText() == "Dos"; }), "They are in another language");
    player->seek(3.5);
    require(until(*player, [&] { return player->subtitleText().empty(); }), "They stay after their time");
    player->selectAudioTrack(1);
    require(player->selectedAudioTrack() == 1, "It does not change its language");
    require(until(*player, [&] { return !player->isWaiting(); }), "It does not go on in another language");
    require(player->selectedAudioTrack() == 1 && second(*player) == 3, "It is somewhere else");
}

void failing(const std::string &path) {
    const auto player = open(path + ".none");
    require(
        !player->error().empty() && player->duration() == 0 && !player->frame(), "It plays what is not there"
    );
    player->play();
    require(!player->isPlaying(), "It says that it plays");
    // It can go while it opens.
    for (int time = 0; time < 20; ++time) {
        MediaPlayer::open(path)->play();
    }
}
} // namespace

int main(int count, char **arguments) {
    try {
        require(count >= 2, "It needs the path of the clip, and can have that of one without sound");
        playing(arguments[1]);
        repeating(arguments[1]);
        seeking(arguments[1]);
        languages(arguments[1]);
        failing(arguments[1]);
#ifndef __APPLE__ // The system's player keeps its own time.
        endingEarly(std::filesystem::path(arguments[1]).replace_filename("Late.mp4").string());
        for (int index = 1; index < count; ++index) {
            hiding(arguments[index]);
        }
#endif
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    std::cout << "MediaPlayer tests passed\n";
    return 0;
}
