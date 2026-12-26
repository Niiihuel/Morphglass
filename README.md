# UIKit

![UIKit controls with Liquid Glass lenses lifted on the tab bar, switch, and slider](Documentation/Images/UiUi.webp)

**UIKit** is a cross-platform C++20 UI framework in the style of Apple's UIKit, bringing its programming model, interaction feel, and visual craft to **iOS, macOS, Android, and the Web**.

It is based on [UiUi](https://github.com/ktiays/UiUi) by ktiays and is not affiliated with Apple. The code keeps UiUi's names — the `uiui` namespace, the `UiUi/` headers and the `UiUi::UiUi` CMake target — so that it does not clash with Apple's UIKit on iOS and changes move easily to and from UiUi.

Designed around the familiar architecture of Apple's UIKit — views, view controllers, responder chains, gesture arbitration, spring-driven animations, Dynamic Type, trait propagation, and glass/vibrancy materials — it pairs directly with [IPR](https://github.com/ktiays/IPR) for layer-tree GPU rendering (Metal, Vulkan, WebGPU, and WebGL 2) with no intermediate rendering abstraction:

- **UIKit-shaped hierarchy & navigation**: `View`, `Window`, `WindowScene`, `ViewController`, `NavigationController`, `SplitViewController`, `SheetPresentationController`, `AlertController`, `RoutePickerController`, and `CollectionView` (flow, compositional, list, and diffable data sources).
- **Native-feeling controls & materials**: `Button`, `Switch`, `Slider`, `Stepper`, `SegmentedControl`, `TabBar`, `PageControl`, `PickerView`, `TextField`, `TextView`, `SearchBar`, `StackView`, `Toolbar`, `TabBarController`, `PopoverPresentationController`, `TableView`, `Form`, `Table`, `CalendarView`, `DatePicker`, `SearchController`, `ColorPickerViewController`, `ScrollView`, `ContextMenuInteraction`, `PointerInteraction`, `FlexInteraction`, `LiquidLens`, and `VisualEffectView` (blur, vibrancy, and glass effects).
- **Fluid motion & gesture arbitration**: UIKit-style multi-touch and pointer routing, gesture recognizer failure dependencies and exclusions, in-process spring animations, and rubber-band scroll physics.
- **Cross-platform hosts & gallery**: ships with `KitGallery` running the same C++ UI across AppKit (macOS), UIKit (iOS), Android (Vulkan), and WebAssembly (WebGPU / WebGL 2).

## Dependencies and quick start

UIKit depends on [IPR](https://github.com/ktiays/IPR) for layer-tree rendering. You only need to clone this repository — the build fetches IPR automatically into the git-ignored `External/IPR` directory on first configure:

```sh
cmake -S . -B .build/debug -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=OFF -DUIUI_BUILD_APPKIT=OFF
cmake --build .build/debug
ctest --test-dir .build/debug --output-on-failure
```

Release build and tests:

```sh
cmake -S . -B .build/release -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF -DUIUI_BUILD_APPKIT=OFF
cmake --build .build/release
ctest --test-dir .build/release --output-on-failure
```

### Managing the IPR dependency

- **Automatic fetch (default)**: CMake, Xcode (`KitGallery.xcodeproj`), Android Gradle, and `script/web/build.py` all look for IPR at `External/IPR` and invoke `script/fetch_ipr.py` automatically when it is absent (shallow clone of `https://github.com/ktiays/IPR.git` at the commit [`Patches/IPR`](Patches/IPR/README.md) applies to, with those patches).
- **Manual fetch or update**:
  ```sh
  python3 script/fetch_ipr.py            # fetch External/IPR if missing
  python3 script/fetch_ipr.py --update   # update External/IPR to latest ref
  ```
- **Pinning a branch, tag, or commit**: pass `-DUIUI_IPR_GIT_TAG=<ref>` (or set `UIUI_IPR_GIT_TAG`) and optionally `-DUIUI_IPR_GIT_REPOSITORY=<url>`.
- **Using an existing local IPR checkout** (for dual-repo development or offline builds): pass `-DUIUI_IPR_SOURCE_DIR=/path/to/IPR` to CMake, or set the `UIUI_IPR_SOURCE_DIR` environment variable / Xcode build setting / `--ipr` flag. Pass `-DUIUI_FETCH_IPR=OFF` (or `--no-fetch` for Web) to disable automatic network fetching.
- **Embedding UIKit in a parent CMake project**: add it with `add_subdirectory` and link `UiUi::UiUi`; if your project already defines an `IPRCore` target, UIKit reuses it without fetching another copy.

### Build options

- `BUILD_TESTING` controls IPR tests; `UIUI_BUILD_TESTS` controls UIKit tests.
- System symbols are [Phosphor](https://phosphoricons.com)'s outlines, compiled into `UiUi.resources`. To use another set, pass `-DUIUI_SYSTEM_SYMBOLS_DIR=<path>`; with `-DUIUI_BUILD_SYSTEM_RESOURCES=OFF`, `Image::systemNamed` returns null and icons fall back to text (see [Documentation/SystemSymbols.md](Documentation/SystemSymbols.md) for format and licensing guidance).
- To generate a `compile_commands.json` database for `clangd` on macOS:
  ```sh
  cmake -S . -B .build/macos -DCMAKE_BUILD_TYPE=Debug -DCMAKE_OSX_DEPLOYMENT_TARGET=14.0 \
      -DBUILD_TESTING=OFF -DUIUI_BUILD_APPKIT=ON -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
  ```

## Architecture and ownership

Public headers live under `include/UiUi/` with matching component directories under `Source/`; each view component keeps its private helpers isolated in its directory.

- **Ownership & threading**: Construct views and controls with `std::make_shared`. Views strongly own their subviews and backing IPR layers with weak parent references. All UI, layout, layer, and event operations run serially on the owning UI thread.
- **Layout**: UIKit uses direct frame-based layout (`layoutSubviews` and `sizeThatFits`) rather than Auto Layout. Bounds changes invalidate layout and request an IPR redraw.
- **Rendering boundary**: UIKit owns views, controls, traits, gestures, and in-process animations, committing each frame's values directly to IPR layers. See [IPR's architecture overview](https://github.com/ktiays/IPR/blob/main/Documentation/Architecture.md) for the rendering pipeline.
- **Colors & traits**: `Color` supports fixed values and dynamic colors resolved against a `TraitCollection` (including light/dark mode and high contrast), propagating automatically from `WindowScene` down through windows, view controllers, and views.
- **Events & gestures**: `WindowScene` manages multi-window hit testing, responder chains, touches, hover, scroll, transform, key events, and gesture recognizer arbitration (failure dependencies, exclusions, delayed delivery, and cancellation). Call `BehaviorSettings::setDesktopInteractionEnabled(true)` to opt into desktop interaction adaptations.
- **Animations**: `uiui::Spring` (`include/UiUi/Animation/Spring.h`, adapted from [Respring](https://github.com/ktiays/Respring)) drives spring animations, `FlexInteraction`, lens motion, and view/controller transitions on each display frame.

```cpp
uiui::Spring spring = uiui::Spring::fromSettlingDuration(0.5, 0.8);
double position = 0;
double velocity = 0;
spring.update(position, velocity, 100, 1.0 / 60.0);
```

## Platform hosts and KitGallery

`KitGallery` is the cross-platform component gallery exercising the full UIKit catalog:

- **macOS & iOS**: Open [`KitGallery/Darwin/KitGallery.xcodeproj`](KitGallery/Darwin/KitGallery.xcodeproj), select **KitGallery** (macOS) or **KitGalleryIOS** (iPhone / iPad), and run (**⌘R**). Or build and launch on macOS with `./script/build_and_run.sh`. See [KitGallery/README.md](KitGallery/README.md).
- **Web (WebGPU & WebGL 2)**: Build, serve, and watch the WebAssembly gallery with `./script/run_web.sh` (or `./script/build_and_run.sh --web`). See [KitGallery/Web/README.md](KitGallery/Web/README.md).
- **Linux (Vulkan)**: The gallery runs in an SDL 3 window, with text and paths drawn by Pango and Cairo. On Arch Linux the packages are `cmake ninja clang python sdl3 pango vulkan-headers vulkan-icd-loader shaderc`, and `inter-font` or `adwaita-fonts` for the typeface closest to Apple's. GNOME also needs `libdecor` for the window's title bar.
  ```sh
  cmake -G Ninja -S . -B .build/linux -DCMAKE_BUILD_TYPE=Release -DUIUI_BUILD_SDL=ON
  cmake --build .build/linux
  .build/linux/KitGallery                  # or with a page: KitGallery "Route Picker"; a Debug build misses frames at 120 Hz
  ```
  To release, `script/build_release.sh record` makes a gallery that records which code runs. Use it for a while, quit it, and run `script/build_release.sh`: link-time optimization and that profile take about a tenth of the time and of the size away.
- **Android (Vulkan)**: Build and install the Vulkan-backed Android gallery from `KitGallery/Android/`. See [KitGallery/Android/README.md](KitGallery/Android/README.md).

## Third-party components

See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) for third-party license notices (Respring, IPR, `stb_image`, and vector symbol licensing notes).

## License

UIKit is released under the [MIT License](LICENSE), as UiUi is.
