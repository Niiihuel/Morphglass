//
//  Created by niihuel on 2026/12/31.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

// What the desktop host does when the graphics card is reset: it draws the scene on another device, also when
// that one is lost too or cannot be made at first. The calls that report the loss are the test's.

#include "Platform/Internal/DeviceRecovery.h"
#include "Platform/SDL/include/MorphglassSDLHost.h"
#include "Morphglass/Events/EventDispatcher.h"
#include "Morphglass/Events/Timer/Timer.h"
#include "Morphglass/Views/Switch/Switch.h"
#include "Vulkan/Device.h"
#include <SDL3/SDL.h>
#include <atomic>
#include <dlfcn.h>
#include <functional>
#include <iostream>
#include <string>

using namespace morphglass;

namespace {
std::atomic<VkDevice> lostDevice = VK_NULL_HANDLE;
std::atomic<VkQueue> lostQueue = VK_NULL_HANDLE;
std::atomic<int> refusedDevices = 0;
std::atomic<int> presented = 0;

template <typename Function> Function loader(const char *name) {
    return reinterpret_cast<Function>(dlsym(RTLD_NEXT, name));
}
} // namespace

// These take the place of the loader's for the backend, which is linked into the test.
extern "C" {
VKAPI_ATTR VkResult VKAPI_CALL vkCreateDevice(
    VkPhysicalDevice card,
    const VkDeviceCreateInfo *info,
    const VkAllocationCallbacks *allocator,
    VkDevice *device
) {
    if (refusedDevices > 0) {
        --refusedDevices;
        return VK_ERROR_INITIALIZATION_FAILED;
    }
    return loader<PFN_vkCreateDevice>("vkCreateDevice")(card, info, allocator, device);
}

VKAPI_ATTR VkResult VKAPI_CALL
vkQueueSubmit(VkQueue queue, uint32_t count, const VkSubmitInfo *infos, VkFence fence) {
    return queue == lostQueue ? VK_ERROR_DEVICE_LOST
                              : loader<PFN_vkQueueSubmit>("vkQueueSubmit")(queue, count, infos, fence);
}

VKAPI_ATTR VkResult VKAPI_CALL vkGetFenceStatus(VkDevice device, VkFence fence) {
    return device == lostDevice ? VK_ERROR_DEVICE_LOST
                                : loader<PFN_vkGetFenceStatus>("vkGetFenceStatus")(device, fence);
}

VKAPI_ATTR VkResult VKAPI_CALL vkQueuePresentKHR(VkQueue queue, const VkPresentInfoKHR *info) {
    if (queue == lostQueue) {
        return VK_ERROR_DEVICE_LOST;
    }
    const VkResult result = loader<PFN_vkQueuePresentKHR>("vkQueuePresentKHR")(queue, info);
    presented += result == VK_SUCCESS || result == VK_SUBOPTIMAL_KHR;
    return result;
}
}

namespace {
int failures = 0;

void expect(bool value, const std::string &message) {
    if (!value) {
        std::cerr << "FAILED: " << message << '\n';
        ++failures;
    }
}

void waitsLongerForDevicesThatDoNotLast() {
    detail::DeviceRecovery recovery;
    expect(recovery.nextAttempt(100) == 100, "The first device is not replaced at once");
    double date = recovery.nextAttempt(100);
    expect(date == 100.5, "The next one does not wait");
    for (int attempt = 0; attempt < 12; ++attempt) {
        const double next = recovery.nextAttempt(date);
        expect(next > date && next - date <= detail::DeviceRecovery::longestDelay, "It waits too long");
        date = next;
    }
    expect(recovery.nextAttempt(date + 61) == date + 61, "A device that lasted is not replaced at once");
}
} // namespace

int main() {
    waitsLongerForDevicesThatDoNotLast();

    const auto controller = std::make_shared<ViewController>();
    const auto control = std::make_shared<Switch>();
    SDLHost::Options options;
    options.title = "SDLLostDeviceTests";
    options.size = {200, 100};
    // Without validation: the device that seems lost goes on, and has not finished what it is taken from.
    const auto host = SDLHost::create(options, [&] {
        control->setFrame({20, 20, 63, 28});
        controller->view()->addSubview(control);
        return controller;
    });
    if (!host) {
        // CTest reads this as skipped: a machine without a Vulkan driver cannot run the host.
        return 77;
    }

    int losses = 0;
    int before = 0;
    int ticks = 0;
    int ticksBefore = 0;
    VkDevice first = VK_NULL_HANDLE;
    const auto lose = [&] {
        first = host->device()->device();
        lostQueue = host->device()->queue();
        lostDevice = first;
        before = presented;
        ticksBefore = ticks;
        ++losses;
        control->setOn(!control->isOn(), true);
    };
    const auto expectDrawn = [&](const std::string &when) {
        expect(host->device() && !host->device()->isLost(), "The lost device was not replaced " + when);
        expect(presented > before, "Nothing was drawn " + when);
        expect(ticks > ticksBefore + 5, "The scene stopped " + when);
    };
    const auto resize = [&] { SDL_SetWindowSize(host->window(), 320, 180); };

    // What happens at each count of the timer, 20 a second.
    host->contentWindow()->eventDispatcher()->addTimer(Timer::create(0.05, true, [&](Timer &) {
        switch (++ticks) {
            case 20:
                expect(presented > 0, "Nothing was drawn at first");
                lose();
                break;
            case 40:
                expectDrawn("the first time");
                // One that comes soon after waits half a second.
                lose();
                break;
            case 45:
                resize();
                break;
            case 70:
                expectDrawn("the second time");
                expect(
                    controller->view()->bounds().size == lightmorph::Size{320, 180}, "The size was missed"
                );
                refusedDevices = 1;
                lose();
                break;
            case 74:
                expect(presented == before, "It drew on a lost device");
                break;
            case 150:
                expect(refusedDevices == 0, "It did not try to make a device");
                expectDrawn("after one could not be made");
                host->close();
                break;
        }
    }));
    host->run();
    expect(losses == 3 && ticks == 150, "The window closed early");
    if (failures == 0) {
        std::cout << "SDL lost device tests passed\n";
    }
    return failures == 0 ? 0 : 1;
}
