//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <type_traits>

#if defined(__ANDROID__)
#include <dlfcn.h>
#include <unistd.h>
#endif

struct APerformanceHintManager;
struct APerformanceHintSession;
struct AWorkDuration;

namespace morphglass::detail {

// Tells the system how long each frame takes to make and how long it may take, so that the processor and the
// graphics card speed up in time (Android's performance hint sessions). Two threads make a frame, one after
// the other, and the system counts what both take. Times are in seconds.
class PerformanceHint {
    public:
    // The system's functions (`android/performance_hint.h`), newer than the oldest Android that the kit runs
    // on.
    struct System {
        // Android 13.
        APerformanceHintManager *(*getManager)();
        APerformanceHintSession *(*createSession)(
            APerformanceHintManager *, const int32_t *, size_t, int64_t
        );
        void (*closeSession)(APerformanceHintSession *);
        int (*updateTarget)(APerformanceHintSession *, int64_t);
        int (*reportDuration)(APerformanceHintSession *, int64_t);
        // Android 15, all of them or `reportWork` is null.
        AWorkDuration *(*createWork)();
        void (*releaseWork)(AWorkDuration *);
        void (*setWorkStart)(AWorkDuration *, int64_t);
        void (*setWorkTotal)(AWorkDuration *, int64_t);
        void (*setWorkCPU)(AWorkDuration *, int64_t);
        void (*setWorkGPU)(AWorkDuration *, int64_t);
        int (*reportWork)(APerformanceHintSession *, AWorkDuration *);
        // Android 16, or null.
        int (*notifyReset)(APerformanceHintSession *, bool, bool, const char *);
    };

    // How much of the time until the system's deadline a frame may take, the same as Android's own renderer.
    static constexpr double kShareOfBudget = 0.7;

#if defined(__ANDROID__)
    // For the frames that the calling thread lays out. Null before Android 13.
    static std::unique_ptr<PerformanceHint> create() {
        void *library = dlopen("libandroid.so", RTLD_NOW);
        System system{};
        const auto find = [library](auto &function, const char *name) {
            function = reinterpret_cast<std::remove_reference_t<decltype(function)>>(dlsym(library, name));
            return function != nullptr;
        };
        if (!library || !find(system.getManager, "APerformanceHint_getManager") ||
            !find(system.createSession, "APerformanceHint_createSession") ||
            !find(system.closeSession, "APerformanceHint_closeSession") ||
            !find(system.updateTarget, "APerformanceHint_updateTargetWorkDuration") ||
            !find(system.reportDuration, "APerformanceHint_reportActualWorkDuration")) {
            return nullptr;
        }
        if (!find(system.createWork, "AWorkDuration_create") ||
            !find(system.releaseWork, "AWorkDuration_release") ||
            !find(system.setWorkStart, "AWorkDuration_setWorkPeriodStartTimestampNanos") ||
            !find(system.setWorkTotal, "AWorkDuration_setActualTotalDurationNanos") ||
            !find(system.setWorkCPU, "AWorkDuration_setActualCpuDurationNanos") ||
            !find(system.setWorkGPU, "AWorkDuration_setActualGpuDurationNanos") ||
            !find(system.reportWork, "APerformanceHint_reportActualWorkDuration2")) {
            system.reportWork = nullptr;
        }
        find(system.notifyReset, "APerformanceHint_notifyWorkloadReset");
        return std::make_unique<PerformanceHint>(system, gettid());
    }
#endif

    PerformanceHint(const System &system, int32_t layoutThread)
        : system_(system), layoutThread_(layoutThread) {}

    // Once no thread draws.
    ~PerformanceHint() {
        if (work_) {
            system_.releaseWork(work_);
        }
        if (session_) {
            system_.closeSession(session_);
        }
    }

    PerformanceHint(const PerformanceHint &) = delete;
    PerformanceHint &operator=(const PerformanceHint &) = delete;

    // On the thread that lays out, before it hands the frame over: what it took of it, how long after the frame's
    // start the system needs it, 0 when it does not say, and the time from one refresh to the next.
    void setLayout(double start, double duration, double budget, double interval) {
        layoutStart_ = start;
        layoutDuration_ = duration;
        if (budget <= 0) {
            return;
        }
        // A frame that begins late gets a later deadline, and that is when the clocks must not fall.
        const bool isAnotherRate = std::abs(interval - interval_) > interval_ / 10;
        if (budget_ == 0 || budget < budget_ || isAnotherRate) {
            budget_ = budget;
        }
        interval_ = interval;
    }

    // The rest is for the thread that draws. This asks the system for the session, which takes a millisecond or two:
    // before the first frame. A device without support gives none, and then nothing is told.
    void open(int32_t drawingThread) {
        const int32_t threads[] = {layoutThread_, drawingThread};
        if (APerformanceHintManager *manager = system_.getManager()) {
            session_ =
                system_.createSession(manager, threads, drawingThread == layoutThread_ ? 1 : 2, target_);
        }
        if (session_ && system_.reportWork) {
            work_ = system_.createWork();
        }
    }

    // `duration` is without what it waited for an image of the window: a processor that runs faster waits as long.
    void frameDrawn(double duration) {
        const int64_t target = nanoseconds(budget_ * kShareOfBudget);
        const int64_t cpu = nanoseconds(layoutDuration_ + duration);
        if (!session_ || target <= 0 || cpu <= 0) {
            return;
        }
        // Every change makes the system forget the frames before.
        if (std::abs(target - target_) > target_ / 50) {
            system_.updateTarget(session_, target);
            target_ = target;
        }
        if (!work_) {
            system_.reportDuration(session_, cpu);
            return;
        }
        const int64_t gpu = nanoseconds(gpuDuration_);
        system_.setWorkStart(work_, nanoseconds(layoutStart_));
        system_.setWorkTotal(work_, cpu + gpu);
        system_.setWorkCPU(work_, cpu);
        system_.setWorkGPU(work_, gpu);
        system_.reportWork(session_, work_);
    }

    // Whether the system wants `setGPUDuration`.
    bool takesGPUDuration() const {
        return work_ != nullptr;
    }

    // Of the last frame that the graphics card has finished, which is one or two before the one that is
    // drawn.
    void setGPUDuration(double duration) {
        gpuDuration_ = duration;
    }

    // Whether the system wants `resume`. On any thread.
    bool canResume() const {
        return system_.notifyReset != nullptr;
    }

    // Frames are about to be drawn after a pause, in which the system has let the clocks fall.
    void resume() {
        if (session_ && canResume()) {
            system_.notifyReset(session_, true, true, "Morphglass");
        }
    }

    private:
    static int64_t nanoseconds(double seconds) {
        return std::llround(seconds * 1e9);
    }

    System system_;
    int32_t layoutThread_;
    APerformanceHintSession *session_ = nullptr;
    AWorkDuration *work_ = nullptr;
    // For 60 Hz until the first frame says it.
    int64_t target_ = nanoseconds(kShareOfBudget / 60);
    double gpuDuration_ = 0;
    // For the thread that lays out alone.
    double interval_ = 0;
    // Of the last frame laid out, which may already be the one after the one that is drawn.
    std::atomic<double> layoutStart_{0};
    std::atomic<double> layoutDuration_{0};
    std::atomic<double> budget_{0};
};

} // namespace morphglass::detail
