#!/usr/bin/env python3
# Created by niihuel on 2026/12/25.
# Copyright (c) 2026 niihuel. All rights reserved.
"""Writes Resources/Symbols: the system symbols' outlines, drawn by the Phosphor icon set (MIT License).

    import_phosphor.py <checkout of https://github.com/phosphor-icons/core> [--output Resources/Symbols]

Symbols keep the names UiUi asks for (Image::systemNamed). Phosphor's strokes are 12, 16 and 24 units for a
circle of 208, which at `UNIT` match the light, regular and bold strokes of the platform's symbols; the
medium and semibold weights lie between its regular and bold outlines.
"""
import argparse
import bisect
import json
import math
import pathlib
import re

ROOT = pathlib.Path(__file__).resolve().parents[2]
# Font sizes per Phosphor unit: a circle of 208 units is 1.17 font sizes wide.
UNIT = 1.17 / 208
CAP_CENTER = 0.352
SCALES = {"small": 0.78, "medium": 1.0, "large": 1.28}
# Symbol: Phosphor icon, whether it is the filled one, and its size relative to Phosphor's.
SYMBOLS = {
    "1.circle": ("number-circle-one", False, 1),
    "2.circle": ("number-circle-two", False, 1),
    "archivebox": ("archive", False, 1),
    "arrow.up.and.down.text.horizontal": ("arrows-out-line-vertical", False, 1),
    "arrow.up.arrow.down": ("arrows-down-up", False, 1),
    "bell.fill": ("bell", True, 1),
    "bookmark": ("bookmark-simple", False, 1),
    "bubble.left": ("chat-circle", False, 1),
    "button.horizontal": ("rectangle", False, 1),
    "chart.bar.fill": ("chart-bar", True, 1),
    "checkmark": ("check", False, 0.9),
    "chevron.backward": ("caret-left", False, 1),
    "chevron.down": ("caret-down", False, 1),
    "chevron.forward": ("caret-right", False, 1),
    "chevron.up.chevron.down": ("caret-up-down", False, 1),
    "circle": ("circle", False, 1),
    "circle.fill": ("circle", True, 1),
    "circlebadge.fill": ("circle", True, 0.55),
    "clock": ("clock", False, 1),
    "decrease.indent": ("text-outdent", False, 1),
    "doc.badge.plus": ("file-plus", False, 1),
    "doc.on.clipboard": ("clipboard-text", False, 1),
    "arrow.uturn.backward": ("arrow-u-up-left", False, 1),
    "arrow.uturn.forward": ("arrow-u-up-right", False, 1),
    "doc.on.doc": ("files", False, 1),
    "dock.rectangle": ("square-half-bottom", False, 1),
    "drop.halffull": ("drop-half-bottom", False, 1),
    "ellipsis": ("dots-three-outline", True, 0.72),
    "exclamationmark.triangle": ("warning", False, 1),
    "flag": ("flag", False, 1),
    "folder.badge.plus": ("folder-plus", False, 1),
    "hand.tap": ("hand-tap", False, 1),
    "heart": ("heart", False, 1),
    "heart.fill": ("heart", True, 1),
    "house.fill": ("house", True, 1),
    "increase.indent": ("text-indent", False, 1),
    "info.circle": ("info", False, 1),
    "keyboard": ("keyboard", False, 1),
    "line.3.horizontal": ("list", False, 1),
    "list.number": ("list-numbers", False, 1),
    "list.dash": ("list-dashes", False, 1),
    "location.fill": ("navigation-arrow", True, 1),
    "magnifyingglass": ("magnifying-glass", False, 1),
    "minus": ("minus", False, 0.9),
    "minus.circle.fill": ("minus-circle", True, 1),
    "nosign": ("prohibit", False, 1),
    "person.crop.circle": ("user-circle", False, 1),
    "photo": ("image", False, 1),
    "pin": ("push-pin", False, 1),
    "play.fill": ("play", True, 1),
    "plus": ("plus", False, 0.9),
    "plus.circle.fill": ("plus-circle", True, 1),
    "plus.square.on.square": ("stack-plus", False, 1),
    "plusminus": ("plus-minus", False, 1),
    "progress.indicator": ("spinner", False, 1),
    "questionmark": ("question-mark", False, 1),
    "rectangle.split.3x1": ("columns", False, 1),
    "scissors": ("scissors", False, 1),
    "sidebar.left": ("sidebar-simple", False, 1),
    "slider.horizontal.3": ("sliders-horizontal", False, 1),
    "sparkles": ("sparkle", False, 0.9),
    "speaker.fill": ("speaker-none", True, 1),
    "speaker.wave.3.fill": ("speaker-high", True, 1),
    "square.and.arrow.up": ("export", False, 1),
    "square.grid.2x2": ("squares-four", False, 1),
    "square.on.square": ("copy", False, 1),
    "star": ("star", False, 1),
    "sun.max.fill": ("sun", True, 1),
    "sun.min": ("sun-dim", False, 1),
    "switch.2": ("toggle-right", False, 0.87),
    "wifi": ("wifi-high", False, 1),
    "lightbulb": ("lightbulb", False, 1),
    "person.2": ("users", False, 1),
    "tag": ("tag", False, 1),
    "textformat": ("text-aa", False, 1),
    "trash": ("trash", False, 1),
    "waveform": ("waveform", False, 1),
    "xmark.circle.fill": ("x-circle", True, 1),
    "character.cursor.ibeam": ("cursor-text", False, 1),
    "square.stack": ("stack", False, 1),
    "calendar": ("calendar-blank", False, 1),
    "tray": ("tray", False, 1),
    "xmark": ("x", False, 0.9),
    "mic.fill": ("microphone", True, 1),
    "star.fill": ("star", True, 1),
    "lightbulb.fill": ("lightbulb", True, 1),
    "person.2.fill": ("users", True, 1),
    "music.note.list": ("playlist", False, 1),
    "house": ("house", False, 1),
    "person": ("user", False, 1),
    "person.fill": ("user", True, 1),
    "paintpalette": ("palette", False, 1),
    "eyedropper": ("eyedropper", False, 1),
    "arrow.clockwise": ("arrow-clockwise", False, 1),
    "folder": ("folder", False, 1),
    "envelope": ("envelope-simple", False, 1),
    "book": ("book-open", False, 1),
    "square.and.pencil": ("note-pencil", False, 1),
    "chevron.up": ("caret-up", False, 1),
    "bold": ("text-b", False, 1),
    "italic": ("text-italic", False, 1),
    "underline": ("text-underline", False, 1),
    "strikethrough": ("text-strikethrough", False, 1),
    "checkmark.circle.fill": ("check-circle", True, 1),
    "gearshape": ("gear", False, 1),
    "radio": ("radio", False, 1),
    "arrowshape.turn.up.left": ("arrow-bend-up-left", False, 1),
    "paperplane": ("paper-plane-tilt", False, 1),
    "line.3.horizontal.decrease": ("funnel-simple", False, 1),
    "text.alignleft": ("text-align-left", False, 1),
    "text.aligncenter": ("text-align-center", False, 1),
    "text.alignright": ("text-align-right", False, 1),
    "text.justify": ("text-align-justify", False, 1),
    "highlighter": ("highlighter", False, 1),
    "printer": ("printer", False, 1),
    "list.bullet": ("list-bullets", False, 1),
    "tablecells": ("table", False, 1),
    "gauge": ("gauge", False, 1),
    "link": ("link", False, 1),
    "pencil": ("pencil-simple", False, 1),
    "questionmark.circle": ("question", False, 1),
    "globe": ("globe", False, 1),
    "paintbrush": ("paint-brush", False, 1),
    "doc": ("file", False, 1),
    "rectangle.stack": ("cards", False, 1),
    "list.bullet.indent": ("tree-view", False, 1),
    "checklist": ("list-checks", False, 1),
    "lightbulb": ("lightbulb", False, 1),
    "camera": ("camera", False, 1),
    "camera.fill": ("camera", True, 1),
    "map": ("map-trifold", False, 1),
    "lock": ("lock-simple", False, 1),
    "person.2": ("users", False, 1),
    "hand.draw": ("hand-swipe-right", False, 1),
}


