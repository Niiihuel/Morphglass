<div align="center">

# Morphglass

**Interfaces with the look, the feel and the motion of Apple's, in C++20, for desktop, mobile and the web.**

**[morphglass.pages.dev](https://morphglass.pages.dev/)**

[![Build](https://img.shields.io/github/actions/workflow/status/Niiihuel/Morphglass/build.yml?branch=main&label=build)](https://github.com/Niiihuel/Morphglass/actions/workflows/build.yml)
[![Version](https://img.shields.io/github/v/release/Niiihuel/Morphglass?label=version&color=0088ff)](https://github.com/Niiihuel/Morphglass/releases)
[![C++20](https://img.shields.io/badge/C%2B%2B-20-0088ff?logo=cplusplus&logoColor=white)](CMakeLists.txt)
[![Platforms](https://img.shields.io/badge/platforms-iOS%20%7C%20macOS%20%7C%20Android%20%7C%20Web%20%7C%20Linux%20%7C%20Windows-6155f5)](#platform-hosts-and-kitgallery)
[![MIT License](https://img.shields.io/github/license/Niiihuel/Morphglass?color=34c759)](LICENSE)
[![Stars](https://img.shields.io/github/stars/Niiihuel/Morphglass?style=flat&logo=github&color=ffcc00)](https://github.com/Niiihuel/Morphglass/stargazers)
[![Sponsor](https://img.shields.io/badge/sponsor-%E2%9D%A4-ff2d55?logo=githubsponsors&logoColor=white)](https://github.com/sponsors/Niiihuel)

![Morphglass controls with Liquid Glass lenses lifted on the tab bar, switch, and slider](Documentation/Images/Morphglass.webp)

</div>

> [!WARNING]
> **Morphglass and its engine, Lightmorph, are not stable until version 1.0.0.** Both are under active development: any version before it may change or remove parts of the API, and change how things look and behave, without a period of deprecation. Stay on one version (`GIT_TAG`), and read [what changes in the next one](https://github.com/Niiihuel/Morphglass/releases) before moving to it.

**Morphglass** is a cross-platform C++20 UI framework in the style of Apple's UIKit, bringing its programming model, interaction feel, and visual craft to **iOS, macOS, Android, the Web, Linux, and Windows**, and to **televisions** with a remote (tvOS, Android TV and Linux).

[![Play the film of Morphglass, two minutes long](Documentation/Images/Film.webp)](https://morphglass.pages.dev/docs/introduction/#film)

Designed around the familiar architecture of Apple's UIKit — views, view controllers, responder chains, gesture arbitration, spring-driven animations, Dynamic Type, trait propagation, and glass/vibrancy materials — it pairs directly with [Lightmorph](https://github.com/Niiihuel/Lightmorph) for layer-tree GPU rendering (Metal, Vulkan, WebGPU, and WebGL 2) with no intermediate rendering abstraction:

- **UIKit-shaped hierarchy & navigation**: `View`, `Window`, `WindowScene`, `ViewController`, `NavigationController`, `SplitViewController`, `SheetPresentationController`, `AlertController`, `RoutePickerController`, and `CollectionView` (flow, compositional, list, and diffable data sources).
- **Native-feeling controls & materials**: `Button`, `Switch`, `Slider`, `Stepper`, `SegmentedControl`, `TabBar`, `PageControl`, `PickerView`, `TextField`, `TextView`, `SearchBar`, `StackView`, `Toolbar`, `TabBarController`, `PopoverPresentationController`, `DeviceCardController`, `WelcomeController`, `ControlTile`, `ControlSlider`, `Dock`, `WidgetBoard`, `WindowButtons`, `NotificationList`, `HandwritingView`, `TableView`, `Form`, `Table`, `CalendarView`, `DatePicker`, `SearchController`, `Chart`, `ColorPickerViewController`, `ScrollView`, `PlayerView`, `NowPlayingView`, `FaceScanView`, `ContextMenuInteraction`, `PointerInteraction`, `FlexInteraction`, `LiquidLens`, and `VisualEffectView` (blur, vibrancy, and glass effects).
- **Fluid motion & gesture arbitration**: UIKit-style multi-touch and pointer routing, gesture recognizer failure dependencies and exclusions, in-process spring animations, and rubber-band scroll physics.
- **Text input of each system**: fields and text views type with the keyboards of iOS, Android, macOS, the browser and the desktop, with their input methods, corrections, accents and pasteboard, and each field asks for the keys it wants and says what it is, so that the system fills in saved passwords and codes (`TextInputTraits`). An application may put a bar over the keyboard (`inputAccessoryView`) or keys of its own in its place (`inputView`).
- **Accessibility**: views tell their labels, values, traits and actions as UIKit's do. Screen readers read and operate them on Linux (Orca), Windows (Narrator), macOS and iOS (VoiceOver), Android (TalkBack) and the web.
- **Cross-platform hosts & gallery**: ships with `KitGallery` running the same C++ UI across AppKit (macOS), UIKit (iOS), Android, Linux and Windows (Vulkan), and WebAssembly (WebGPU / WebGL 2).

## Using it in an application

[`Example/Hello`](Example/Hello) is the smallest application for the desktop. In a project of its own, CMake 3.28 or later fetches Morphglass and the engine:

```cmake
include(FetchContent)
set(MORPHGLASS_BUILD_SDL ON) # The host for Linux and Windows, Morphglass::SDL.
FetchContent_Declare(morphglass GIT_REPOSITORY https://github.com/Niiihuel/Morphglass.git GIT_TAG v0.0.15 EXCLUDE_FROM_ALL)
FetchContent_MakeAvailable(morphglass)

add_executable(Hello main.cpp)
target_link_libraries(Hello PRIVATE Morphglass::SDL)
morphglass_add_system_resources(Hello) # The icons, beside the executable, and on Windows the libraries of SDL and AccessKit.
```

The other platforms have a host each: `Morphglass::AppKit`, `Morphglass::UIKit`, `Morphglass::Android` and `Morphglass::Web`. KitGallery shows how to use every one. The web and Android builds carry only the icons that the code names; `MORPHGLASS_SYMBOL_SCAN_DIRS`, set before Morphglass is added, lists the application's folders to look in too.

`MediaPlayer::open` plays a file or an address with what each platform has, for a `PlayerView` or a `NowPlayingView`: AVFoundation, Android's `MediaPlayer`, the browser's `<video>`, or FFmpeg on the desktop. The engine draws each picture from where its decoder left it, so a video in 4K at 60 frames costs the processor little.

```cpp
auto video = morphglass::PlayerView::create(morphglass::MediaPlayer::open("https://example.com/video.mp4"));
```

## Platform hosts and KitGallery

`KitGallery` is the cross-platform component gallery exercising the full Morphglass catalog:

- **macOS & iOS**: Open [`KitGallery/Darwin/KitGallery.xcodeproj`](KitGallery/Darwin/KitGallery.xcodeproj), select **KitGallery** (macOS) or **KitGalleryIOS** (iPhone / iPad), and run (**⌘R**). Or build and launch on macOS with `./script/build_and_run.sh`. See [KitGallery/README.md](KitGallery/README.md).
- **Web (WebGPU & WebGL 2)**: Build, serve, and watch the WebAssembly gallery with `./script/run_web.sh` (or `./script/build_and_run.sh --web`). See [KitGallery/Web/README.md](KitGallery/Web/README.md).
- **Linux (Vulkan)**: The gallery runs in an SDL 3 window, with text and paths drawn by Pango and Cairo. On Arch Linux the packages are `cmake ninja clang python sdl3 pango vulkan-headers vulkan-icd-loader shaderc`, and `inter-font` or `adwaita-fonts` for the typeface closest to Apple's. With `libwebp` and `dbus`, which most systems have, it also reads WebP images and whether the desktop asks for less motion. GNOME also needs `libdecor` for the window's title bar. `SDLHost::Options::window` shows the interface in a window that the application made, such as a panel of a desktop shell.
  ```sh
  cmake -G Ninja -S . -B .build/linux -DCMAKE_BUILD_TYPE=Release -DMORPHGLASS_BUILD_SDL=ON
  cmake --build .build/linux
  .build/linux/KitGallery                  # or with a page: KitGallery "Route Picker"; a Debug build misses frames at 120 Hz
  ```
  To release, `script/build_release.sh record` makes a gallery that records which code runs. Use it for a while, quit it, and run `script/build_release.sh`: link-time optimization and that profile take about a tenth of the time and of the size away.
- **Windows (Vulkan)**: The same window, with text and paths drawn by DirectWrite and Direct2D, on Windows 10 version 1903 or later. It is young: it has run on Windows Server with a software driver, and not yet on a computer with a graphics card. It takes Visual Studio with its Clang tools, Python, the [Vulkan SDK](https://vulkan.lunarg.com/sdk/home#windows) and SDL 3.4's [development files for Visual C++](https://github.com/libsdl-org/SDL/releases).
  ```sh
  cmake -S . -B .build/windows -T ClangCL -DMORPHGLASS_BUILD_SDL=ON -DSDL3_DIR=C:/SDL3-3.4.22/cmake
  cmake --build .build/windows --config Release --parallel
  .build/windows/Release/KitGallery
  ```
- **Android (Vulkan)**: Build and install the Vulkan-backed Android gallery from `KitGallery/Android/`. See [KitGallery/Android/README.md](KitGallery/Android/README.md).

## Building it

Morphglass depends on [Lightmorph](https://github.com/Niiihuel/Lightmorph) for layer-tree rendering. You only need to clone this repository — the build fetches Lightmorph automatically into the git-ignored `External/Lightmorph` directory on first configure:

```sh
cmake -S . -B .build/debug -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=OFF -DMORPHGLASS_BUILD_APPKIT=OFF
cmake --build .build/debug
ctest --test-dir .build/debug --output-on-failure
```

Release build and tests:

```sh
cmake -S . -B .build/release -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF -DMORPHGLASS_BUILD_APPKIT=OFF
cmake --build .build/release
ctest --test-dir .build/release --output-on-failure
```

### Managing the Lightmorph dependency

- **Automatic fetch (default)**: CMake, Xcode (`KitGallery.xcodeproj`), Android Gradle, and `script/web/build.py` all look for Lightmorph at `External/Lightmorph` and invoke `script/fetch_lightmorph.py` automatically when it is absent (shallow clone of `https://github.com/Niiihuel/Lightmorph.git` at the commit `CMakeLists.txt` names).
- **Manual fetch or update**:
  ```sh
  python3 script/fetch_lightmorph.py            # fetch External/Lightmorph if missing
  python3 script/fetch_lightmorph.py --update   # update External/Lightmorph to latest ref
  ```
- **Pinning a branch, tag, or commit**: pass `-DMORPHGLASS_LIGHTMORPH_GIT_TAG=<ref>` (or set `MORPHGLASS_LIGHTMORPH_GIT_TAG`) and optionally `-DMORPHGLASS_LIGHTMORPH_GIT_REPOSITORY=<url>`.
- **Using an existing local Lightmorph checkout** (for dual-repo development or offline builds): pass `-DMORPHGLASS_LIGHTMORPH_SOURCE_DIR=/path/to/Lightmorph` to CMake, or set the `MORPHGLASS_LIGHTMORPH_SOURCE_DIR` environment variable / Xcode build setting / `--lightmorph` flag. Pass `-DMORPHGLASS_FETCH_LIGHTMORPH=OFF` (or `--no-fetch` for Web) to disable automatic network fetching.
- **Embedding Morphglass in a parent CMake project**: add it with `add_subdirectory` and link `Morphglass::Morphglass`; if your project already defines a `LightmorphCore` target, Morphglass reuses it without fetching another copy.

### Build options

- `BUILD_TESTING` controls Lightmorph tests; `MORPHGLASS_BUILD_TESTS` controls Morphglass tests.
- `MORPHGLASS_BUILD_FFMPEG=ON` adds `Morphglass::FFmpeg`, the desktop's `MediaPlayer::open`, with FFmpeg 7.1 or later and SDL 3. `KitGallery "Video Player" <file>` tries it. FFmpeg is linked dynamically and keeps its own license, the LGPL or the GPL as it was built.
- System symbols are [Phosphor](https://phosphoricons.com)'s outlines, compiled into `Morphglass.resources`. To use another set, pass `-DMORPHGLASS_SYSTEM_SYMBOLS_DIR=<path>`; with `-DMORPHGLASS_BUILD_SYSTEM_RESOURCES=OFF`, `Image::systemNamed` returns null and icons fall back to text (see [Documentation/SystemSymbols.md](Documentation/SystemSymbols.md) for format and licensing guidance).
- To generate a `compile_commands.json` database for `clangd` on macOS:
  ```sh
  cmake -S . -B .build/macos -DCMAKE_BUILD_TYPE=Debug -DCMAKE_OSX_DEPLOYMENT_TARGET=14.0 \
      -DBUILD_TESTING=OFF -DMORPHGLASS_BUILD_APPKIT=ON -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
  ```

## Architecture and ownership

Public headers live under `include/Morphglass/` with matching component directories under `Source/`; each view component keeps its private helpers isolated in its directory.

- **Ownership & threading**: Construct views and controls with `std::make_shared`. Views strongly own their subviews and backing Lightmorph layers with weak parent references. All UI, layout, layer, and event operations run serially on the owning UI thread.
- **Layout**: Morphglass uses direct frame-based layout (`layoutSubviews` and `sizeThatFits`) rather than Auto Layout. Bounds changes invalidate layout and request a Lightmorph redraw.
- **Rendering boundary**: Morphglass owns views, controls, traits, gestures, and in-process animations, committing each frame's values directly to Lightmorph layers. See [Lightmorph's architecture overview](https://github.com/Niiihuel/Lightmorph/blob/main/Documentation/Architecture.md) for the rendering pipeline.
- **Colors & traits**: `Color` supports fixed values and dynamic colors resolved against a `TraitCollection` (including light/dark mode and high contrast), and the traits also say whether the person asked the system for less motion, less transparency or more contrast, which every component follows. They propagate automatically from `WindowScene` down through windows, view controllers, and views.
- **Language**: the library writes some words by itself ("Cancel", "Paste", what a screen reader says of a symbol). They are in English until the application calls `Localization::setLanguage("es")`; for a language that the library does not have, `Localization::setTranslator` gives its words.
- **Files & photos**: `FilePicker::open` and `FilePicker::save` show the system's own window on every platform and give back names and contents, so applications need no code of each system.
- **Events & gestures**: `WindowScene` manages multi-window hit testing, responder chains, touches, hover, scroll, transform, key events, and gesture recognizer arbitration (failure dependencies, exclusions, delayed delivery, and cancellation). Call `BehaviorSettings::setDesktopInteractionEnabled(true)` to opt into desktop interaction adaptations.
- **Animations**: `morphglass::Spring` (`include/Morphglass/Animation/Spring.h`, adapted from [Respring](https://github.com/ktiays/Respring)) drives spring animations, `FlexInteraction`, lens motion, and view/controller transitions on each display frame.

```cpp
morphglass::Spring spring = morphglass::Spring::fromSettlingDuration(0.5, 0.8);
double position = 0;
double velocity = 0;
spring.update(position, velocity, 100, 1.0 / 60.0);
```

## Contributing

Bug reports, fixes and work on any of the six platforms are welcome, in English or Spanish. So are AI tools, as long as a person understands the work, says that they were used and answers for it. Read [CONTRIBUTING.md](CONTRIBUTING.md) ([en español](CONTRIBUTING.es.md)) before opening a pull request.

## Support

If Morphglass is useful to you, a star helps others find it, and [a sponsorship](https://github.com/sponsors/Niiihuel) helps me keep working on it.

## Star history

<a href="https://www.star-history.com/?repos=Niiihuel%2FMorphglass&type=date&legend=top-left">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="https://api.star-history.com/chart?repos=Niiihuel%2FMorphglass&type=date&legend=top-left&theme=dark">
    <img alt="Morphglass's stars over time" src="https://api.star-history.com/chart?repos=Niiihuel%2FMorphglass&type=date&legend=top-left" width="640">
  </picture>
</a>

## License

Morphglass is released under the [MIT License](LICENSE). [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) credits the work it builds on, with the licenses of its components and symbols. It is not affiliated with Apple.
