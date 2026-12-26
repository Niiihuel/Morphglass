<!--
Created by ktiays on 2026/12/22.
Copyright (c) 2026 ktiays. All rights reserved.
-->

# System Symbols (`Morphglass.resources`)

UIKit ships outlines for the symbols Morphglass and KitGallery name, drawn by the [Phosphor](https://phosphoricons.com) icon set (MIT License), in [`Resources/Symbols`](../Resources/Symbols). [`script/resources/import_phosphor.py`](../script/resources/import_phosphor.py) maps each symbol to its Phosphor icon and writes them; to add a symbol, add it there and to [`Resources/System.json`](../Resources/System.json) and run the script again. The script also gives each drawing the size and the stroke that a symbol of its name has next to text on Apple's platforms, which are measurements and not artwork, so that layouts made for one fit the other. A few that Phosphor lacks, or draws in other proportions, are simple shapes of our own. With `MORPHGLASS_BUILD_SYSTEM_RESOURCES=OFF`, `Image::systemNamed(...)` returns null and controls fall back to text labels.

It does not commit, bundle, or extract Apple SF Symbols or any proprietary icon artwork.

> [!CAUTION]
> **License & Compliance Notice (Apple SF Symbols)**
>
> Although it is technically possible to supply vector glyph outlines exported from Apple's SF Symbols (for example, extracted locally on macOS into the JSON format below) to drive `Image::systemNamed(...)` across platforms, **doing so on non-Apple platforms (Web, Android, Windows, Linux) or redistributing extracted SF Symbols artwork violates Apple's SF Symbols license terms**.
>
> - **Do NOT use extracted Apple SF Symbols in commercial products.**
> - **Avoid using extracted Apple SF Symbols in formal or production projects altogether**, even non-commercial ones.
> - For any real or cross-platform project, supply outlines converted from an open-source or properly licensed icon set (such as Lucide, Phosphor, Tabler, or Material Symbols).

---

## Providing Your Own Vector Symbol Outlines

`Morphglass` compiles symbol outlines listed in [`Resources/System.json`](../Resources/System.json) (or your own manifest) into a binary `Morphglass.resources` archive using [`script/resources/build_resources.py`](../script/resources/build_resources.py).

To build with a directory of your own compliant vector symbol JSON files:

```sh
cmake -S . -B .build/debug \
    -DMORPHGLASS_SYSTEM_SYMBOLS_DIR=/path/to/your/symbol-outlines
```

Each symbol named `<name>` in the manifest resolves to `<MORPHGLASS_SYSTEM_SYMBOLS_DIR>/<name>.json` with the following schema:

```json
{
  "name": "checkmark",
  "variants": [
    {
      "weight": "regular",
      "scale": "medium",
      "contentSize": [1.0, 1.0],
      "alignmentRect": [0.0, 0.0, 1.0, 1.0],
      "baselineOffset": 0.0,
      "layers": [
        {
          "path": "M 0.1 0.5 L 0.4 0.2 L 0.9 0.8 L 0.4 0.35 Z",
          "operation": "fill",
          "fillRule": "nonZero"
        }
      ]
    }
  ]
}
```

- **`weight`**: one of `ultraLight`, `thin`, `light`, `regular`, `medium`, `semibold`, `bold`, `heavy`, `black`.
- **`scale`**: one of `small`, `medium`, `large`.
- **`contentSize`**: `[width, height]` normalized to `1 pt` font size.
- **`alignmentRect`**: `[x, y, width, height]` normalized to `1 pt` font size.
- **`baselineOffset`**: baseline offset from the alignment box bottom, normalized to `1 pt`.
- **`layers`**: filled outlines in order: SVG path commands (`M/L/H/V/C/S/Q/T/Z`) with `y` pointing up from the content's bottom-left corner, `fillRule` (`nonZero` or `evenOdd`), and `operation` (`fill`, or `clear` to punch out prior layers).

A symbol needs a variant for every `scale`.

When a requested weight is not present in the archive, `Morphglass` selects the nearest available weight automatically. You can also load custom symbol bundles at runtime via `ResourceBundle::fromFile(...)` or `ResourceBundle::setSystemResourcesPath(...)`.