def arc_to_cubics(x0, y0, rx, ry, rotation, large, sweep, x, y):
    """SVG's endpoint arc (SVG 1.1, F.6) as cubic curves of at most a quarter turn."""
    if (x0, y0) == (x, y):
        return []
    rx, ry = abs(rx), abs(ry)
    if not rx or not ry:
        return [(x0, y0, x, y, x, y)]
    phi = math.radians(rotation)
    cos, sin = math.cos(phi), math.sin(phi)
    dx, dy = (x0 - x) / 2, (y0 - y) / 2
    px, py = cos * dx + sin * dy, -sin * dx + cos * dy
    grow = math.sqrt(max(1, (px / rx) ** 2 + (py / ry) ** 2))
    rx, ry = rx * grow, ry * grow
    below = (rx * py) ** 2 + (ry * px) ** 2
    factor = math.sqrt(max(0, ((rx * ry) ** 2 - below) / below)) * (-1 if large == sweep else 1)
    cx, cy = factor * rx * py / ry, -factor * ry * px / rx
    start = math.atan2((py - cy) / ry, (px - cx) / rx)
    turn = math.atan2((-py - cy) / ry, (-px - cx) / rx) - start
    if sweep and turn < 0:
        turn += 2 * math.pi
    elif not sweep and turn > 0:
        turn -= 2 * math.pi
    count = max(1, math.ceil(abs(turn) / (math.pi / 2) - 1e-9))
    step = turn / count
    handle = 4 / 3 * math.tan(step / 4)
    middle_x, middle_y = (x0 + x) / 2, (y0 + y) / 2

    def place(u, v):
        u, v = rx * u + cx, ry * v + cy
        return cos * u - sin * v + middle_x, sin * u + cos * v + middle_y

    curves = []
    for index in range(count):
        a, b = start + index * step, start + (index + 1) * step
        curves.append((
            *place(math.cos(a) - handle * math.sin(a), math.sin(a) + handle * math.cos(a)),
            *place(math.cos(b) + handle * math.sin(b), math.sin(b) - handle * math.cos(b)),
            *place(math.cos(b), math.sin(b)),
        ))
    curves[-1] = (*curves[-1][:4], x, y)
    return curves


