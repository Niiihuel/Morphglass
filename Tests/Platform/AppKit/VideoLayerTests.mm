//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#import <AppKit/AppKit.h>
#import <CoreVideo/CoreVideo.h>
#import <Metal/Metal.h>
#include "Platform/Apple/Presentation/LayerOutput.h"
#include "Scene/ImageContent.h"
#include "Scene/VideoFrame.h"
#include <functional>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

using lightmorph::ImageContent;
using lightmorph::Layer;
using lightmorph::metal::LayerRenderer;
using lightmorph::metal::VideoLayer;
using morphglass::detail::LayerOutput;

namespace {
void require(bool condition, const std::string &message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

// A picture as AVFoundation gives them.
struct Picture final : lightmorph::ImageSource {
    explicit Picture(OSType format = kCVPixelFormatType_32BGRA, bool isShared = true) {
        CVPixelBufferRef buffer = nullptr;
        NSDictionary *shared = @{(__bridge NSString *)kCVPixelBufferIOSurfacePropertiesKey : @{}};
        CVPixelBufferCreate(
            nullptr, 160, 90, format, isShared ? (__bridge CFDictionaryRef)shared : nullptr, &buffer
        );
        frame.native = buffer;
        frame.width = 160;
        frame.height = 90;
    }

    ~Picture() override {
        CVPixelBufferRelease(static_cast<CVPixelBufferRef>(frame.native));
    }

    lightmorph::Size pixelSize() const override {
        return {160, 90};
    }

    bool isOpaque() const override {
        return true;
    }

    bool rasterize(size_t, size_t, lightmorph::Size, std::vector<uint8_t> &) const override {
        return false;
    }

    const lightmorph::VideoFrame *videoFrame() const override {
        return &frame;
    }

    IOSurfaceRef surface() const {
        return CVPixelBufferGetIOSurface(static_cast<CVPixelBufferRef>(frame.native));
    }

    lightmorph::VideoFrame frame;
};

// A window of 200 x 100 points, at two pixels each.
CAMetalLayer *makeWindow() {
    CAMetalLayer *window = [CAMetalLayer layer];
    window.device = MTLCreateSystemDefaultDevice();
    window.pixelFormat = MTLPixelFormatBGRA8Unorm;
    window.contentsScale = 2;
    window.bounds = CGRectMake(0, 0, 200, 100);
    return window;
}

CGColorSpaceRef colors() {
    static const CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    return space;
}

void aVideoTakesItsPlace() {
    CAMetalLayer *window = makeWindow();
    auto layer = std::make_unique<VideoLayer>(window, colors);
    CALayer *part = window.sublayers.firstObject;
    CALayer *picture = part.sublayers.firstObject;
    require(part.hidden && !layer->isShown(), "There is something before the first video");

    const auto video = std::make_shared<Picture>();
    require(layer->show(video, {40, 20, 160, 90}, {40, 20, 160, 90}), "It does not take a video");
    require(layer->isShown() && !part.hidden, "The video is hidden");
    require(picture.contents == (__bridge id)video->surface(), "The picture is not the decoder's");
    // Without a view that flips it, a layer of the Mac counts from the bottom.
    require(CGRectEqualToRect(part.frame, CGRectMake(20, 45, 80, 45)), "The video is out of its place");
    require(CGRectEqualToRect(picture.frame, CGRectMake(0, 0, 80, 45)), "The picture is not whole");
    window.geometryFlipped = YES;
    layer->show(video, {40, 20, 160, 90}, {40, 20, 160, 90});
    require(CGRectEqualToRect(part.frame, CGRectMake(20, 10, 80, 45)), "A view that is flipped moves it");

    // A page that scrolled leaves only its lower part.
    layer->show(video, {40, -50, 160, 90}, {40, 0, 160, 40});
    require(CGRectEqualToRect(part.frame, CGRectMake(20, 0, 80, 20)), "The part that is seen is another one");
    require(CGRectEqualToRect(picture.frame, CGRectMake(0, -25, 80, 45)), "The picture does not scroll");
    require(part.masksToBounds, "What scrolled away is seen");

    layer->hide();
    require(part.hidden && !picture.contents && !layer->isShown(), "It does not hide");
    layer = nullptr;
    require(window.sublayers.count == 0, "It leaves its layer in the window");
}

void aPictureIsKeptWhileItIsRead() {
    CAMetalLayer *window = makeWindow();
    VideoLayer layer(window, colors);
    const lightmorph::Rect place{0, 0, 160, 90};
    std::weak_ptr<Picture> seen[3];
    for (auto &weak : seen) {
        const auto picture = std::make_shared<Picture>();
        weak = picture;
        layer.show(picture, place, {0, 0, 160, 90});
    }
    require(seen[0].expired(), "It keeps all the pictures");
    require(
        !seen[1].expired() && !seen[2].expired(), "It lets go of a picture that can still be on the display"
    );
    layer.hide();
    require(!seen[2].expired(), "It lets go of the last picture before the window covers it");
    layer.hide();
    require(seen[1].expired() && seen[2].expired(), "It keeps pictures without showing them");
}

void whatWouldLookOtherwiseIsLeft() {
    CAMetalLayer *window = makeWindow();
    VideoLayer layer(window, colors);
    const lightmorph::Rect place{0, 0, 160, 90};
    const auto takes = [&](const std::shared_ptr<Picture> &picture, lightmorph::Rect where) {
        return layer.show(picture, where, {0, 0, 79, 44});
    };
    const auto turned = std::make_shared<Picture>();
    turned->frame.turns = 1;
    const auto bright = std::make_shared<Picture>();
    bright->frame.transfer = lightmorph::VideoTransfer::PQ;
    require(!takes(turned, place), "It shows a video on its side");
    require(!takes(bright, place), "It shows a video of high range as it is");
    require(
        !takes(std::make_shared<Picture>(kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange), place),
        "It takes other pixels"
    );
    require(
        !takes(std::make_shared<Picture>(kCVPixelFormatType_32BGRA, false), place),
        "It takes memory that is not shared"
    );
    require(!takes(std::make_shared<Picture>(), {0, 0, 79, 44}), "It makes a video too small");
    require(!layer.isShown(), "What it refused shows");
    VideoLayer blind(window, [] { return CGColorSpaceRef(nullptr); });
    require(!blind.show(std::make_shared<Picture>(), place, {0, 0, 160, 90}), "It guesses the colors");
}

// The renderer, the window and the video, as a host has them.
void theWindowRests() {
    CAMetalLayer *window = makeWindow();
    window.geometryFlipped = YES;
    LayerRenderer renderer(window.device);
    const auto output = std::make_shared<LayerOutput>(window);
    renderer.setOutput(output);
    renderer.setRenderScale(2);
    output->showVideosApart(renderer, colors);

    const auto makeLayer = [](lightmorph::Rect frame) {
        auto layer = std::make_shared<Layer>();
        layer->setBounds({0, 0, frame.size.width, frame.size.height});
        layer->setPosition({frame.origin.x + frame.size.width / 2, frame.origin.y + frame.size.height / 2});
        return layer;
    };
    const auto root = makeLayer({0, 0, 200, 100});
    const auto player = makeLayer({20, 10, 80, 45});
    const auto next = [&] {
        player->setContent(std::make_shared<ImageContent>(std::make_shared<Picture>()));
    };
    next();
    root->addSublayer(player);
    renderer.setLayer(root);
    CALayer *part = window.sublayers.firstObject;

    // One frame of the host: it waits for a drawable, and draws.
    const auto frame = [&] {
        NSDate *deadline = [NSDate dateWithTimeIntervalSinceNow:10];
        const auto prepare = [&] {
            return renderer.canSubmitFrame() && output->prepare(CGSizeMake(400, 200), [] {});
        };
        bool isReady = prepare();
        while (!isReady && deadline.timeIntervalSinceNow > 0) {
            [NSRunLoop.mainRunLoop runMode:NSDefaultRunLoopMode
                                beforeDate:[NSDate dateWithTimeIntervalSinceNow:0.005]];
            isReady = prepare();
        }
        require(isReady, "The window gives no drawable");
        const size_t before = output->presentedFrames_;
        require(renderer.renderIfNeeded(), "The frame is not made");
        return output->presentedFrames_ > before;
    };
    require(frame() && !part.hidden, "A video that nothing covers has no layer");
    require(
        CGRectEqualToRect(part.frame, CGRectMake(20, 10, 80, 45)), "The video's layer is out of its place"
    );
    for (int picture = 0; picture < 5; ++picture) {
        next();
        require(!frame() && !part.hidden, "The window is drawn for a picture that has a layer");
    }
    require(window.presentsWithTransaction, "The window and the video change apart");

    const auto button = makeLayer({40, 20, 20, 20});
    button->setBackgroundColor({1, 0, 0, 1});
    root->addSublayer(button);
    require(frame() && part.hidden, "The video hides what is over it");
    next();
    require(frame() && part.hidden, "The window is not drawn");
    require(!window.presentsWithTransaction, "The window still waits for the transactions");
    button->removeFromSuperlayer();
    require(frame() && !part.hidden, "The video does not get its layer back");
}
} // namespace

int main() {
    @autoreleasepool {
        if (!MTLCreateSystemDefaultDevice()) {
            std::cerr << "Metal device unavailable\n";
            return 2;
        }
        try {
            aVideoTakesItsPlace();
            aPictureIsKeptWhileItIsRead();
            whatWouldLookOtherwiseIsLeft();
            theWindowRests();
        } catch (const std::exception &error) {
            std::cerr << error.what() << "\n";
            return 1;
        }
    }
    std::cout << "Video layer tests passed\n";
    return 0;
}
