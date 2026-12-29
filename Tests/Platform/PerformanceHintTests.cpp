//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Platform/Android/Internal/PerformanceHint.h"
#include <iostream>
#include <stdexcept>
#include <vector>

struct APerformanceHintManager {};
struct APerformanceHintSession {};
struct AWorkDuration {
    int64_t start = 0, total = 0, cpu = 0, gpu = 0;
};

namespace {

using morphglass::detail::PerformanceHint;

void require(bool condition, const char *message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

// What the system was told.
struct Told {
    APerformanceHintManager manager;
    APerformanceHintSession session;
    AWorkDuration work;
    std::vector<int32_t> threads;
    std::vector<int64_t> targets;
    std::vector<AWorkDuration> frames;
    int resets = 0;
    int open = 0;
};
Told told;

// Android 13, and a device that has no sessions when `supported` is false.
PerformanceHint::System android13(bool supported = true) {
    told = {};
    PerformanceHint::System system{};
    system.getManager = [] { return &told.manager; };
    system.createSession = [](APerformanceHintManager *, const int32_t *threads, size_t count, int64_t target) {
        ++told.open;
        told.threads.assign(threads, threads + count);
        told.targets.push_back(target);
        return &told.session;
    };
    if (!supported) {
        system.createSession = [](APerformanceHintManager *, const int32_t *, size_t, int64_t) {
            return static_cast<APerformanceHintSession *>(nullptr);
        };
    }
    system.closeSession = [](APerformanceHintSession *) { --told.open; };
    system.updateTarget = [](APerformanceHintSession *, int64_t target) {
        told.targets.push_back(target);
        return 0;
    };
    system.reportDuration = [](APerformanceHintSession *, int64_t duration) {
        told.frames.push_back({0, duration, duration, 0});
        return 0;
    };
    return system;
}

PerformanceHint::System android16() {
    PerformanceHint::System system = android13();
    system.createWork = [] {
        ++told.open;
        return &told.work;
    };
    system.releaseWork = [](AWorkDuration *) { --told.open; };
    system.setWorkStart = [](AWorkDuration *work, int64_t value) { work->start = value; };
    system.setWorkTotal = [](AWorkDuration *work, int64_t value) { work->total = value; };
    system.setWorkCPU = [](AWorkDuration *work, int64_t value) { work->cpu = value; };
    system.setWorkGPU = [](AWorkDuration *work, int64_t value) { work->gpu = value; };
    system.reportWork = [](APerformanceHintSession *, AWorkDuration *work) {
        told.frames.push_back(*work);
        return 0;
    };
    system.notifyReset = [](APerformanceHintSession *, bool, bool, const char *) { return ++told.resets, 0; };
    return system;
}

void addsWhatBothThreadsTake() {
    {
        PerformanceHint hint(android13(), 7);
        hint.open(8);
        require(told.targets == std::vector<int64_t>{11'666'667}, "Wrong target before the first frame");
        hint.frameDrawn(0.003);
        require(told.frames.empty(), "Told of a frame with no deadline");
        hint.setLayout(5, 0.002, 0.010, 0.008);
        hint.frameDrawn(0.003);
        require(told.threads == std::vector<int32_t>{7, 8}, "The session is not of both threads");
        require(told.targets.back() == 7'000'000, "Wrong target");
        require(told.frames.size() == 1 && told.frames[0].total == 5'000'000, "Wrong duration");
        // A deadline that is not known, and one that moves by nothing.
        hint.setLayout(6, 0.001, 0, 0.008);
        hint.frameDrawn(0.003);
        hint.setLayout(7, 0.001, 0.01001, 0.008);
        hint.frameDrawn(0.003);
        require(told.targets.size() == 2 && told.frames.size() == 3, "The target changed with no reason");
        // A frame that begins a refresh late.
        hint.setLayout(8, 0.001, 0.018, 0.008);
        hint.frameDrawn(0.003);
        require(told.targets.size() == 2, "Asks for less because a frame was late");
        // Another rate.
        hint.setLayout(9, 0.001, 0.020, 0.016);
        hint.frameDrawn(0.003);
        require(told.targets.back() == 14'000'000, "The target did not follow the display");
        // More waiting than the turn took.
        hint.frameDrawn(-0.004);
        require(told.frames.size() == 5, "Told of a frame that took no time");
        hint.resume();
        require(!hint.takesGPUDuration(), "Measures the graphics card for no one");
    }
    require(told.open == 0, "The session stays open");
}

void addsTheGraphicsCard() {
    {
        PerformanceHint hint(android16(), 7);
        hint.resume();
        require(told.resets == 0, "Hinted without a session");
        hint.open(7);
        hint.setLayout(5, 0.002, 0.010, 0.008);
        hint.frameDrawn(0.003);
        require(told.threads == std::vector<int32_t>{7}, "The one thread is there twice");
        require(hint.takesGPUDuration() && told.frames[0].gpu == 0, "Made up the graphics card's time");
        hint.setGPUDuration(0.004);
        hint.frameDrawn(0.003);
        const AWorkDuration &frame = told.frames[1];
        require(
            frame.start == 5'000'000'000 && frame.total == 9'000'000 && frame.cpu == 5'000'000 &&
                frame.gpu == 4'000'000,
            "Wrong parts of a frame"
        );
        hint.resume();
        require(told.resets == 1, "Did not tell that frames begin again");
    }
    require(told.open == 0, "Something stays open");
}

void leavesDevicesWithoutSupportAlone() {
    PerformanceHint hint(android13(false), 7);
    hint.open(8);
    for (int frame = 0; frame < 3; ++frame) {
        hint.setLayout(5, 0.002, 0.010, 0.008);
        hint.frameDrawn(0.003);
    }
    hint.resume();
    require(told.frames.empty() && !hint.takesGPUDuration(), "Told a device without support");
}

} // namespace

int main() {
    try {
        addsWhatBothThreadsTake();
        addsTheGraphicsCard();
        leavesDevicesWithoutSupportAlone();
        std::cout << "Performance hint tests passed\n";
        return 0;
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