def parse(data):
    """SVG path data as absolute (command, coordinates) with only M, L, C and Z."""
    number = re.compile(r"[\s,]*([-+]?(?:\d*\.\d+|\d+\.?)(?:[eE][-+]?\d+)?)")
    flag = re.compile(r"[\s,]*([01])")
    result = []
    position, command = 0, None
    x = y = start_x = start_y = 0.0
    control = None

    def take(pattern=number):
        nonlocal position
        match = pattern.match(data, position)
        if not match:
            raise ValueError(f"bad path data at {position}: {data[position:position + 20]!r}")
        position = match.end()
        return float(match.group(1))

    while True:
        while position < len(data) and data[position] in " \t\r\n,":
            position += 1
        if position == len(data):
            return result
        if data[position].isalpha():
            command = data[position]
            position += 1
        relative = command.islower()
        kind = command.upper()
        ox, oy = (x, y) if relative else (0.0, 0.0)
        previous_control, control = control, None
        if kind == "Z":
            result.append(("Z", ()))
            x, y = start_x, start_y
        elif kind == "M":
            x, y = ox + take(), oy + take()
            start_x, start_y = x, y
            result.append(("M", (x, y)))
            command = "l" if relative else "L"
        elif kind in "LHV":
            x, y = (ox + take() if kind != "V" else x), (oy + take() if kind != "H" else y)
            result.append(("L", (x, y)))
        elif kind in "CS":
            if kind == "C":
                first = (ox + take(), oy + take())
            else:
                first = (2 * x - previous_control[0], 2 * y - previous_control[1]) if previous_control else (x, y)
            control = (ox + take(), oy + take())
            x, y = ox + take(), oy + take()
            result.append(("C", (*first, *control, x, y)))
        elif kind in "QT":
            if kind == "Q":
                control = (ox + take(), oy + take())
            else:
                control = (2 * x - previous_control[0], 2 * y - previous_control[1]) if previous_control else (x, y)
            end = (ox + take(), oy + take())
            toward = lambda point: (point[0] + (control[0] - point[0]) * 2 / 3, point[1] + (control[1] - point[1]) * 2 / 3)
            result.append(("C", (*toward((x, y)), *toward(end), *end)))
            x, y = end
        elif kind == "A":
            rx, ry, rotation, large, sweep = take(), take(), take(), take(flag), take(flag)
            end = (ox + take(), oy + take())
            result += [("C", curve) for curve in arc_to_cubics(x, y, rx, ry, rotation, large, sweep, *end)]
            x, y = end
        else:
            raise ValueError(f"unsupported path command {command!r}")


