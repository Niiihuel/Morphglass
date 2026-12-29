<!--
Created by ktiays on 2026/11/18.
Copyright (c) 2026 ktiays. All rights reserved.
-->

# KitGallery for Android

The iOS gallery (`Darwin/KitGalleryIOS/Gallery`) running natively on Android 8.0 (API 26) or later: Morphglass compiled with the Android NDK (`arm64-v8a`) and rendered by Lightmorph's Vulkan backend (`LightmorphVulkan`) into a full-screen edge-to-edge `SurfaceView`.

## Build and run

On first build, CMake automatically fetches Lightmorph into `External/Lightmorph` (or pass `-DMORPHGLASS_LIGHTMORPH_SOURCE_DIR=/path/to/Lightmorph` in Gradle CMake arguments to use a local checkout). Build and install on a connected Android device from `KitGallery/Android`:

```sh
cd KitGallery/Android
gradle assembleDebug
adb install -r app/build/outputs/apk/debug/app-debug.apk
adb shell am start -n io.github.niiihuel.kitgallery/.MainActivity
```

To bundle Khronos Vulkan Validation Layers into a Debug APK for validation runs:

```sh
gradle assembleDebug -PlightmorphValidationLayers="/path/to/vulkan-validation/android-binaries"
adb install -r app/build/outputs/apk/debug/app-debug.apk
adb shell am start -W -n io.github.niiihuel.kitgallery/.MainActivity --ez validation true
```

Release build:

```sh
gradle assembleRelease
```

## Launch intent extras

- `--es component "<name>"`: opens that component's page directly (for example `--es component "Visual Effect"`, `--es component "Control & Flex"`). Because `MainActivity` uses `singleTop` launch mode, sending a new `am start` intent while the app is running switches directly to the requested component page.
- `--es alert "<sample>"`: opens the Alert page and presents the named `AlertController` sample (for example `--es alert "Two Actions"`).
- `--es appearance "light"|"dark"`: overrides the system Light/Dark appearance.
- `--ez validation true`: enables `VK_LAYER_KHRONOS_validation` on Debug builds when validation layers are packaged.

## Architecture

- **`cmake/Android.cmake`**: builds `MorphglassAndroid` (`Platform/Android/MorphglassAndroidHost.cpp`) and the `libKitGalleryAndroid.so` shared library (`16 KB` ELF page-aligned for Android 15+). `KitGallery.resources` (and optionally a user-supplied `Morphglass.resources` archive when `MORPHGLASS_BUILD_SYSTEM_RESOURCES=ON`; see [`Documentation/SystemSymbols.md`](../../Documentation/SystemSymbols.md)) is embedded directly into static storage and read without runtime decompression or heap copies.
- **`Platform/Android`**:
  - `MorphglassHostView` (`SurfaceView` + `Choreographer.FrameCallback`) drives frame updates on the Android UI thread, pausing its `Choreographer` callback whenever no redraw, pending GPU luma readback, or scene animation is active, and resuming on input, redraw requests, inset changes, or surface events.
  - A thread of its own draws (`lightmorph::vulkan::RenderThread`), so that neither a long frame nor the pipelines of the first launch stop the UI thread. `adb shell setprop debug.morphglass.render_thread 0` draws on the UI thread again, to compare, and `debug.morphglass.frame_log 1` prints what each frame costs. Each frame is shown at the refresh that it is for, however long it took to draw: from Android 13 on the system says which one, and before `FrameTimes` works it out from the times of the display. `debug.morphglass.frame_pacing 0`, before the application starts, shows it as soon as it is ready.
  - `PerformanceHint` tells Android what each frame took in both threads, and in the graphics card from Android 15 on, and how long it may take, so that the clocks rise before a frame is lost. It does nothing before Android 13, on devices without support, and with `debug.morphglass.performance_hints 0` or `debug.morphglass.frame_pacing 0`. An emulator has sessions but no clocks to raise: `script/android/performance_hints.py` compares a connected phone without and with it in a minute.
  - Edge-to-edge `WindowInsets` (`systemBars | displayCutout`) and `RoundedCorner` radii map to `WindowScene` safe area insets and display corners in points (`px / density`); status bar and navigation bar icon contrast tracks `WindowScene::preferredStatusBarStyle()`, and system navigation bar visibility follows `WindowScene::prefersHomeIndicatorAutoHidden()`.
  - Multi-touch (including batched historical touch samples for accurate scroll and gesture velocity), stylus, hover, and scroll-wheel events translate from `MotionEvent` into Morphglass digitizer frames.
  - `HostAccessibility` answers TalkBack and other services for the scene, once the application calls `AndroidHost::connectAccessibility(env, hostView)`.
  - `FeedbackPerformerProvider` maps Morphglass impact, selection, notification, canvas, and click feedback generators to Android `HapticFeedbackConstants`.
  - System Back (`onBackPressed`) dismisses presented alerts/modals or pops the active `NavigationController` stack before exiting the Activity.
- **Platform services**:
  - **Text** (`Typeset/Platform/Android`): Android `Typeface` (variable weight 100–900 and italic), `TextPaint` linear subpixel measurement, ICU `BreakIterator` grapheme and word segmentation, and `Canvas.drawTextRun` HarfBuzz bidirectional shaping, locked via `AndroidBitmap_lockPixels` as premultiplied BGRA8.
  - **Vector symbols** (`Platform/Android/Images/PathRasterizer.cpp`): rasterized into `Bitmap.Config.ALPHA_8` surfaces through Android `Path` and `Canvas`.
  - **Image decoding** (`Platform/Android/Images/ImageDecoder.cpp`): native NDK `AImageDecoder` on Android 11+ (API 30+), falling back to `BitmapFactory` on API 26–29.
