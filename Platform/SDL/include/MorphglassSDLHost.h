//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Application/Window.h"
#include "Morphglass/Application/WindowScene.h"
#include "Morphglass/Controllers/ViewController.h"
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>

struct SDL_Window;

namespace lightmorph::vulkan {
class Device;
} // namespace lightmorph::vulkan

namespace morphglass {

// A desktop window (Linux, Windows) showing a window scene: an SDL 3 window rendered by Lightmorph's Vulkan
// backend. The application, its views and every method here belong to the main thread; what is seen is drawn
// on another one, except when a filter or a content of the application's cannot be
// (`lightmorph::vulkan::registeredFactoriesAcceptFrozenInput`, or MORPHGLASS_RENDER_THREAD=0 in the
// environment).
class SDLHost final {
    public:
    // How much of the renderer to prepare in advance. A window with a fixed purpose can leave the less
    // common pipelines for their first use, or make only those it actually draws with.
    enum class Pipelines { All, FirstFrame, OnDemand };

    struct Options {
        std::string title;
        // The window's initial content size, in points.
        lightmorph::Size size{1000, 720};
        // Requires the Khronos validation layer.
        bool enablesValidation = false;
        // Of a computer's two graphics cards, whether to draw with the integrated one, which takes less memory
        // and power and starts sooner, or with the discrete one, which is faster. The system's otherwise: the
        // one that draws its desktop, or the one its user chose for the application.
        std::optional<bool> prefersLowPower;
        // The system's appearance otherwise.
        std::optional<UserInterfaceStyle> appearanceOverride;
        // A television's scene (UserInterfaceIdiom::TV), which the window shows whole at any size, and which
        // the arrows of a keyboard, a remote or a gamepad use.
        bool isTelevision = false;
        // Space the content keeps free at the window's edges, such as under its title bar.
        EdgeInsets safeAreaInsets;
        // A window of the application's to show the scene in, such as a panel of the desktop, instead of a
        // new one, made with `createWindow`. It needs SDL_WINDOW_VULKAN; with SDL_WINDOW_TRANSPARENT, what the
        // content does not cover shows what is behind. The application destroys it, after the host.
        SDL_Window *window = nullptr;
        Pipelines pipelines = Pipelines::All;
    };

    // SDL_CreateWindowWithProperties, for the application's own windows. SDL's loads the drivers of every graphics
    // card, and so wakes one that sleeps, for seconds. Null when SDL makes none: SDL_GetError says why.
    static SDL_Window *createWindow(uint32_t properties);

    // Where all the glass of the program is between clear (0) and tinted (1): the Liquid Glass slider of a Mac's
    // settings, which no desktop of Linux has. It starts at 0.5, which is the look of a Mac's until it is moved.
    static void setGlassTintAmount(double amount);

    // Opens a window showing the controller `makeRootViewController` returns, which is called once the scene
    // has its size and traits. Null when the system offers no window or no Vulkan device, which is reported.
    static std::shared_ptr<SDLHost>
    create(const Options &options, std::function<std::shared_ptr<ViewController>()> makeRootViewController);

    ~SDLHost();

    SDLHost(const SDLHost &) = delete;

    SDLHost &operator=(const SDLHost &) = delete;

    // Handles input and draws until the window is closed or `close` is called.
    void run();

    void close();

    const std::shared_ptr<WindowScene> &windowScene() const;

    const std::shared_ptr<Window> &contentWindow() const;

    SDL_Window *window() const;

    // The thread that draws uses it while the host lives: only what never changes of it, such as its
    // capabilities, may be read. Another one takes its place when the graphics card is reset or taken away:
    // ask for it each time.
    lightmorph::vulkan::Device *device() const;

    private:
    SDLHost();

    struct State;
    std::unique_ptr<State> state_;
};

} // namespace morphglass