def bounds(path):
    points = []
    x = y = 0.0
    for command, values in path:
        if command == "C":
            x1, y1, x2, y2, x3, y3 = values
            for index in range(1, 17):
                t = index / 16
                a, b, c, d = (1 - t) ** 3, 3 * t * (1 - t) ** 2, 3 * t * t * (1 - t), t ** 3
                points.append((a * x + b * x1 + c * x2 + d * x3, a * y + b * y1 + c * y2 + d * y3))
        elif values:
            points.append(values)
        if values:
            x, y = values[-2:]
    xs, ys = zip(*points)
    return min(xs), min(ys), max(xs), max(ys)


def between(light, bold, amount):
    """The outline between two of the same structure, or None."""
    if [command for command, _ in light] != [command for command, _ in bold]:
        return None
    return [
        (command, tuple(a + (b - a) * amount for a, b in zip(first, second)))
        for (command, first), (_, second) in zip(light, bold)
    ]


def variant(path, weight, scale, size):
    left, top, right, bottom = bounds(path)
    unit = UNIT * size * SCALES[scale]
    number = lambda value: f"{round(value, 4) + 0:g}"
    # The archive's y points up from the outline's bottom-left corner.
    data = " ".join(
        command + " ".join(
            number((value - left) * unit if index % 2 == 0 else (bottom - value) * unit)
            for index, value in enumerate(values)
        )
        for command, values in path
    )
    width, height = round((right - left) * unit, 4), round((bottom - top) * unit, 4)
    return {
        "weight": weight,
        "scale": scale,
        "contentSize": [width, height],
        "alignmentRect": [0, 0, width, height],
        # Icons are centered on the capitals beside them.
        "baselineOffset": round((bottom - 128) * unit - CAP_CENTER, 4),
        "layers": [{"path": data, "operation": "fill", "fillRule": "nonZero"}],
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("checkout", type=pathlib.Path)
    parser.add_argument("--output", type=pathlib.Path, default=ROOT / "Resources/Symbols")
    arguments = parser.parse_args()
    arguments.output.mkdir(parents=True, exist_ok=True)

    def outline(icon, style):
        suffix = "" if style == "regular" else f"-{style}"
        text = (arguments.checkout / "assets" / style / f"{icon}{suffix}.svg").read_text()
        return [command for data in re.findall(r'<path d="([^"]+)"', text) for command in parse(data)]

    uneven = []
    for name, (icon, filled, size) in SYMBOLS.items():
        if filled:
            weights = {"regular": outline(icon, "fill")}
        else:
            regular, bold = outline(icon, "regular"), outline(icon, "bold")
            weights = {"light": outline(icon, "light"), "regular": regular}
            weights["medium"] = between(regular, bold, 0.35) or regular
            weights["semibold"] = between(regular, bold, 0.75) or bold
            weights["bold"] = bold
            if weights["medium"] is regular:
                uneven.append(name)
        symbol = {
            "name": name,
            "source": f"Phosphor Icons, {icon}",
            "variants": [variant(path, weight, scale, size) for weight, path in weights.items() for scale in SCALES],
        }
        (arguments.output / f"{name}.json").write_text(json.dumps(symbol, separators=(",", ":")) + "\n")
    # The bundle only has what its catalog names.
    path = arguments.output.parent / "System.json"
    catalog = json.loads(path.read_text())
    for name in sorted(set(SYMBOLS) - set(catalog["symbols"])):
        bisect.insort(catalog["symbols"], name)
    path.write_text(json.dumps(catalog, indent=2) + "\n")
    print(f"{len(SYMBOLS)} symbols; {len(uneven)} without intermediate weights: {', '.join(uneven)}")


if __name__ == "__main__":
    main()
