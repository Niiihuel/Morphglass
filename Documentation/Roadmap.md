# Roadmap

Morphglass is a cross-platform interface kit based on [UiUi](https://github.com/ktiays/UiUi). It keeps UiUi's Apple-faithful look and behavior, and adds native Linux and Windows hosts, text input, accessibility and the components UiUi does not have.

This document records what was decided, why, and what is done. Update it in the commit that changes any of it.

## Rules

- **One gallery everywhere.** KitGallery is the demo and the test bed on every platform. A new component gets one page, laid out like the existing ones: the component alone in the middle of a `makeGalleryStage`, with a pane for each form of it that the others do not show. It never gets a design of its own.
- **Names.** The kit is Morphglass and its engine Lightmorph, since 2026-12-26: the `morphglass` and `lightmorph` namespaces, `include/Morphglass`, the CMake targets and the `MORPHGLASS_` and `LIGHTMORPH_` macros. Types and functions keep the names Apple's API gives them.
- **Independence.** Neither follows UiUi or IPR, by ktiays, any more. A fix worth having from there is brought by hand.
- **Engine.** Lightmorph has [its own repository](https://github.com/Niiihuel/Lightmorph). `CMakeLists.txt` and `script/fetch_lightmorph.py` name the commit this project builds.
- **Licenses.** UiUi's and IPR's MIT license and copyright notices stay, in `LICENSE` and at the head of every file that came from them. Anything added goes in `THIRD_PARTY_NOTICES.md`.
- **Say what was tested.** Per platform: not tried, compiled, or run. macOS and iOS need a Mac and are never assumed to work from Linux.

## Decisions

### One SDL3 host for Linux and Windows

Apple platforms, Android and the web keep Morphglass's own hosts. Linux and Windows share one host over SDL 3.4 (zlib license), in `Platform/SDL`.

SDL covers what a host needs and would otherwise be written twice: Wayland, X11 and Win32 windows, Vulkan surfaces, pointer, touch and pen input, high density displays, clipboard, cursors and input methods. Facts from its documentation that shape the host:

| Topic | What SDL does | What the host does |
| --- | --- | --- |
| Scale | On Wayland and macOS the window's size is in points and its pixel density is 2 on a 2x display. On Windows and X11 the size is already in pixels, the density is 1 and the display scale is 2 | Uses `SDL_GetWindowSizeInPixels` for the swapchain and `SDL_GetWindowDisplayScale` for points, and converts every event's position with both |
| Resizing | On Windows the event loop blocks while the window is dragged or resized | Draws from an event watch on `SDL_EVENT_WINDOW_EXPOSED`, which SDL sends on the main thread, and waits up to 100 ms for the thread that draws to show the new size |
| Vulkan | Gives the instance extensions; the surface must be destroyed before the window | Passes the extensions to Lightmorph's device and hands it the surface |
| Pointers | Reports every movement of the mouse, up to thousands a second | Keeps each pointer's last one until the next display update or the next event of another kind |
| Input methods | Reports the composition and candidates; the hint that says who draws them must be set before `SDL_Init` | Draws the composition in the text field and leaves the candidates to the system |
| Decorations | GNOME needs libdecor for the title bar | Documents it as a runtime dependency |

**Known limit: no news of lifted fingers on Wayland.** SDL does not implement `axis_stop`, so a trackpad scroll ends when no event came for a while and its content stops instead of coasting. To be solved in the host by ending the sequence sooner and keeping its velocity.

**Compositors without `fifo-v1`.** SDL prefers XWayland there, for the pace of its frames. The host paces its own, so it asks for Wayland first and X11 after. An app's `SDL_HINT_VIDEO_DRIVER` and the variable `SDL_VIDEO_DRIVER` choose another.

**Known limit: input methods on Wayland cannot see the text around the caret.** SDL never sends `set_surrounding_text` and ignores `delete_surrounding_text` (checked in the sources of 3.4.22 and of the 3.5.2 preview). Composing Chinese, Japanese, Korean and accents works. What does not work is an input method that edits text already committed, such as reconverting a word, or predictions that depend on what precedes the caret. If that matters, the way out is to bind `zwp_text_input_v3` on SDL's `wl_display` for that one feature, or to contribute it to SDL. It is no reason to write a second host.

**Title bars.** The host draws no title bar and leaves it to the compositor. One that extends the window's first row of pixels into its bar would smear whatever touches the top edge, so the content keeps `SDLHost::Options::safeAreaInsets` free, 10 points in the gallery.

### Text on Linux: Pango and Cairo

Typeset needs shaping, line breaking, bidirectional text, font fallback, hit testing, carets and truncation. Pango has all of it and maps onto `TextLayout` almost one to one; Cairo rasterizes both text and vector paths. They are linked dynamically (Pango is LGPL-2.0-or-later, Cairo LGPL-2.1 or MPL-1.1) and are present on any desktop Linux. HarfBuzz, FreeType, FriBidi and ICU directly would mean writing the paragraph layout by hand.

The browser build already lays out lines over nine functions of the page's canvas (measure, segment, draw). Linux implements those nine with Pango and Cairo and shares everything above them, so both break lines alike and a fix reaches both. Line breaking now bounds the search by probing progressively longer runs at grapheme boundaries. A 16,000-character paragraph of repeated words at 320 points went from 773 ms to 11 ms locally in a Linux debug build, with identical line breaks. Mixed styles in right-to-left text still place runs in logical order and justified text is set flush left. `Font::named` finds no face on Linux or the web.

The system font is Inter where installed, else Adwaita Sans, which derives from it, else the desktop's UI font. Neither is bundled.

### Text on Windows: DirectWrite

DirectWrite, Direct2D, WIC and ICU come with the system, so Windows adds no text dependency. It needs Windows 10 version 1903 or later, which is the first with ICU's joint library. DirectWrite does the same nine functions as Pango on Linux (`Typeset/Platform/Windows/CanvasText.cpp`), so lines break alike there too: ICU says where a character ends and where a line may break, DirectWrite shapes and looks for the font of what the chosen one lacks, and Direct2D draws on a picture in memory, with the colors of emoji. The symbols and the gallery's pictures go through the same picture (`PixelCanvas`).

The system font is Inter where installed, else Segoe UI Variable, with the drawing meant for each size, else Segoe UI. The letters lie where their widths say and not on whole pixels, as Apple's do, so Windows' setting for sharper text has no effect.

Images are read by `stb_image`, as on Linux. WebP is read by the decoder of `libwebp`, which the build fetches and links into the application: the system's own codec is a package of the Store that a computer may lack.

### Images on Linux: stb_image

The web build already decodes with `stb_image`; Linux uses the same code, with the current version of the library in `ThirdParty/stb`.

On every platform a photo is upright, as its camera noted (Exif), and one of more than 16 million pixels is made smaller while it is read, so that several of them do not fill the memory.

### Icons: Phosphor

`Image::systemNamed` takes Apple's symbol names, and Apple's license forbids its artwork outside its platforms. Phosphor (MIT) draws them everywhere: its strokes at the size of a text symbol match the weights of Apple's. `script/resources/import_phosphor.py` holds the correspondence. The gallery's wallpapers are CC0 photographs in the spirit of Apple's, which cannot be redistributed either; `THIRD_PARTY_NOTICES.md` lists them.

### Video

`MediaPlayer::open` plays files and addresses with what each platform has, and every one of them gives its pictures to the same `PlayerView`:

| Platform | Plays with | Languages and subtitles |
| --- | --- | --- |
| Linux, Windows | FFmpeg, in `Morphglass::FFmpeg` | Those of the file |
| macOS, iOS | `AVPlayer`, whose video output hands over the pixel buffers (`Platform/Apple/Media`) | Those of the file |
| Android | The device's `MediaPlayer`, which leaves its pictures in an `ImageReader` (`Platform/Android`) | Those of the file; many devices only change the language before it begins |
| Web | A `<video>` that is not in the page (`Platform/Web/Media`) | None: most browsers do not say which ones a file has |

A picture stays where its decoder left it. The player gives the engine an image that also says where that is (`ImageSource::videoFrame`, in Lightmorph's `Scene/VideoFrame.h`), and the engine draws from there at the size it is seen at, averaging what each pixel covers. Nothing passes through the application's memory, and the image keeps the decoder's buffer until the graphics card is done with it:

| Platform | What the engine reads | Without it |
| --- | --- | --- |
| Linux | The DMA buffers of VAAPI, on the card that draws; the image of Vulkan Video where there is no VAAPI; the planes that FFmpeg decoded in the processor, copied as they are | libswscale turns the picture into BGRA |
| Windows | The image of Vulkan Video; the planes that Direct3D 11 or the processor decoded, copied as they are | The same |
| macOS, iOS | The `IOSurface` of the pixel buffer | The picture is copied |
| Android 10 and later | The hardware buffer of the image, with the conversion that the driver suggests | OpenGL ES draws the picture and its pixels are read. So do earlier versions, and Google's emulator, whose Vulkan takes the planes of its decoder for interleaved ones |
| Web | The element: `texImage2D` or `copyExternalImageToTexture`, from the browser's own texture | A 2D canvas is read |

With Vulkan Video FFmpeg decodes on the renderer's own device (Lightmorph's `Vulkan/VideoDecoding.h`), in queues that the renderer does not use, and the engine copies the planes of each picture once within the card. H.264, HEVC, AV1 and VP9 go through it as far as the card and its driver have them. What it cannot decode, or stops decoding halfway, goes to the next way: Direct3D 11 on Windows, and then the processor.

On Apple's systems and Android the picture is the one of the moment the frame is seen at, which `MediaPlayer::setDisplayTime` tells, and not of the one it is made at. `FFmpegPlayer` follows the sound with a clock that does not tremble, and on Wayland the host makes each frame when the compositor asks for it, with `wl_surface.frame`.

On Wayland a video that nothing covers is not drawn at all. The host puts its decoder's buffer in a surface over the window (Lightmorph's `Wayland/VideoSurface.h`), and the compositor shows it, or gives it to the display as it is. When a control, a subtitle or glass comes over it, or it turns, fades or gets round corners, the engine draws it again, and both changes reach the screen in the same frame. `PlayerView` places the picture on whole pixels for that. It needs a compositor that takes the colors of a video (`wp_color_representation_manager_v1`): GNOME since 49, KDE Plasma since 6.4 and those of wlroots 0.20 with its Vulkan renderer. It also needs a decoder that leaves the picture in one buffer, as Mesa's do and NVIDIA's do not: given one of its pictures, KWin 6.8 ends and sway shows it green. Sway also repeats the pixels of what it enlarges, unless its user chose another `scale_filter`, so there a video larger than its picture is drawn. The engine draws everywhere else, and always with `LIGHTMORPH_DIRECT_VIDEO=0`.

| Compositor, without a screen, 4K at 60 frames on a Radeon 780M | Pictures | Difference with the engine's, on average |
| --- | --- | --- |
| KWin 6.8.4 | All of them, 7 % of a core | 0.05 levels of 255 |
| Mutter 51.2 | All of them, 6 % | 0.2 |
| sway 1.12, Vulkan | All of them, 7 % | Up to 1 where colors are not between pixels |
| Weston 15, OpenGL | It does not take the format: drawn | |

None of the three reads where the colors are between pixels, so hard edges of color move by half a pixel when a control comes over the video. The engine's use of the card goes from 16 % to none. What a display saves by showing the video by itself was not measured: that needs a screen.

Glass beside the video leaves it alone, as long as it reads none of its pixels: the gallery's page, with its sidebar and toolbar of glass, gives the compositor every picture and draws no frame of its own while the controls are away, and so does its full screen.

On Android 13 and later a video can have a layer of its own too (`ASurfaceControl`, Lightmorph's `Android/VideoSurface.h`). It hides with a fence, so that it leaves together with the frame that covers it. It is off until its colors are compared on a telephone: `adb shell setprop debug.morphglass.direct_video 1` and a new start turn it on. In the emulator, whose graphics are software, it shows the right picture upright and on its side, and none flashes when the controls come or the device turns.

On Apple's systems it is a layer over the one that the engine draws on, and it changes in the same transaction as the frame (Lightmorph's `Metal/VideoLayer.h`), when `LIGHTMORPH_DIRECT_VIDEO=1` is in the environment. On a Mac of Actions the picture is the same to the pixel as the one that the engine draws, and in 56 changes of hands on it and 98 in iOS's simulator no frame flashed nor changed its shade. Those have no display of their own, so it stays off until someone sees it on one, with a video of high range too.

A clip of 3840 × 2160 at 60 frames, before and after:

| Where | Before | After |
| --- | --- | --- |
| Linux, Radeon 780M, H.264 | 27 pictures a second, 157 % of a core | All of them, 8 % |
| Linux, RTX 5060, H.264 | 58 pictures a second, 156 % of a core | All of them, 14 % |
| Linux, HEVC of 10 bits | Not measured | All of them, 12 % on the Radeon and 17 % on the RTX |
| Windows with Wine, H.264, only the player and the engine, without a window | All of them, 59 % on the RTX | All of them, 4 % on the RTX and 3 % on the Radeon |
| Chromium, WebGL 2 and WebGPU, on the Radeon | 8 to 9 pictures a second, the page always busy | 58 to 60, the page busy a fifth of the time |
| macOS 26 and 27, in Actions | 65 to 78 ms of work for each picture | 3 to 4 ms. Those virtual Macs decode some 20 pictures a second, so nothing there says how smooth it is |

A video of high range (PQ or HLG) is folded into the range of the interface with the curve of BT.2390, for a white of 203 candelas. AVFoundation does its own on Apple's systems, and both agree within ten levels of 255 on a clip of PQ. The session of the sound on iOS, the permission for the network on Android and the one of another site on the web are the application's.

`FFmpegPlayer` (`Platform/FFmpeg`, target `Morphglass::FFmpeg`, off by default) is the desktop's. FFmpeg reads and decodes on a thread of its own, SDL sounds, and the clock follows the sound. Its `atempo` filter changes the speed without changing the tone. FFmpeg comes with every desktop Linux; GStreamer would bring its own main loop and plugins to choose. It is an option because of its license, which most distributions make the GPL.

Left to do:

- Controls and subtitles over a video that the compositor shows, which would need the video under a window with a hole.
- Videos that go to the display by themselves on Apple's systems and Android without asking for it.
- Windows itself with a graphics card: Vulkan Video ran there only with Wine, and Direct3D 11 was never seen decoding, as Wine makes no device for it. Its pictures also come back to memory.
- Frames made when the display asks for them on X11 and Windows: there, presenting waits for it.
- A phone with Android and one of Apple's, to see 4K on them. The hardware buffers were only drawn in the emulator, after putting its planes in the order its driver expects.
- The planes of Apple's decoder, which would save the system turning them into BGRA.
- Showing high range on a display that has it.
- The left and top edges that a decoder cuts, which are taken for zero. No file that was tried has them.
- An application that keeps many images of `frame()` leaves the decoder without buffers; on the web, an old one shows what the element shows when it is first drawn.
- Subtitles that are pictures.

### Accessibility: AccessKit

SDL exposes no accessibility tree. AccessKit's C library has a UI Automation adapter for Windows and an AT-SPI adapter for Linux, and its SDL example uses SDL3. Two constraints for our side: on Linux it calls the handlers **from another thread**, and on Windows its adapter must exist **before the window is first shown**, so windows are created hidden. Apple, Android and the web have native trees and need their own bridge from the same view properties.

`View` has UIKit's properties: `isAccessibilityElement`, `accessibilityLabel`, `accessibilityValue`, `accessibilityHint`, `accessibilityTraits`, `accessibilityCustomActions`, `accessibilityElementsHidden` and `accessibilityViewIsModal`. Every component answers them by itself, so an application only names what has no text: a button without a title takes its tool tip or what its symbol stands for, and a control without a name in a row takes the closest text of the row. The words the kit adds, such as "Close" or "Previous Month", are in English, and `setAccessibilityLabel` replaces them.

What only a gesture does has another way in. The actions of a row's swipe are its `accessibilityCustomActions`, which a reader finds as buttons within the row; they do nothing if another row has taken its place meanwhile. The menu key, or Shift-F10, opens the context menu of what has the focus, as a secondary click there. `WindowScene::postAccessibilityAnnouncement` has a reader say what the focus does not lead to. The trait `accessibilityVoiceOverEnabled` tells whether there is a reader, on any system but in a browser, which does not say: the player then keeps its controls.

`detail::AccessibilityTree` (`Source/Accessibility`) flattens a scene into what a reader gets of it, in the order the focus uses, and is the same for every platform. On Linux and Windows `Platform/SDL/Internal/AccessibilityBridge` gives it to AccessKit after a layout, at most ten times a second and only while something listens. `cmake/AccessKit.cmake` fetches AccessKit's release, which has the library for Linux built for x86-64 only: on its other processors the host is built without it. On Windows a window that the application made has to be hidden when the host takes it, or it is not read.

The browser host puts an element for each node over the canvas, which is not seen and lets the pointer through, with its ARIA role and states. It is always there, as a page cannot know whether there is a reader. The page's focus goes along with the scene's. The Android host answers through `HostAccessibility`, a node provider, once the application calls `AndroidHost::connectAccessibility` with its host view, and only while a service listens. There the actions of a row are custom actions and lists scroll by pages.

On Apple's systems `Platform/Apple/Accessibility` keeps an element for each node, an `NSAccessibilityElement` or a `UIAccessibilityElement`, from the first time something asks the host view for them. On iOS nothing goes within an element, so the buttons of a row come after it. There a field that is being edited hands over its text by `accessibilityTextInputResponder`, of iOS 18.1, and the reader's gesture to leave closes what Escape does.

AccessKit is made with Rust, and two libraries made with it do not link together: both have its runtime. Theirs also replaces the system's `floor` and the like in the whole application. So the build for Linux hides everything of AccessKit's but its own functions, and the one for Windows takes it as a library beside the executable, `accesskit.dll`.

Without a reader it costs 0.1 ms as the window opens, two threads that sleep, 3.3 MB of memory and 2 MB of program, measured in a debug build of the gallery.

### Changes to Lightmorph

Lightmorph, the rendering engine, is a separate repository that the build fetches at a pinned commit. Its Vulkan backend, which came from IPR, only accepted Android windows.

## Stages

Each stage ends with something visible in the gallery, its tests, and local commits.

| # | Stage | Done when | State |
| --- | --- | --- | --- |
| 0 | Route picker, product name, web gallery | The picker's page follows the gallery's design | Done |
| 1 | Linux window: SDL3 host, Lightmorph's Vulkan on Linux, pointer, touch, wheel and keys | A scene of controls draws and responds under a Wayland compositor with Vulkan validation clean | Done |
| 2 | Linux text, images, paths and resources | The whole gallery runs on Linux and the two tests that fail there for lack of text and resources pass | Done |
| 3 | Windows: the same host, DirectWrite, Direct2D and WIC | The gallery compiles in CI and runs on a Windows machine | Done: it runs in Actions, on Windows Server and a software driver, and with Wine on Linux. Not yet on a computer with a graphics card |
| 4 | Text input: `TextField`, clipboard, input methods, focus | Typing, selecting, copying and composing work on Linux and the web, then on Windows, Android and Apple | Done. Run on Linux, the web, Android's emulator, a Mac and the iPhone's simulator; what is left is below |
| 5 | `TextView` and `SearchBar` | Built on stage 4's editing core | Done on Linux; typing also tried on Android's emulator |
| 6 | Accessibility | Orca reads and operates the gallery on Linux, Narrator on Windows | Under way: done on Linux, where Orca reads and operates it, and made for Windows, macOS, iOS, the web and Android; see below |
| 7 | More components, below | One gallery page each | In progress |
| 8 | Performance | Measured before and after on a page of 40 switches | Under way; see below |
| 9 | Continuous integration | GitHub Actions builds every platform and runs the tests on Linux, Windows and macOS | Done in `.github/workflows/build.yml` for Linux, Windows, macOS, iOS, Android and the web. A Mac is not always to be had: then the job ends as cancelled and is run again |

For stage 9: LeakSanitizer cannot follow the offsets Fontconfig keeps instead of pointers and reports its patterns as leaks, so the Linux job needs the suppression `leak:fontconfig`. The text engine's memory does not grow between 500 and 4,000 layouts. On a machine with an NVIDIA card its driver's own leaks show too.

The workflow's Windows job builds the gallery and runs every test, the window's with Mesa's software driver. Its iOS job builds the gallery without opening it, and nothing builds the Xcode project's gallery for macOS: the macOS job builds the same pages with CMake and uses each one in its tests.

### Text input (stage 4)

`TextField` edits through `Source/Text/TextEditing/TextEditor`, which knows nothing of views, so that `TextView` can use it too. The first responder says it takes text by being a `TextInput`; each host then turns on its system's text input, places it at the caret and sends what is typed or composed. Keys that type nothing keep arriving as key events. The browser host does it with an invisible `<input>` at the caret, because browsers type, compose and open their keyboards only for an element.

A system that only types needs no more. One that capitalizes, corrects, predicts or moves the caret by itself reads the text through `TextInput` too: what is in a range, the selection, the composition, and which offset is under a point. `TextInputTraits` says which keys and which Return key the text wants, and whether it is capitalized and corrected.

| System | How it types | Behavior |
| --- | --- | --- |
| iOS | A view over the host's, `MorphglassTextInputView`, is the `UITextInput` | The page makes room for the keyboard with its own spring: mass 1, stiffness 555 and damping 47.1, read from the simulator. With a hardware keyboard the system moves the caret, repeats a held key and offers its accents, as the calls it makes to a view of its own show (`script/reference`, scene `keyboard`); the kit only takes the shortcuts, Escape and Tab |
| macOS | `MorphglassTextInputClient`, an `NSTextInputClient` | Keys go to the input method first. The Edit menu's actions work on the field, and a secret field turns on the secure input of the keyboard |
| Android | `TextInputBridge`, behind the `InputConnection` of `MorphglassHostView` | From Android 11 the page follows every step of the keyboard on its way. The keyboard takes a word that is already written to correct it, and starts sentences with a capital. It comes back with a touch on the field, not with any |
| Web | An invisible `<input>` | `inputmode` and `enterkeyhint` follow the traits. The page makes room for the keyboard of a phone, which the browser tells by its `visualViewport` |
| Linux, Windows | SDL | It has no calls for the text around the caret |

The system's pasteboard is `Pasteboard::general()` on every platform, and links open in its browser. The edit menu offers to paste only when there is a text, which is asked without reading it: iOS asks the person before an app reads what another one copied.

The keyboard is part of the safe area, and a `ScrollView` brings the text that is being typed above it, also when its content fits the screen but not what the keyboard leaves of it. UIKit leaves that to each application.

A field says what it is with `textContentType`, as UIKit's: a user's name, a password, the code of a message, or a part of an address. iOS and the browser get it as their own `textContentType` and `autocomplete`. On Android the host tells the system about all the fields of the page (`onProvideAutofillVirtualStructure`), so an account fills its two fields at once. That was tried in the emulator with a password service made for it, and in Chromium with a page that filled the field; not on an iPhone, where an application only gets its own passwords after it is associated with its site.

An application puts a bar over the keyboard with `inputAccessoryView`, and keys of its own in its place with `inputView`, of a field or of any responder above it, such as a page for all its fields. They come and go with the keyboard's motion, and the page makes room for them too. Behind the keys there is the glass of iOS 27's keyboard, within 2 of 255 of Apple's in light and dark, and a `Toolbar` over it is where Apple's is. The hosts of iOS, Android and the browser then leave the system's keyboard closed. A Mac, which has no keyboard on its screen, shows neither.

Left to do:

- What was not tried of the keyboards: a real iPhone, iPad or Android phone; Chinese, Japanese and Korean on any system but by calls that do the same; Microsoft's own on Windows, which shares the SDL host. There, composing was tried with Wine, whose system takes a composition from a program: it shows in the field, the candidates' place follows the caret, and a click keeps the text and ends it.
- The gray words that iOS writes ahead of the caret. Saved passwords on a Mac, and offering to save on Android what was typed.
- A drag over a list closes the keyboard (`ScrollView::setKeyboardDismissMode`), but does not take it along: a system only lets its own scroll views do that.
- Verify selection handles, magnifier and edit menu on physical touch devices. The shared selection logic has scene tests. SDL and the browser keep a primary mouse press over selectable text as a pointer so dragging selects within a scroll view.
- Composing with a real input method. The tests send the events one produces, and Chromium's own composition was driven, but none was run on Linux.
- The rounded field's radius, hairline and height are those in Apple's guidelines for the Mac. Its height of 34 points on a phone is as remembered, and no picture shows the field of an iOS 26 alert.
- The marks `shortcut:` in `TextEditor.cpp` and `TextField.cpp`: words in scripts without spaces, and bullets for emoji.

### Text editing and controls (stages 5 and 7)

`TextView` shares `TextEditor`, text selection, clipboard commands and the secondary-click menu with `TextField`. Its plain text uses a single Typeset layout for drawing through Lightmorph, hit testing, line movement and visible selection bands. `SearchBar` combines the field with a cancel button and optional scope control.

`StackView` uses fitting sizes and five distributions. It responds to changes to arranged views and their visibility. `Toolbar` observes bar items and uses the existing glass effect and menu presentation. `TabBarController` keeps its children alive and forwards appearance to the selected one. Its row is as wide as the bar and the search button together, the accessory included, and grows for the search field. `TabBar` now supports badges and title-only items. Buttons support both primary and secondary menus and automatic selection.

Alerts accept text fields. Their text is at the leading side, and with the Mac's idiom, which the Linux host has from 700 points wide, they are an alert of their own: 260 points wide, texts of 13, two short actions side by side and the rest stacked with the default one first, and a transition that grows a little past its size. Those were measured on macOS 27, and the phone's, of 320 points and texts of 17, on iOS 27. A Mac's field shows the focus ring while it is edited. On a phone the fields are the rows of one box. An action sheet looks as in iOS 26: with a source view on its `popoverPresentationController` it comes out of it as a popover without a cancel button, and without one it is in the middle like an alert, with its actions stacked. Tapping outside triggers its cancel action. Regular popovers take a preferred size, a source rectangle and allowed arrow directions; their arrow is part of their glass, and with no direction allowed they have none and are centered on the source. With a `backgroundEffect` that material is in place of the glass, arrow included. In a transparent window glass has nothing to bend: a `BackdropSourceView` holds what the window knows to be behind it, such as a picture of the desktop, and the popovers with its `backdropGroupName` sample it without the window drawing it. With a bar's button as `sourceItem`, away from a Mac, the button's glass becomes the popover, with the menus' morph, and has no arrow. The Linux gallery exercises these components. Other platforms still need a new build and interaction pass.

### Accessibility (stage 6)

`Tests/Accessibility` checks the tree, and `Tests/Platform/ScreenReaderTests.py` reads and operates the gallery through AT-SPI, which is what Orca uses, in a D-Bus session of its own. `ScreenReaderTests.cpp` does the same on Windows through UI Automation, which is what Narrator uses; with Wine it only reads, as Wine cannot operate. All the pages were read that way once, looking for controls without a name.

Orca 51 was then run without sound beside the gallery and a music application, in a Wayland session that nobody sees, and what it would say was read from its log: names, kinds, states as they change, values, lists, fields and announcements. A person who uses it has not tried it. Two things came from it: a button that is selected is told as pressed, since Orca says nothing of the former, and a slider's number goes without the digits of a float.

TalkBack 14.2 was run the same way in Android's emulator, with real touches: exploring, the next and the previous element, activating, sliders, an alert, a list that scrolls as one goes on, and the notice that a row has actions. A slider's new value is told with the event of a `SeekBar`, the only one TalkBack reads it for.

On a Mac of Actions a program outside the gallery read and operated it through the system's accessibility client, as VoiceOver does, and `Tests/Platform/AppKit/AccessibilityBridgeTests.mm` goes through the elements in each run. In the iPhone's simulator `script/ios/test.sh` reads and operates a page from within the application, as no program outside it could be used.

A reader can write the whole text of a field, which is how dictation does it: on Android, Windows and the Mac by a request of its own, and on iOS through the keyboard's text.

**What a person asks the system for.** It reaches the views as traits, and changes while the application runs:

| | Less motion | Less transparency | More contrast |
| --- | --- | --- | --- |
| iOS, macOS | Yes | Yes | Yes |
| Windows | Animation effects | Transparency effects | Contrast themes |
| Web | `prefers-reduced-motion` | `prefers-reduced-transparency` | `prefers-contrast` |
| Linux | The desktop's portal | There is no such setting | The desktop's portal |
| Android | Remove animations | There is no such setting | From Android 14 |

With less motion, pages, sheets, menus and the glass stop travelling and growing, as in iOS 26 and 27; with "Prefer Cross-Fade Transitions", which only iOS tells apart, pages fade instead of sliding, and the swipe back still follows the finger. With less transparency the glass and the blurs hide what is behind them, and with more contrast the glass keeps its lens and shows less color. Both were measured on iOS 27 and macOS 27; the middle of a glass is within 5 of 255 of Apple's, but for one gray, at 7. The gallery's options menu turns each of them on. Windows' settings were written from its documentation and have not been tried.

Left to do:

- Trying VoiceOver itself: neither the simulator nor the Macs of Actions let a program hear it. On iOS a field that is not being edited is read without its kind, as UIKit has no public trait for it.
- Trying Windows with Narrator and NVDA themselves.
- Trying the web with NVDA, VoiceOver and TalkBack: so far a program read and operated it through Chromium's accessibility tree.
- In a browser the caret of a field is not told, only its text, and a list scrolls with the focus but not with the reader's own gestures.
- Rows out of sight do not exist until the list scrolls, so a reader gets to them with the arrows and not from its own list of elements.
- Dragging, which only a gesture does.
- The lines of a text that wraps, which a reader takes for one.

### Components (stage 7)

Every component has an implementation, a public header, tests and a page of the gallery. They were looked at on Linux, mostly in dark mode. "Measured" means that its numbers come from recordings of Apple's own; the others are from the documentation and from memory until they are compared.

| Done | Measured on Apple's |
| --- | --- |
| `RefreshControl`, `PageViewController`, `ContentUnavailable`, `StackView`, `Toolbar` | The distance to refresh, the unavailable content and the toolbar, on its own, of a navigation controller and over the keyboard |
| `CalendarView`, `DatePicker` | Paging, titles, wheels, and the compact style's panel |
| `PickerView`: a notch of a mouse's wheel turns one row, with a spring | The release of a finger; the notch is Astryx's, not measured on a Mac |
| `TableView`: sections, index, editing, moving, swiping, animated updates, diffable data source | Moving and swiping |
| Popovers with an arrow, which go to a new preferred size as sheets do: animated. With `setPanelAlignment` they are panels without one, in line with an edge of their source, as those of a menu bar | Opening, closing, the arrow's length, its side, and what they do while what is behind them scrolls. On macOS 26: the panel's distance to the bar and its corners, and that it is there at once and fades away |
| `SearchBar`, `SearchController` with tokens, scopes and suggestions, in the bar, under it, where it gives its room to the content that scrolls, or at the bottom, as a field or as a button that opens into it. The scopes come with the text, or on a Mac with the search, in a row below it or, if it is at the bottom, where the title was | Sizes, places and motions on iPhone and iPad, among them how the bar hides, also over a few rows, that it starts hidden, its scopes with two, three and five titles, and the button, also with the phone on its side and over the keyboard. Apple's field below the title also grows from 44 to 62 points as the scopes come, which looks like a mistake and is left out. The scopes of a search tab and of a Mac are from the same row, not from Apple's |
| `TabBarController`: accessory, which goes in the middle of what the sidebar leaves, minimizing on scroll until it goes back to the top or as soon as it scrolls back, search tab, groups, sidebar and the More tab. On iPad the bar is at the top, turns pages when it does not fit and becomes the sidebar | The bar of iOS 27 on iPhone and iPad with its motions; not the Edit pages, which are missing |
| `ColorPickerViewController`, `ColorWell`, glass buttons, `Gauge`, `DisclosureGroup`, `GroupBox`, `ControlGroup`, `Link`, `PasteControl` | All but the picker's spectrum and sliders |
| `ColorSampler`: a loupe over the window that takes the color of a pixel, which the picker's eyedropper opens | The Mac's `NSColorSampler`; with a finger, from memory |
| `Form`, `Picker`, `LabeledContent` with a subtitle and an icon, `HostingConfiguration`, `Table`, `InspectorController` | The form, its groups and the pickers |
| `OutlineView`: on the desktop the rows of a node slide out from beneath it, cut at its edge, with the arrow before the icon | On macOS 27: the 0.2 s, the cut, the arrow and the space around it |
| `Shape`, `ShapeView` with trims and dashes, `Gradient`, `GradientView`, and numbers of a view that animate (`setAnimatableData`) | No |
| `SymbolEffect` in `ImageView`, and symbols that replace one another; not `drawOn` and `drawOff`, nor the stroke that crosses a symbol out | On iOS 27: every curve, time and size |
| `ContentTransition` in `Label`: numbers that roll and texts that fade | No |
| `Animation`, `View::animateKeyframes`, `PropertyAnimator`, `KeyframeAnimator` and `PhaseAnimator` | No |
| `Canvas` with `GraphicsContext`, and `TimelineView` with its schedules | No |
| `Chart`: bars, lines, areas, points, rules, rectangles, sectors and functions, stacked or side by side, with their axes, legends, annotations and scales of categories, numbers, dates and powers. Inside of `View::animate` every mark goes from where it was. A finger that holds, or the pointer, chooses a value or an angle, two fingers or a drag of the mouse choose a range, and a long one scrolls | On iOS 27, in light and dark, and on macOS 26: 22 pages of charts laid over ours, and the marks of 675 axes, which are the same. A thousand bars that change all the time take 10 ms of processor a frame on a Ryzen 9 270 with an NVIDIA card, and a thousand points 8 |
| `ScrollTransitionInteraction`: views that change as they are scrolled in and out | No |
| Drag and drop in `CollectionView` and `TableView`: rows make room, take what is dropped, scroll at the edges, and change places without edit mode; what is dropped turns into the cell that takes its place. On the desktop they behave as AppKit's: a line marks the place, the row that would take it is filled, nothing moves until the drop, and the dragged image turns into what the list under it gives (`viewForDraggedItem`) | Turning into the cell on iOS, from memory. The desktop's was measured on macOS 27 |
| `MatchedGeometry`: views in different places that are the same thing, and go from one to the other | No |
| `SplitView`: panes with dividers that drag, side by side or one above the other | No |
| `Table` columns that change width by dragging their edges, or fit their text with two taps | No |
| `Tip`, `TipView`, `TipPopoverController`: advice that shows until it is of no use, with an arrow at what it is about | From Apple's pictures |
| Glass that comes out of its neighbor, materializes or is one piece with others (`GlassEffectTransition`, `setGlassUnionIdentifier`) | On iOS 27: what comes out of what, its size, the pulse of both and the blur; not the quarter of a second that the farthest one waits |
| Lists that measure a cell again when its content changes (`selfSizingInvalidation`) | No |
| `Switch` as a checkbox: title, mixed state | No |
| `ScrollView` zooming: pinch, `zoomToRect`, limits that give way, as measured on iOS 26.2 | No |
| `ZoomTransition`: pages that grow from a view, pushed or full screen, and are dragged back to it, or straight down as wide as they are, with a part of the page aligned with that view if it is given | No |
| `PlayerView`, `PlayerViewController`: the controls of a video, in the page and over the whole screen, with a phone's, a tablet's or the desktop's inline, floating and minimal ones. A `MediaPlayer` is what plays, once or again and again: the app's own, or what `MediaPlayer::open` gives | On iOS 27, iPadOS 27 and macOS 27: places, sizes, symbols, menus, the darker video, the time until the controls leave and the bar while a finger holds it |
| `NowPlayingView`: the song that plays on a locked phone, with a picture that grows to fill what is behind, the volume, and "Clear" behind a slide to the left. Podcasts skip seconds, and radio is "LIVE". `NowPlayingStyle::Island` is the one of an open island, `NowPlayingStyle::Tile` the one of a control center, and `WaveformView` its bars, for other places | On public pictures of iOS 26 and 27: places, sizes and colors. The island's on a video of iOS 27 with the phone on its side, and the tile's on macOS 26. It slides on the spring of iOS 26's list of notifications. How it clears and grows is from memory: the simulator shows no player while it is locked |
| `RoutePickerController`: where the sound can go and how loud, on a card with a phone's or a tablet's idiom, and in a popover of the button that opened it with the desktop's | No |
| `DeviceCardController`: the card that comes up when the case of some earbuds opens near, with a button to connect them or the levels of their batteries. Its pictures are the app's: any image or view, of any brand | Connecting, on Apple's own picture of iOS 27; the batteries, on a public one of iOS 15, as there is none of iOS 27. How it comes and goes, and its place on a tablet, are those of the system's own card on iOS 26 (`script/reference/CardScenes.swift`); how it changes from one content to another is from memory |
| `HandwritingView`: a word that a line of glass writes by hand, from its start or out of a drop, and that gives way to another. Its letters are ours, drawn in one stroke, with the accents of Latin languages; another script takes the app's own lines. Milky glass by default, or clear | The clear glass, how fast it writes, the drop and the change of words, on public videos of macOS 26 and iOS 26; the milky one, on a picture. The shape of the letters is not Apple's |
| `WelcomeController`: the first screen of an app, whose background comes into focus before the greeting is written. A button and Return on the desktop, also in a narrow window once a pointer is over it, a swipe up on a phone or a tablet, and several languages that take turns | Times, sizes and places, on the same videos; how it follows the finger is from memory |
| `ControlTile`: the toggles and buttons of a control center, on glass or with a fill of the app's, round with a symbol, wide with a title and what it is at, or large. In a wide one the disc turns it on and the rest opens its details | On the Control Center of macOS 26: sizes, places, colors, the round one that is on, and what the pointer adds. That a wide one is blue while it is on is from Apple's pictures; the large one and how one changes are from memory |
| `ControlSlider`: a tall slider on glass that fills from below, as those of the volume and the brightness of a control center | The form is that of the Control Center of iOS 26, from memory: it is dragged from wherever it is held, and stretches at its ends. That a press without a move goes to its place is for a pointer |
| `Dock`: the icons of a Mac at an edge of a window or a screen, which grow under the pointer, are dragged to another place or out, jump, and have badges, dots, menus and names. A separator sizes it, a folder opens in a fan, a grid or a list, views are minimized into it with the genie or the scale effect, it can hide, and the keyboard goes through it | On macOS 27.0.1, on a recording of its own Dock (`script/reference-mac/DockScenes.swift`): sizes, places, colors, how icons grow, the menus, the fan, the grid, the genie, the sizes of the separator, when it hides and comes back, and the keys: the arrows, Tab, the pages, the letters, the menu and what Option moves. Command-Return, which shows an app in the Finder, is not there. How it looks over other than gray is not compared, and it is you who says which apps are recent. Tested on Linux only |
| `WidgetBoard`, `WidgetView`: the widgets of a Mac's desktop and of its notification center. Each shows the entries of its timeline by date, a drag puts it in line with the others, its menu sizes, removes and configures it, a gallery adds more, and they step back in clear glass behind windows | On macOS 27.0.1, on a recording of its own widgets (`script/reference-mac/WidgetScenes.swift`): sizes, places, where a drag goes, the outline, the menu, the gallery, the panel of a configuration, how the widgets of a center part for one that is dragged, how the center scrolls and fades at its ends, the menu that clears its notifications, and the glass over white, gray, black, blue and stripes, with the parts that stay brighter. The gallery's picture of how to begin is the kit's own, in the place and the time of Apple's. Supposed: that the gallery gives way when the pointer of a drag reaches it, and that the middle of a widget, and not the pointer, says where it goes in the center. `Widget::hasGlass` gives one the regular glass in place of its plate. Tested on Linux only |
| `NotificationList`: the notifications of a Mac, as banners that come from the right and go away by themselves, or over the widgets of `WidgetBoard`. Those of a group are one over the other until a press spreads them, and those already seen go under a heading | On macOS 27.0.1, on a recording of its own (`script/reference-mac/NotificationScenes.swift`): sizes, places, colors, the buttons, how a banner comes, how long it stays and how far it is thrown, how long it stays once the pointer leaves it, how a group spreads, folds and is cleared, and how the buttons of a heading trade their shapes under the pointer. Tested on Linux only |
| `FaceScanView`, `FaceEnrollmentView`: a face that is looked for and recognized, or not, and the marks around the camera's picture that fill as it is learned. They only show it: the camera and who knows the face are the app's | The recognition, frame by frame on a public video of Glance, an app for the Mac that follows Face ID, and its times beside those of an iPhone in the same video; the marks, on that video too. The face is our own drawing. The shake, the end of the enrollment and less motion are from memory |
| `GridView`, `ViewThatFits`, `AsyncImageView`, `MeshGradientView` | No |
| `EditMenuInteraction`, `ToolTipInteraction`, `FindInteraction`, `TextLoupeSession` | All but the tool tip, whose look, place and wait are on macOS 27.0.1. Its color is up to 4 levels of 255 off over middle grays, and up to 8 over orange |
| `DragInteraction`, `DropInteraction`: lifted previews, piles, badges, drops from other applications (SDL) | No |
| `BarButtonItemGroup`, spaces and prominent items in the navigation bar | No |
| `LargeContentViewerInteraction`, in the tab bar, the toolbar and the navigation bar | No |
| `FocusSystem`: Tab, arrows, Space and Return, with a ring | The Mac's ring: on the knob of a slider and the chosen segment, and over the edge of a field |
| `UndoManager`, `KeyCommand` with the shortcuts of controls, bar items and menus | They have no look but the menu's |
| `ActivityViewController`, `ShareLink`, `HelpLink`, `NavigationTitleControl`, `RenameButton` | The share sheet |
| `FilePicker`: the system's own window to choose files or photos and to save one, with the same calls on every platform. What is chosen comes with its name and its contents, and without permissions to ask for | It is the system's own |
| `FontPickerViewController`, with `Font::familyNames`, `Font::faces` and `Font::ofFamily` | Yes |
| `TextFormattingViewController`; `TextAttributes` with a background, an underline and a strikethrough | Yes |
| `ScrollEdgeEffect` at the bottom, `ScrollEdgeElementContainerInteraction` | No |
| `BackgroundExtensionView`: mirrors and blurs its content under the bars and the sidebar | No |
| `CornerConfiguration`: fixed, capsule and concentric corners | No |
| `SplitViewController`: up to three columns that tile, overlay or displace, with widths that drag, the sidebar's material and its button | Colors, measured on Apple's pictures; the 0.25 s of the desktop, on macOS 27. The Mac's titles are at the leading side of the bar and ours in the middle, as on iPad |
| `PosterView`, `CardView`: a picture with its texts below, and a surface, to choose from a shelf | On tvOS 26, for a television: sizes, corners, how much they come closer and what the texts do then |

**What is behind a menu or a popover.** On the Mac an open menu holds the scroll, and a press outside only closes it; a popover follows the visible part of its source and a press outside closes it and still reaches what is there. On iPhone and iPad dragging outside a menu, a popover or an edit menu closes it, and the same drag scrolls; only the context menu with a preview holds what is behind. Measured on macOS 27 and iOS 27.

**A menu or a popover that does not fit.** On the Mac a menu takes all the height there is and goes by whole rows, without a scroll indicator: a chevron at an edge tells that there are more beyond it, and the menu goes on by itself while the pointer waits there. On iPhone and iPad the rows are cut at the edge and only the scroll indicator tells, as in every popover; there the rows blur only under a bar with a title, by `ScrollEdgeEffect`. Measured on macOS 27 and iOS 27. A Mac's menu that opens below its button first grows upwards over it; ours has all its height from the start.

**Colors of the Mac.** `Color::label()`, its lighter levels, `placeholderText`, `separator`, `link` and the default tint have the values of `NSColor` with the Mac's idiom, and those of `UIColor` elsewhere. Text is black or white at 85 % on a Mac, so it looks softer than on a phone.

**On a television.** With `UserInterfaceIdiom::TV` the kit takes the shapes and the sizes of tvOS 26, which `script/reference-tv` recorded in its simulator, in a scene of 1920 by 1080 points whatever the display has. Nothing is touched there: the arrows of a remote move the focus, its middle button presses what has it, Play/Pause plays, and Back leaves what is open, then the page, then goes to the tabs (`WindowScene::goBack`). What has the focus comes closer over a white plate, with the curve and the times that were recorded, and stays away from the edges of what scrolls.

- A label with a text style has a television's size without asking for it, and the grouped backgrounds are as the plain ones, as tvOS has none.
- As tvOS's: buttons, lists and their rows, the tab bar, which hides with the content, segments, page dots, progress and activity, the navigation bar, alerts, menus, sheets as a card in the middle, fields, the row of letters under a search, the rows of a form, where a switch is the word "On" or "Off", and pictures and cards.
- `Slider`, `Stepper`, `DatePicker`, `ColorWell`, `ControlTile` and `PlayerView` have no equal in UIKit for tvOS, or one of another kind. They work with the remote and keep the phone's design, and the player's controls are twice as large.
- A field opens the keyboard of the system, on tvOS and on Android. On Linux and Windows there is none for a remote: only the search has letters of its own.
- `ViewController::preferredFocusedView` says where the focus begins, and `focusEffect()` how a view of the application shows it.
- A guess: the fill of the rows in the light appearance, and menus with a title or something selected.

The measurements are those that Meta published with Astryx, and `script/reference` records the rest in the simulator of one of GitHub's Macs. iOS 27 was recorded that way, in light and dark, and is what the phone's metrics follow. `script/reference-mac` records AppKit and SwiftUI on one of them with a real pointer, and does finish.

Left to do: charts in three dimensions, and what belongs to each system: printing and web views.

Known limits: `SearchController` is not placed in a toolbar, and a search button of the bar fades into its field, where Apple's glass flows from one to the other; `ColorSampler` only sees its own window; `AsyncImageView` only reads files unless the app gives it a loader; `ActivityViewController` offers copying, opening and mail, and not the apps of the system; `FontPickerViewController` lists the known families that a browser has, writes the names of symbol fonts in their own symbols and leaves out the faces that only differ in their width; `SplitViewController` has no column at the other side (`InspectorController` does that), no compact column and no pointer of its own over the edges; `PlayerView` skips back where the Mac's plays backwards, leaves picture in picture to the app, and fills its window, not the display. `Chart` fades the marks that come and go, where Apple's are there or not at once; it cuts a function at the plot, which Apple's draws past it; with a wide inset and round corners at once its sectors are a little rounder than Apple's; and its scroll stops at the values it is given, which Apple's did not do in the simulator. `NowPlayingView` does not wind while an arrow is held. `DeviceCardController` does not find devices: the app knows what is near and what its batteries have. `HandwritingView` has no letters for other scripts, nor capitals, numbers or commas: `canWrite` tells.

### Performance (stage 8)

Lightmorph takes about 3 µs of CPU per layer in every frame it draws, whether the layer changes or not. `MORPHGLASS_FRAME_LOG=<file>` makes the SDL host write what each frame costs. In this order:

1. Done: the Vulkan backend keeps its frame and draws only what changed ([`3372634`](https://github.com/Niiihuel/Lightmorph/commit/3372634)). While a switch turns that is 16 % of the pixels, and the GPU takes 0.23 ms instead of 0.30. `LIGHTMORPH_FULL_REDRAW=1` draws everything, to compare.
2. Done: an animation finds the property of a view with an index and not by looking through all of them. A frame of 800 views that animate takes 0.65 ms instead of 23.6, and one of 50, 0.04 instead of 0.12.
3. Done: a switch or a slider at rest is 13 layers and not 21. Its lens has no content to bend, so the stages that bend it wait outside the tree like the other stages of a lifted lens.
4. Done: the first launch. Most of it was compiling 118 pipelines one after the other. They compile on several threads ([`33507f1`](https://github.com/Niiihuel/Lightmorph/commit/33507f1)), the first frame waits only for those that it uses, and the SDL host keeps them in `~/.cache/morphglass` for every application of the kit ([`58164d1`](https://github.com/Niiihuel/Lightmorph/commit/58164d1)), as NVIDIA's driver keeps them for each application apart. Seconds from the launch to the first frame, in a Release build:

   | | NVIDIA RTX 5060 | AMD integrated |
   | --- | --- | --- |
   | Nothing cached | 2.82, now 0.68 | 0.52, now 0.18 |
   | First launch of another application | 2.80, now 0.33 | 0.08, now 0.09 |
   | Later launches | 0.34, now 0.24 | 0.08 |

   What is left on NVIDIA is mostly its driver starting.
5. Timers. While only a timer is due, such as a blinking caret's, every host sleeps until it fires (`WindowScene::pendingTimerDate`), which took the gallery on Linux from 4 % of a core to under 2 %.
6. High refresh rates. Dragging a segmented control in a window of 2560x1600 pixels on a 120 Hz output, a Release build draws 118 frames per second with an NVIDIA RTX 5060 and 81 with the AMD integrated GPU of the same machine, which is not enough for 120. A Debug build draws 92 and 80, and a display that waits for its refresh shows a late frame at half the rate: judge motion only in Release.
7. While a view animates, its `bounds` and `center` are the ones being drawn and the engine lays it out again in every frame. Views that lay out their subviews by them would move them twice, so they ask `detail::ViewAnimationState` where the animation ends. Laying out once, at the start, would save the work and that trap.
8. A stroke costs a boolean union on the CPU in every frame its path changes: 1.4 ms for a line of 160 segments, which was 2.0, and no frame loses its line now, as up to 3 of every 2000 did ([`8f406e6`](https://github.com/Niiihuel/Lightmorph/commit/8f406e6)). Drawing the pieces of a line with coverage, as fills of one color need no union, would save most of what is left.

9. Done: an image is in memory once and not twice ([`1e797e8`](https://github.com/Niiihuel/Lightmorph/commit/1e797e8)), and a view that changes its size keeps its image on the GPU instead of uploading it in every frame. The gallery at rest holds 24 MB of its own instead of 34 on an AMD GPU; NVIDIA's driver adds 53. A photo is kept compressed and shown from a raster of about the size it has on the screen: its decoded pixels stay only for the pictures drawn last, 32 MB among all, and until nothing moves. Another thread decodes those that are near the screen before they show.

10. Done: what the last animation needed goes back to the system when nothing has moved for 2 seconds ([`61380fa`](https://github.com/Niiihuel/Lightmorph/commit/61380fa)), in every host. Opening a menu took the gallery from 29 to 77 MB of an NVIDIA GPU for as long as nothing changed; now 45 stay.

11. Done: a list solves again only the rows whose height changed, and the others move. A row that comes in used to solve them all. Instructions of the CPU per frame of a table of 10,000 rows that scrolls 20 points a frame, without drawing it:

   | Heights | Before | Now |
   | --- | --- | --- |
   | `setRowHeight` | 18.1 M | 0.57 M |
   | The delegate's, one per row | 15.2 M | 0.59 M |
   | Those of the content | 12.0 M | 0.66 M |

12. Done: a frame visits only the views that animate and the corners that change, and no longer the whole tree twice. A window with 2,000 views that do nothing takes 0.8 us a frame instead of 95.

13. Done: a list whose size animates, as when a sidebar opens beside it, is laid out once for the size it ends with. It used to be solved again in every frame.

14. Done: `script/build_release.sh` builds the gallery with link-time optimization and a profile of its use. A frame of a list takes 62 us instead of 70, and the program 18.3 MB instead of 20.8.

15. Done: the SDL host hands the scene a pointer's last place once per display update, or before any other event, as UIKit does. Each report of a mouse lays the scene out, and a gaming mouse sends 1,000 a second. Asking for layout, an animation's next step or a timer no longer redraws the whole view either (`Layer::requestUpdate`, [`b9c3bda`](https://github.com/Niiihuel/Lightmorph/commit/b9c3bda)), and a lens at rest, a line of text whose place gets wider and the masks of a scroll view's edges are not made again. Dragging the edge of a column of a split view, for each frame at 60 Hz, in a Release build:

   | | Before | Now |
   | --- | --- | --- |
   | Instructions of the CPU, mouse at 1,000 Hz | 36 M | 12 M |
   | Pixels drawn | 100 % | 55 % |
   | Render passes | 52 | 33 |

16. Done: the SDL host draws on a thread of its own (`lightmorph::vulkan::RenderThread`), as Android's does. The main thread lays out and commits, and what it waits for, the window's events and the compositor's answer, ends one same sleep. A page of pictures that scrolls at 120 Hz on an AMD integrated GPU, against a Wayland compositor made for the measure:

   | | Before | Now |
   | --- | --- | --- |
   | What asks for the main thread waits (median, 95 %) | 4.2 ms, 7.9 ms | 0.03 ms, 0.09 ms |
   | The main thread | 20.6 % of a core | 6.5 % |
   | All threads | 21.1 % | 24.0 % |
   | Frames that take 7 ms to lay out | 60 per second | 120 |

   - A frame waits for the display's answer to the last one, so that it has the newest input. After one that came a refresh late, the next 30 are laid out while the last is drawn: waiting would show half the rate. Nothing limits the rate.
   - While a window changes size, the main thread waits for the frame of the new size, 100 ms at most. On Wayland that frame goes after SDL acknowledges the size and none of the old size goes after it, so the content and the decorations change together.
   - `MORPHGLASS_RENDER_THREAD=0` draws on the main thread, to compare, as does a filter or a content of an application's that cannot be drawn on another one.
   - On X11 both threads share SDL's connection to the server. Where the driver copies each frame through it, as in `Xvfb`, the main thread waits for the copy to end as it did before.

17. Done: the thread that renders draws a text, the first time that a frame shows it. Where there is one, the commit used to draw every text of the tree, in sight or not, keep its pixels, and leave out a text too long for one picture: a `TextView` higher than 16,384 pixels was blank. So any thread may call `TextLayout::rasterize`: Pango and Android's canvas stand behind a lock, Core Text's lines behind one of their layout, and DirectWrite needs none. Hit testing and carets stay with the thread that made the layout.

    What is left to the main thread is to lay the lines out. On Android each question to Java costs, and where a line may break most of all, so `AndroidText.cpp` keeps the answers, up to about a megabyte of each kind, and `PlainSegments.h` divides text of common characters by itself. It repeats the rules of `segmentText` in Java: change both. Linux keeps up to 8 MB of shaped text, whole paragraphs too. Milliseconds of the main thread, in the middle and for 5 frames of every 100:

    | | Linux, Radeon 780M | Android's emulator |
    | --- | --- | --- |
    | A page of 60 new labels | 13.5 and 20.6, now 7.3 and 9.8 | 37.9 and 95.1, now 8.0 and 10.5 |
    | The same page again | 8.6 and 9.5, now 1.9 and 2.1 | 35.1 and 97.5, now 1.7 and 2.7 |
    | A clock of two labels | 0.52 and 0.91, now 0.07 and 0.18 | 0.91 and 1.15, now 0.20 and 0.31 |
    | A list that scrolls | 0.17 and 1.05, now 0.10 and 0.67 | 0.30 and 4.80, now 0.27 and 0.90 |

    The page takes 33 MB of memory instead of 105 on Linux, and 33 of native memory instead of 66 on Android. What is left of a new page is the first measure of each word.

At rest nothing runs: the gallery takes 0 % of a core and its threads wake up once in 4 seconds (NVIDIA's driver wakes one of its own 4 times per second).

Memory: every test and every page of the gallery run without leaks, memory errors or undefined behavior under Clang's sanitizers (`-fsanitize=address,undefined`); what is left is D-Bus's and the graphics driver's. `MorphglassGalleryTests <first page> <end> [seed]` opens each page, uses it at random and closes it while it moves, and fails if anything throws or stays in memory. It found that views out of their window kept their animations, and what those retained, for good, and that a second request during a transition ended the application. The tests also pass under ThreadSanitizer.

Lightmorph warns about two things on Linux, neither of which is a fault. `Portal unnamed layer cannot find source` comes when a menu closes: the container of its morph is drawn first, before the layers its portals show. The backdrop filter that draws beyond its margin is the lens of the glass, cropped to its shape on purpose.

## Platforms

| Platform | Host | Compiled | Run |
| --- | --- | --- | --- |
| Web, WebGL 2 | Morphglass's | Yes, on 2026-12-27 | Yes, in Chromium, and the page of the video in WebKitGTK. In Safari 27 that page, whose pixels were read, as the Mac of Actions shows no page at all, before the engine took the pictures from the element |
| Web, WebGPU | Morphglass's | Yes, the same | Not in Safari. Yes, in Chromium on Linux with an AMD card. With NVIDIA's the browser loses the device, also with a page that only clears its canvas |
| Android | Morphglass's | Yes, x86_64, the same | In an emulator, where a field was typed in with Google's keyboard. The engine's glass, menus and masked corners were seen on a phone with an Adreno 830, in another application. The gallery not on a device, and so neither what the player does there with the buffers of a real decoder |
| Linux | SDL3 | Yes, Clang | The whole gallery and every test, on Wayland (sway, headless) with NVIDIA, driven by a virtual pointer and keyboard; the host's test and parts of the gallery also with AMD, and under the address and undefined behavior sanitizers. Also on a physical display under another Wayland compositor, before the text field. The tests also pass in a clean Arch Linux container with Mesa's software driver. On X11 only the player of videos, in a virtual screen. Not on GNOME |
| Windows | SDL3 | Yes, on 2026-12-27 in Actions with ClangCL, and with LLVM's MinGW, FFmpeg included | Every test and the gallery, where a field was typed in, in Actions with Mesa's software driver; the same with Wine, and the player of videos, with the processor and with the graphics card. Not on a computer with a display, a graphics card or an input method |
| macOS, iOS | Morphglass's | Yes, on 2026-12-27 in Actions, with the iOS gallery; the Mac's was last built there for 0.0.3 | The tests, on macOS in Actions, with those of the player of videos and of the keyboard in a window. In the iPhone's simulator, an application that types, composes, corrects, copies and pastes, with its keyboard and with a hardware one (`script/ios/test.sh`, by hand). The iOS gallery was only opened there before the player |
| tvOS | Morphglass's, the same as iOS's | Yes, on 2026-12-28 in Actions | In the simulator of an Apple TV, eight pages of the gallery were looked at (`script/tvos/look.sh`). At first some openings stayed at the home screen with the gallery running and no report of a crash. Since the script waits after it closes one before it opens the next, all eight opened. Not with a remote nor on an Apple TV |
| Android TV | Morphglass's, the same as Android's, which knows a television by itself | Yes, for x86-64 | The gallery on 2026-12-28, in an emulator of Android 14 that says it is a television, with the keys of a remote: the lists, a form, the search and its keyboard, an alert, the posters, the player and Back. In the emulator of Android TV 16 it ends as it opens, in the copy of a picture to the memory of the graphics driver, and why is not known for certain. The gallery not on a television. A music application opened on one with Android 14, a Mali-G52 and only 32 bits, where keys sent over adb moved the focus: 44 to 60 frames a second as it moves, and 6 to 11 when the whole screen changes. That was version 0.0.8, whose engine needed a change to compile for 32 bits. Not with the remote in the hand |
| Linux as a television | SDL3, with `SDLHost::Options::isTelevision` | Yes, Clang | The gallery on 2026-12-28, with the keys of a keyboard as the remote's, and the tests of the focus. Not with a remote nor on a television |
