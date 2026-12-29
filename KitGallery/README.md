# KitGallery

Native platform applications for previewing and exercising Morphglass components.

- `Darwin/KitGallery.xcodeproj`: AppKit application for macOS (`KitGallery`) and UIKit application for iOS (`KitGalleryIOS`).
- `Web`: the gallery running in a browser over Lightmorph's WebGPU or WebGL 2 backend. Build, serve, and watch it with `./script/run_web.sh` or `./script/build_and_run.sh --web` ([Web/README.md](Web/README.md)).
- `Android`: the gallery on Android 8.0 or later, rendered by Lightmorph's Vulkan backend ([Android/README.md](Android/README.md)).

## Component checks

Each page shows its component alone in the middle, and nothing else. When a component has a few forms, a segmented control over it chooses which one is shown, and a short line under it says what to do when that is not plain to see. A page is made of panes with `makeGalleryStage` (`Darwin/KitGallery/Gallery/Stage/GalleryStage.h`): add a pane for what the component does that the others do not show, not for each of its settings. Components that take a whole page, such as Navigation or Tab Bar Controller, have one of their own.

## macOS gallery

Open `Darwin/KitGallery.xcodeproj`, select the **KitGallery** scheme and **My Mac**, and run (⌘R). It is the gallery of every other platform, in a window of AppKit's; add `-component "<name>"` to the scheme's arguments to open a page.

The gallery covers **Picker View**, **Context Menu**, **Slider**, **Visual Effect** (`BlurEffect`, `VibrancyEffect`, `GlassEffect`, `GlassContainerEffect`), **Progress View**, **Activity Indicator**, **Stepper**, **Page Control**, **Tab Bar**, **Segmented Control**, **Switch**, **Liquid Lens**, **Control & Flex**, **Image View**, **View**, **Button**, **Text**, **Text Field**, **Scroll View**, **Navigation**, **Collection View**, **Alert**, **Route Picker**, and **Pointer**. The entire content area is one Morphglass view hierarchy; AppKit supplies only the window, system menu, and full-window `MorphglassHostView`.

`./script/build_and_run.sh` builds and launches the macOS app in Release (set `MORPHGLASS_BUILD_TYPE=Debug` for Debug). Optional modes include `--web`, `--verify`, `--debug`, `--logs`, and `--telemetry`.

## iOS gallery

Select **KitGalleryIOS** and an iPhone or iPad destination, then run. The interface is a Morphglass `SplitViewController` whose primary column is a `NavigationController` rooted at `GalleryListViewController`:

- It opens on the overview (`GalleryOverviewController`), with a photograph that a control on glass changes, and a tile for every component drawn by `makeGalleryTile`, under nine sections named for what the components are for. The sections are in `galleryCatalogSections`, which the website reads too, so a new component is added to one of them and gets a tile.
- Expanded on iPad or in a wide window, the list is a sidebar with the sections folded, a search, and the row of the component on show selected.
- Collapsed on iPhone, the overview covers the list, and the back button leads to it.

Launch with `-component "<name>"` (for example `-component Navigation`) to open a component page directly, or `-component Alert -alert "Two Actions"` to present an alert sample on launch.

`Platform/UIKit/MorphglassHostView` connects `WindowScene` to `CAMetalLayer`, converts touch, Pencil, and pointer input into Morphglass events, forwards safe area insets and traits, advances updates with `CADisplayLink`, and cancels input when the scene deactivates.

## Building dependencies

Install CMake and Xcode's Metal Toolchain. On first build, Xcode's dependency build phase automatically fetches Lightmorph into `External/Lightmorph` (set the `MORPHGLASS_LIGHTMORPH_SOURCE_DIR` build setting or environment variable to use an existing local Lightmorph checkout instead). The script compiles the CMake static libraries and `default.metallib` into Xcode's intermediates directory incrementally.
