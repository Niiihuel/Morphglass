//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Images/Image.h"
#include "Morphglass/Media/MediaPlayer/MediaPlayer.h"
#include "Scene/VideoFrame.h"
#include "Support/VulkanTestSupport.h"
#include "Vulkan/LayerRenderer.h"
#include "Vulkan/VideoDecoding.h"
#include <chrono>
#include <cmath>
#include <functional>
#include <iostream>
#include <thread>

// Videos that the graphics card decodes on the renderer's own device, seen in what it draws: four seconds of
// gray, lighter by the second. Each argument is one of them.
namespace {
using namespace lightmorph::vulkan;
using lightmorphtest::require;
using morphglass::MediaPlayer;

std::shared_ptr<Device> makeDevice() {
    Device::Options options;
    options.enablesSurfaceExtensions = false;
    auto device = Device::create(options);
    // Where the system has a decoder of its own, that one goes first.
    lightmorph::setVideoDecodingDevice({});
    return device;
}

struct Screen {
    static constexpr uint32_t width = 160;
    static constexpr uint32_t height = 96;

    std::shared_ptr<Device> device = makeDevice();
    std::shared_ptr<OffscreenOutput> output = std::make_shared<OffscreenOutput>(*device, width, height);
    LayerRenderer renderer{device};
    std::shared_ptr<lightmorph::Layer> root = std::make_shared<lightmorph::Layer>();

    Screen() {
        root->setFrame(lightmorph::Rect(0, 0, width, height));
        renderer.setRenderScale(1);
        renderer.setLayer(root);
        renderer.setOutput(output);
    }

    // The second of the video that is seen, from the 40, 90, 140 and 190 of its luma.
    int second(const MediaPlayer &player) {
        const auto image = player.frame();
        root->setContent(std::make_shared<lightmorph::ImageContent>(image->source()));
        renderer.renderIfNeeded();
        const auto contents = lightmorphtest::readImageLevel(*device, *output->image());
        require(contents.has_value(), "What was drawn cannot be read");
        const auto pixel = contents->rgba(width / 2, height / 2);
        require(pixel[3] == 255 && std::abs(pixel[0] - pixel[2]) < 6, "The picture is not gray");
        return static_cast<int>(std::lround((pixel[1] * 219.0 / 255 + 16 - 40) / 50));
    }
};

bool until(MediaPlayer &player, const std::function<bool()> &condition) {
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (std::chrono::steady_clock::now() < end) {
        player.update();
        if (condition()) {
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(4));
    }
    return false;
}

// Whether the picture is in the graphics card.
bool isOnCard(const MediaPlayer &player) {
    const auto *frame = player.frame()->source()->videoFrame();
    return frame && frame->native;
}

void playing(const std::string &path) {
    auto screen = std::make_unique<Screen>();
    const auto player = MediaPlayer::open(path);
    require(until(*player, [&] { return !player->isWaiting(); }) && player->frame(), "It does not open");
    if (!isOnCard(*player)) {
        std::cout << "Skipped: this graphics card does not decode " << path << '\n';
        return;
    }
    require(screen->second(*player) == 0, "It does not begin at the beginning");
    player->play();
    require(until(*player, [&] { return screen->second(*player) == 1; }), "The picture does not change");
    require(std::abs(player->currentTime() - 1) < 0.15, "The time is not that of the picture");
    require(isOnCard(*player), "It went on in the processor");
    player->pause();
    player->seek(3.5);
    require(until(*player, [&] { return !player->isWaiting(); }), "It does not arrive");
    require(screen->second(*player) == 3, "It goes to another place");

    // The window goes away and another one comes: what was decoded for the first is not lost with it.
    player->seek(0);
    require(until(*player, [&] { return !player->isWaiting(); }), "It does not go back");
    player->play();
    screen.reset();
    screen = std::make_unique<Screen>();
    require(
        until(
            *player,
            [&] { return player->currentTime() > 2 && isOnCard(*player) && screen->second(*player) == 2; }
        ),
        "It does not go on in another device"
    );
    std::cout << path << " was decoded by the graphics card\n";
}
} // namespace

int main(int count, char **arguments) {
    if (!makeDevice()) {
        std::cout << "Skipped: there is no graphics card\n";
        return 0;
    }
    try {
        for (int index = 1; index < count; ++index) {
            playing(arguments[index]);
        }
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
