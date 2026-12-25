# Roadmap

UIKit is a cross-platform interface kit built on [UiUi](https://github.com/ktiays/UiUi). It keeps UiUi's Apple-faithful look and behavior, and adds native Linux and Windows hosts, text input, accessibility and the components UiUi does not have yet.

This document records what was decided, why, and what is done. Update it in the commit that changes any of it.

## Rules

- **One gallery everywhere.** KitGallery is the demo and the test bed on every platform. A new component gets one page, laid out like the existing ones: `listPage` sections, `GalleryRow` samples, and a hero card where it helps. It never gets a design of its own.
- **Names.** The product is UIKit. The `uiui` namespace, `include/UiUi` and the CMake targets keep their names: `UIKit` would clash with Apple's framework on iOS, and a rename would make every exchange with UiUi a conflict.
- **Branches.** `main` follows UiUi. `airplay` holds only what can be proposed to UiUi (the route picker and general fixes) and never mentions this product. `uikit` is this product and merges `airplay`.
- **Licenses.** UiUi's MIT license and copyright notices stay. Anything added goes in `THIRD_PARTY_NOTICES.md`.
- **Say what was tested.** Per platform: not tried, compiled, or run. macOS and iOS need a Mac and are never assumed to work from Linux.

## Decisions

### One SDL3 host for Linux and Windows

Apple platforms, Android and the web keep UiUi's own hosts. Linux and Windows share one host over SDL 3.4 (zlib license), in `Platform/SDL`.

SDL covers what a host needs and would otherwise be written twice: Wayland, X11 and Win32 windows, Vulkan surfaces, pointer, touch and pen input, high density displays, clipboard, cursors and input methods. Facts from its documentation that shape the host:

| Topic | What SDL does | What the host does |
| --- | --- | --- |
| Scale | On Wayland and macOS the window's size is in points and its pixel density is 2 on a 2x display. On Windows and X11 the size is already in pixels, the density is 1 and the display scale is 2 | Uses `SDL_GetWindowSizeInPixels` for the swapchain and `SDL_GetWindowDisplayScale` for points, and converts every event's position with both |
| Resizing | On Windows the event loop blocks while the window is dragged or resized | Draws from an event watch on `SDL_EVENT_WINDOW_EXPOSED`, which SDL sends on the main thread |
| Vulkan | Gives the instance extensions; the surface must be destroyed before the window | Passes the extensions to IPR's device and hands it the surface |
| Input methods | Reports the composition and candidates; the hint that says who draws them must be set before `SDL_Init` | Draws the composition in the text field and leaves the candidates to the system |
| Decorations | GNOME needs libdecor for the title bar | Documents it as a runtime dependency |

**Known limit: no news of lifted fingers on Wayland.** SDL does not implement `axis_stop`, so a trackpad scroll ends when no event came for a while and its content stops instead of coasting. To be solved in the host by ending the sequence sooner and keeping its velocity.

**Known limit: compositors without `fifo-v1`.** SDL prefers XWayland there, for performance. `SDL_VIDEO_DRIVER=wayland` overrides it.

**Known limit: input methods on Wayland cannot see the text around the caret.** SDL never sends `set_surrounding_text` and ignores `delete_surrounding_text` (checked in the sources of 3.4.22 and of the 3.5.2 preview). Composing Chinese, Japanese, Korean and accents works. What does not work is an input method that edits text already committed, such as reconverting a word, or predictions that depend on what precedes the caret. If that matters, the way out is to bind `zwp_text_input_v3` on SDL's `wl_display` for that one feature, or to contribute it to SDL. It is no reason to write a second host.

**Title bars.** The host draws no title bar and leaves it to the compositor. One that extends the window's first row of pixels into its bar would smear whatever touches the top edge, so the content keeps `SDLHost::Options::safeAreaInsets` free, 10 points in the gallery.

### Text on Linux: Pango and Cairo

Typeset needs shaping, line breaking, bidirectional text, font fallback, hit testing, carets and truncation. Pango has all of it and maps onto `TextLayout` almost one to one; Cairo rasterizes both text and vector paths. They are linked dynamically (Pango is LGPL-2.0-or-later, Cairo LGPL-2.1 or MPL-1.1) and are present on any desktop Linux. HarfBuzz, FreeType, FriBidi and ICU directly would mean writing the paragraph layout by hand.

The browser build already lays out lines over nine functions of the page's canvas (measure, segment, draw). Linux implements those nine with Pango and Cairo and shares everything above them, so both break lines alike and a fix reaches both. What that costs, to be settled with `TextView` (stage 5): a long paragraph is measured again for each line (16,000 characters take about 0.7 s in a debug build), a line of several styles places its runs in logical order even in right-to-left text, and justified text is set flush left. `Font::named` finds no face on Linux or the web.

The system font is Inter where installed, else Adwaita Sans, which derives from it, else the desktop's UI font. Neither is bundled.

### Text on Windows: DirectWrite

DirectWrite, Direct2D and WIC come with the system, so Windows adds no text or image dependency.

### Images on Linux: stb_image

The web build already decodes with `stb_image`; Linux uses the same code, with the current version of the library in `ThirdParty/stb`.

### Icons: Phosphor

`Image::systemNamed` takes Apple's symbol names, and Apple's license forbids its artwork outside its platforms. Phosphor (MIT) draws them everywhere: its strokes at the size of a text symbol match the weights of Apple's. `script/resources/import_phosphor.py` holds the correspondence. The gallery's wallpapers are CC0 photographs in the spirit of Apple's, which cannot be redistributed either; `THIRD_PARTY_NOTICES.md` lists them.

### Accessibility: AccessKit

SDL exposes no accessibility tree. AccessKit's C library has a UI Automation adapter for Windows and an AT-SPI adapter for Linux, and its SDL example uses SDL3. Two constraints for our side: on Linux it calls the handlers **from another thread**, and on Windows its adapter must exist **before the window is first shown**, so windows are created hidden. Apple, Android and the web have native trees and need their own bridge from the same view properties.

### Changes to IPR

IPR, the rendering engine, is a separate repository that the build fetches. Its Vulkan backend only accepted Android windows. Our changes live as patches in `Patches/IPR`, applied by `script/fetch_ipr.py` on top of a pinned commit, until there is a fork or they are accepted upstream.

## Stages

Each stage ends with something visible in the gallery, its tests, and local commits.

| # | Stage | Done when | State |
| --- | --- | --- | --- |
| 0 | Route picker, product name, web gallery | The picker's page follows the gallery's design | Done |
| 1 | Linux window: SDL3 host, IPR's Vulkan on Linux, pointer, touch, wheel and keys | A scene of controls draws and responds under a Wayland compositor with Vulkan validation clean | Done |
| 2 | Linux text, images, paths and resources | The whole gallery runs on Linux and the two tests that fail there for lack of text and resources pass | Done |
| 3 | Windows: the same host, DirectWrite, Direct2D and WIC | The gallery compiles in CI and runs on a Windows machine | Pending |
| 4 | Text input: `TextField`, clipboard, input methods, focus | Typing, selecting, copying and composing work on Linux and the web, then on Windows, Android and Apple | Done on Linux and the web; what is left is below |
| 5 | `TextView` and `SearchBar` | Built on stage 4's editing core | Pending |
| 6 | Accessibility | Orca reads and operates the gallery on Linux, Narrator on Windows | Pending |
| 7 | More components, below | One gallery page each | Pending |
| 8 | Performance | Measured before and after on a page of 40 switches | Pending |
| 9 | Continuous integration | GitHub Actions builds every platform and runs the tests on Linux, Windows and macOS | Written in `.github/workflows/build.yml`; only its Linux job was rehearsed, in a container |

For stage 9: LeakSanitizer cannot follow the offsets Fontconfig keeps instead of pointers and reports its patterns as leaks, so the Linux job needs the suppression `leak:fontconfig`. The text engine's memory does not grow between 500 and 4,000 layouts. On a machine with an NVIDIA card its driver's own leaks show too.

The workflow's Windows job builds only the core, whose text and images do nothing there until stage 3. Its Apple job opens the iOS gallery in the simulator and keeps captures of three pages.

### Text input (stage 4)

`TextField` edits through `Source/Text/TextEditing/TextEditor`, which knows nothing of views, so that `TextView` can use it too. The first responder says it takes text by being a `TextInput`; each host then turns on its system's text input, places it at the caret and sends what is typed or composed. Keys that type nothing keep arriving as key events. The browser host does it with an invisible `<input>` at the caret, because browsers type, compose and open their keyboards only for an element.

Left to do:

- The keyboards of Android, iOS and macOS: their hosts do not look at `WindowScene::textInput` yet, so a field there only takes shortcuts and arrows. Windows shares the SDL host and is not tried.
- Selecting with a finger: handles, the magnifier and the edit menu. A finger places the caret and selects as a mouse does.
- Undo, which comes with `UndoManager` in stage 7.
- Composing with a real input method. The tests send the events one produces, and Chromium's own composition was driven, but none was run on Linux.
- The rounded field's radius, insets and height are Apple's as remembered, not measured.
- The marks `shortcut:` in `TextEditor.cpp` and `TextField.cpp`: words in scripts without spaces, bullets for emoji, and the selection of text that mixes directions.

### Components missing from UiUi (stage 7)

In order: `EditMenu`, `TabBarController`, `StackView`, `RefreshControl`, `Popover`, `SearchController`, `DatePicker`, `ColorPicker`, `PageViewController`, `UndoManager`, key commands, a focus system, drag and drop. The reduce motion and reduce transparency settings come with stage 6.

### Performance (stage 8)

A switch uses about 33 layers at rest, so 40 switches are about 1,345 layers and 1.1 ms of CPU per frame in IPR even though some 50 change. In this order:

1. The Vulkan backend redraws the whole frame every time: it is the only one that does not override `retainsFrameTarget`. Retaining the target helps every page, not only this one.
2. Then fewer layers in a switch at rest.
3. The first launch. With an empty driver shader cache the gallery's window stays black for 5.6 s on an NVIDIA RTX 5060 (debug build); with it, content shows after 0.6 s. Every new binary starts with an empty cache.
4. Timers. While only a timer is due, such as a blinking caret's, the SDL host sleeps until it fires (`WindowScene::pendingTimerDate`), which took the gallery from 4 % of a core to under 2 %. The other hosts still update every frame.
5. High refresh rates. Dragging a segmented control in a window of 2560x1600 pixels on a 120 Hz output, a Release build draws 118 frames per second with an NVIDIA RTX 5060 and 81 with the AMD integrated GPU of the same machine, which is not enough for 120. A Debug build draws 92 and 80, and a display that waits for its refresh shows a late frame at half the rate: judge motion only in Release.

IPR reports two things on Linux that nobody has looked into: `Portal unnamed layer cannot find source` when a menu closes, and on the Pointer page a backdrop filter that draws beyond its input margin. Neither showed in the captures.

## Platforms

| Platform | Host | Compiled | Run |
| --- | --- | --- | --- |
| Web, WebGL 2 | UiUi's | Yes | Yes, in Chromium |
| Web, WebGPU | UiUi's | Yes | Not verified: Chromium without a display loses the device on the development machine, and does so too with a page that only clears its canvas |
| Android | UiUi's | Yes, arm64 gallery library with our IPR patches | Not tried |
| Linux | SDL3 | Yes, Clang | The whole gallery and every test, on Wayland (sway, headless) with NVIDIA, driven by a virtual pointer and keyboard; the host's test and parts of the gallery also with AMD, and under the address and undefined behavior sanitizers. Also on a physical display under another Wayland compositor, before the text field. The tests also pass in a clean Arch Linux container with Mesa's software driver. Not on X11 or GNOME |
| Windows | SDL3 | Not tried | Not tried |
| macOS, iOS | UiUi's | Not tried, needs a Mac | Not tried |
