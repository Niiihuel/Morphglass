//
//  Created by ktiays on 2026/10/3.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Platform/Apple/Presentation/LayerOutput.h"
#include "Metal/LayerRenderer.h"
#include "Rendering/FrameMetrics.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <memory>

namespace morphglass::detail {
/// Records completed frames into `samples` for the per-second statistics line, when the host keeps
/// one, and prints the renderer's frame and pass records to stderr as LIGHTMORPH_FRAME_LOG and
/// LIGHTMORPH_PASS_LOG ask. `reportsFootprint` ends each frame line with the process's physical
/// footprint (TASK_VM_INFO), the figure the system limits an iOS app by. The handler runs on the
/// thread that renders.
inline void installFrameMetricsHandler(
    lightmorph::metal::LayerRenderer &renderer,
    std::shared_ptr<CompletedFrameSamples> samples,
    bool reportsFootprint
) {
    const bool logsFrames = getenv("LIGHTMORPH_FRAME_LOG") != nullptr;
    const bool logsPasses = getenv("LIGHTMORPH_PASS_LOG") != nullptr;
    if (!samples && !logsFrames && !logsPasses) {
        return;
    }
    renderer.setRecordsFrameMetrics(true);
    auto *target = &renderer;
    renderer.setFrameMetricsHandler(
        [target, samples, logsFrames, logsPasses, reportsFootprint](const lightmorph::FrameMetrics &metrics) {
            if (samples) {
                samples->record(metrics);
            }
            // `deviceAllocated` is the device's view of every Metal allocation this process holds
            // (pool, atlases, caches, outputs, in-flight retirements), the figure
            // the pool counters undercount.
            if (logsFrames && reportsFootprint) {
                fprintf(
                    stderr,
                    "LIGHTMORPH_FRAME %s deviceAllocated=%llu footprint=%llu\n",
                    lightmorph::description(metrics).c_str(),
                    (unsigned long long)target->device().currentAllocatedSize,
                    (unsigned long long)FrameStatistics::physicalFootprint()
                );
            } else if (logsFrames) {
                fprintf(
                    stderr,
                    "LIGHTMORPH_FRAME %s deviceAllocated=%llu\n",
                    lightmorph::description(metrics).c_str(),
                    (unsigned long long)target->device().currentAllocatedSize
                );
            }
            if (logsPasses) {
                for (const auto &line : lightmorph::passDescriptions(metrics)) {
                    fprintf(stderr, "%s\n", line.c_str());
                }
            }
        }
    );
}
} // namespace morphglass::detail
