# Third-Party Notices

Morphglass uses or adapts the following third-party software components and assets.

---

## UiUi

- **Location:** Morphglass is based on it: files that came from it name their author at the top
- **Upstream:** https://github.com/ktiays/UiUi at `02fb4205e49ebdb05eb595f1b6b293a667ec7e55`
- **Copyright:** Copyright (c) 2026 ktiays
- **License:** MIT License (`LICENSE`)

---

## Respring

- **Location:** `include/Morphglass/Animation/Spring.h`, `Source/Animation/Spring.cpp`
- **Upstream:** https://github.com/ktiays/Respring
- **License:** MIT License (`Documentation/Licenses/Respring.txt`)

```text
MIT License

Copyright (c) 2024 ktiays

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

---

## Lightmorph

- **Location:** Fetched automatically into `External/Lightmorph` during build
- **Upstream:** https://github.com/Niiihuel/Lightmorph, based on https://github.com/ktiays/IPR
- **License:** MIT License

Lightmorph bundles Clipper2 (Boost Software License 1.0), RTree (Public Domain / MIT), and MaxRects (Public Domain). See Lightmorph's `THIRD_PARTY_NOTICES.md` for full license texts.

---

## stb_image (Web backend)

- **Location:** Used by `Platform/Web/Images/ImageDecoder.cpp` via Emscripten's bundled `stb_image.h`
- **Upstream:** https://github.com/nothings/stb
- **Author:** Sean Barrett
- **License:** Dual-licensed under MIT License or Public Domain (Unlicense)

---

## stb_image (Linux and Windows builds)

- **Location:** `ThirdParty/stb/stb_image.h` (v2.34, commit 21866938dc8288aec83f31bb02e655a0d3847cd7), used by `Platform/Web/Images/ImageDecoder.cpp`
- **Upstream:** https://github.com/nothings/stb
- **Author:** Sean Barrett
- **License:** Dual-licensed under MIT License or Public Domain (Unlicense); the full text is at the end of the file

---

## AccessKit (Linux and Windows builds)

- **Location:** Release 0.24.0 of its C bindings, fetched automatically into `External/AccessKit` during the build and linked statically into every application of the SDL host on Linux on x86-64; on Windows its `accesskit.dll` is copied beside each one
- **Upstream:** https://github.com/AccessKit/accesskit-c
- **License:** MIT License or Apache License 2.0; parts derived from Chromium are under its BSD 3-Clause License (`Documentation/Licenses/AccessKit.txt`)

---

## libwebp (Windows build)

- **Location:** The decoder of release 1.6.0, fetched automatically into `External/WebP` during the build and linked statically into every application
- **Upstream:** https://chromium.googlesource.com/webm/libwebp
- **License:** BSD 3-Clause License, with a grant of patents (`Documentation/Licenses/WebP.txt`)

---

## System libraries (Linux build)

The Linux build links these shared libraries of the system and distributes none of them. An application that ships copies must follow their licenses.

- **SDL 3** (https://libsdl.org): zlib License
- **FFmpeg** (https://ffmpeg.org), only with `MORPHGLASS_BUILD_FFMPEG`: LGPL 2.1 or later, or GPL when it is built with its GPL parts, as most distributions do
- **Pango** (https://gitlab.gnome.org/GNOME/pango) and **GLib** (https://gitlab.gnome.org/GNOME/glib): LGPL 2.1 or later
- **Cairo** (https://cairographics.org): LGPL 2.1 or MPL 1.1
- **Vulkan loader** (https://github.com/KhronosGroup/Vulkan-Loader): Apache License 2.0

---

## Phosphor Icons

- **Location:** `Resources/Symbols` (outlines converted by `script/resources/import_phosphor.py` from commit 2b75f3ad12b420c9504ef05df8d2564a28f8500e), compiled into every application that ships `Morphglass.resources`
- **Upstream:** https://github.com/phosphor-icons/core
- **License:** MIT License, Copyright (c) 2023 Phosphor Icons (`Documentation/Licenses/Phosphor.txt`)

---

## KitGallery Wallpapers

- **Location:** `KitGallery/Resources/KitGallery/Wallpapers`, resized and cropped; compiled only into KitGallery. `KitGallery/Resources/Video/raw/landscapes.mp4` is made of four of them by `script/resources/make_gallery_video.sh`
- **License:** CC0 1.0 Universal (public domain dedication), as recorded on Wikimedia Commons and the Internet Archive; NASA's is in the public domain

| File | Photograph | Author |
| --- | --- | --- |
| `waves_light.jpg` | [Big ocean surf wave](https://commons.wikimedia.org/wiki/File:Big_ocean_surf_wave_(Unsplash).jpg) | Austin Schmid |
| `waves_dark.jpg` | [Ocean waves rippling](https://commons.wikimedia.org/wiki/File:Ocean_waves_rippling_(Unsplash).jpg) | Tim Marshall |
| `coast_light.jpg` | [Na Pali Coast](https://commons.wikimedia.org/w/index.php?curid=62061974) | Christian Joudrey |
| `coast_dark.jpg` | [Milky Way Big Sur](https://commons.wikimedia.org/w/index.php?curid=61886423) | Robson Hatsukami Morgan |
| `sunset_light.jpg` | [Sunset in Vancouver](https://commons.wikimedia.org/wiki/File:Sunset_in_Vancouver_(Unsplash).jpg) | Ferdinand Stöhr |
| `sunset_dark.jpg` | [Purple and pink cloudy sky](https://commons.wikimedia.org/wiki/File:Purple_and_pink_cloudy_sky_(Unsplash).jpg) | Jeremy Bishop |
| `mountains_light.jpg` | [Open Water During Sunset](https://commons.wikimedia.org/wiki/File:Open_Water_During_Sunset_(Unsplash).jpg) | Ruston Youngblood |
| `mountains_dark.jpg` | [Purple Milky Way Silverthorne](https://commons.wikimedia.org/w/index.php?curid=61917048) | Nathan Anderson |
| `dunes_light.jpg` | [Standing on top of a sand dune](https://commons.wikimedia.org/wiki/File:Standing_on_top_of_a_sand_dune_(Unsplash).jpg) | Jonatan Pie |
| `dunes_dark.jpg` | [Desert Skies](https://commons.wikimedia.org/wiki/File:Desert_Skies_(Unsplash).jpg) | Jared Evans |
| `flowers_light.jpg` | [Dew-covered tulip](https://commons.wikimedia.org/wiki/File:Dew-covered_tulip_(Unsplash).jpg) | Boris Smokrovic |
| `flowers_dark.jpg` | [Minimal yellow tulip](https://commons.wikimedia.org/wiki/File:Minimal_yellow_tulip_(Unsplash).jpg) | Alistair Dent |
| `sea_light.jpg`, `sea_dark.jpg` | [iss065e144117](https://images.nasa.gov/details/iss065e144117) | NASA, Expedition 65 crew |
| `sky_light.jpg` | [Slemani clouds](https://archive.org/details/justin-hoot-kurdistan-timelapse-2023-04-30-slemani-clouds) | Justin Hoot |
| `sky_dark.jpg` | [Qaradax stars](https://archive.org/details/justin-hoot-kurdistan-timelapse-2022-08-23-qaradax-stars) | Justin Hoot |

---

## KitGallery Devices

- **Location:** `KitGallery/Resources/KitGallery/Devices`; compiled only into KitGallery
- **`airpods.png`:** [AirPods 3](https://commons.wikimedia.org/wiki/File:AirPods_3.jpg) by Yovt, CC0 1.0 Universal (public domain dedication), as recorded on Wikimedia Commons; cut out of its background and lightened. AirPods is a trademark of Apple Inc., which has no part in this project.
- **The others:** drawn by `script/resources/device_pictures.cpp`, under the license of Morphglass. They are no one's product.

---

## Vector Symbols & Apple SF Symbols Notice

Morphglass does not commit, bundle, or extract Apple SF Symbols artwork: its system symbols are Phosphor's outlines, and `MORPHGLASS_SYSTEM_SYMBOLS_DIR` replaces them.

Apple's SF Symbols are subject to Apple's license terms, which prohibit redistribution and use on non-Apple platforms. Do not use Apple SF Symbols in commercial products, and avoid relying on extracted SF Symbols in formal or production projects. See [Documentation/SystemSymbols.md](Documentation/SystemSymbols.md) for details.
