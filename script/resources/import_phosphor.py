#!/usr/bin/env python3
# Created by niihuel on 2026/12/25.
# Copyright (c) 2026 niihuel. All rights reserved.
"""Writes Resources/Symbols: the system symbols' outlines, drawn by the Phosphor icon set (MIT License).

    import_phosphor.py <checkout of https://github.com/phosphor-icons/core> [--output Resources/Symbols]

Symbols keep the names Morphglass asks for (Image::systemNamed), and take the sizes, the strokes and the room around
them that the platform's have, measured on it. Phosphor's strokes are 12, 16 and 24 units for a circle of 208;
the weights lie between those outlines, so that a symbol drawn larger or smaller keeps its stroke.
"""
import argparse
import bisect
import json
import math
import pathlib
import re

ROOT = pathlib.Path(__file__).resolve().parents[2]
# Font sizes per Phosphor unit: a circle of 208 units is as wide as the font's size.
UNIT = 1 / 208
# The room beside and above the drawing, in font sizes.
ROOM = 0.118, 0.078
ROOMS = {"circlebadge.fill": (0.0941, 0.0941)}
DRAWN = {"light": 12, "regular": 16, "bold": 24}
# The width of each weight's stroke, in units, and what each scale makes of it. Lines of their own are heavier.
STROKES = {"light": 12.5, "regular": 16.3, "medium": 19.3, "semibold": 21.6, "bold": 24.7}
SCALE_STROKES = {"small": 1.12, "medium": 1, "large": 0.92}
LINE_STROKES = {"light": 1.08, "regular": 1.09, "medium": 1.13, "semibold": 1.16, "bold": 1.18}
# How far a point can be in another weight of the same outline, in units.
MOVES = 20
CAP_CENTER = 0.352
SCALES = {"small": 0.78, "medium": 1.0, "large": 1.28}
# Lines of two or three corners, for the signs whose strokes show the most.
CHECKMARK = [((48, 132), (107, 207), (207, 48))]
CHEVRONS = {
    "forward": [((85, 46), (171, 128), (85, 210))],
    "backward": [((171, 46), (85, 128), (171, 210))],
    "down": [((46, 85), (128, 171), (210, 85))],
    "up": [((46, 171), (128, 85), (210, 171))],
    "up.down": [((67, 100), (128, 38), (189, 100)), ((67, 156), (128, 218), (189, 156))],
}
LINES = [((31.5, y), (224.5, y), 0.9) for y in (82, 128, 174)]
# The lines of a text, by how much of their width they take, and those of a list after its marks.
def text_lines(shares, side):
    left, right, pitch = 33.6, 222.4, 54.2
    rows = []
    for index, share in enumerate(shares):
        width = (right - left) * share
        start = {"left": left, "center": 128 - width / 2, "right": right - width}[side]
        y = 128 + (index - 1.5) * pitch
        rows.append(((start, y), (start + width, y)))
    return rows


ROWS = (66.5, 128, 189.5)


def arc(x, y, radius, first, last, turn=15):
    count = max(6, round(abs(last - first) / turn))
    angles = [math.radians(first + (last - first) * step / count) for step in range(count + 1)]
    return [(x + radius * math.cos(angle), y + radius * math.sin(angle)) for angle in angles]


def stroke(points, width=1):
    return [(a, b, width) for a, b in zip(points, points[1:])]


def pill(left, right, y, half, clockwise=True):
    """Filled, between the centers of its ends; the other way around it is a hole."""
    above, below = (y - half, y + half) if clockwise else (y + half, y - half)
    end = lambda x, first, last: [("C", curve) for curve in arc_to_cubics(x, first, half, half, 0, False, clockwise, x, last)]
    return [("M", (left, above)), ("L", (right, above)), *end(right, above, below), ("L", (left, below)),
            *end(left, below, above), ("Z", ())]


def switches(width):
    """Two, one over the other: the first is off, and the second is on. Their knobs are long, and a heavier stroke
    grows to both sides."""
    grown = width - STROKES["regular"]
    side = 96 + grown * 0.45
    left, right = 128 - side, 128 + side
    off, on, spacing = 45 + grown * 0.7, 41 + grown * 0.7, 15
    top = 128 - off - on - spacing / 2
    first, second = top + off, top + 2 * off + spacing + on
    inner = off - width

    def between(start, end, y, half, clockwise=True):
        return pill(start + half, end - half, y, half, clockwise)

    return [
        *between(left, right, first, off), *between(left + width, right - width, first, inner, False),
        *between(left + width + 6, left + 102, first, inner - 6),
        *between(left, right, second, on),
        *between(right - 98, right - width * 0.85, second, on - width * 0.88, False),
    ]


def digits():
    """1, 2 and 3 as short lines, for what is too small for a font's."""
    top, middle, bottom = ROWS
    one = [(35, top - 12), (45, top - 18), (45, top + 18)]
    two = arc(43, middle - 8.5, 10, -170, 40) + [(32, middle + 18), (55, middle + 18)]
    three = arc(43, bottom - 9, 9.5, -160, 90) + arc(43, bottom + 8.5, 10.5, -90, 160)
    return [*stroke(one, 0.85), *stroke(two, 0.66), *stroke(three, 0.66)]


def pencil(tip, end, share):
    """A solid one, whose thickness is a share of the stroke's, and grows less than it."""
    length = math.dist(tip, end)
    x, y = (end[0] - tip[0]) / length, (end[1] - tip[1]) / length

    def draw(width):
        half = (STROKES["regular"] + (width - STROKES["regular"]) * 0.45) * share / 2

        def at(along, across):
            return tip[0] + x * along - y * across, tip[1] + y * along + x * across

        neck, body, cap = half * 2.6, length - half * 2.7, length - half * 2
        parts = [
            [(0, 0), (neck, -half), (body, -half), (body, half), (neck, half)],
            [(cap, -half), (length - half * 0.5, -half), (length, -half * 0.5), (length, half * 0.5),
             (length - half * 0.5, half), (cap, half)],
        ]
        return [
            command
            for corners in parts
            for command in [
                *(("L" if index else "M", at(*corner)) for index, corner in enumerate(corners)), ("Z", ()),
            ]
        ]

    return draw


def solid(corners):
    """A filled shape whose corners are as round as a stroke."""
    def draw(width):
        path = [("L" if index else "M", corner) for index, corner in enumerate(corners)]
        edges = zip(corners, [*corners[1:], corners[0]])
        return [*path, ("Z", ()), *(command for edge in edges for command in line(edge, width))]

    return draw


# A player's, as slim as the platform's: Phosphor's bars are wider, and its triangles overlap.
PAUSE = [solid([(x, 40), (x + 43, 40), (x + 43, 216), (x, 216)]) for x in (63.5, 149.5)]


def triangles(sign):
    """Two that touch, toward one side."""
    return [solid([(128 + sign * tip, 128), *((128 + sign * (tip - 96), 128 + side * sign * 57) for side in (1, -1))])
            for tip in (104, -8)]


def page(sign):
    """Half of an open book, on one side of its spine."""
    def edge(outer, middle, inner):
        steps = [step / 6 for step in range(7)]
        return [
            (128 + sign * 106 * (1 - t), outer * (1 - t) ** 2 + 2 * middle * t * (1 - t) + inner * t * t) for t in steps
        ]

    top, bottom = edge(50, 34, 62), edge(200, 184, 212)
    return [*stroke(top), *stroke(bottom), (top[0], bottom[0], 1)]


BOOK = [*page(-1), *page(1), ((128, 62), (128, 212), 1)]
TRASH = [
    ((36, 62), (220, 62)),
    *stroke([(97, 62), *arc(110, 46, 13, 180, 270), *arc(146, 46, 13, 270, 360), (159, 62)]),
    *stroke([(53, 62), *arc(83, 206, 18, 175, 90), *arc(173, 206, 18, 90, 5), (203, 62)]),
    ((97, 98), (101, 188), 0.75), ((128, 98), (128, 188), 0.75), ((159, 98), (155, 188), 0.75),
]
SQUARE_AND_PENCIL = [
    *stroke([
        (140, 50), *arc(62, 80, 30, 270, 180), *arc(62, 194, 30, 180, 90), *arc(176, 194, 30, 90, 0), (206, 120),
    ]),
    pencil((104, 152), (228, 28), 1.9),
]
SHARE = [
    *stroke([(94, 92), *arc(74, 120, 28, 270, 180), *arc(74, 208, 28, 180, 90), *arc(182, 208, 28, 90, 0),
             *arc(182, 120, 28, 0, -90), (162, 92)]),
    ((128, 22), (128, 156)), ((87, 60), (128, 19), (169, 60)),
]
LOCK = [
    *stroke([(82, 116), *arc(128, 72, 46, 180, 360), (174, 116)]),
    *stroke([*arc(64, 136, 20, 270, 180), *arc(64, 220, 20, 180, 90), *arc(192, 220, 20, 90, 0),
             *arc(192, 136, 20, 0, -90), (64, 116)]),
]
# A page in front of a filled clipboard, which leaves some room around it.
PASTE = [
    *stroke([*arc(44, 104, 14, 270, 180), *arc(44, 224, 14, 180, 90), *arc(132, 224, 14, 90, 0), (146, 134),
             (102, 90), (44, 90)]),
    *stroke([(102, 90), (102, 134), (146, 134)]),
    solid([(100, 50), (218, 50), (218, 194), (180, 194), (180, 120), (116, 56), (100, 56)]),
    ((140, 32), (180, 32), 2),
]
BOLD = [
    ((76, 54), (76, 202), 1.4),
    *stroke([(76, 54), *arc(134, 89, 35, 270, 450), (76, 124)], 1.4),
    *stroke([(76, 124), *arc(144, 163, 39, 270, 450), (76, 202)], 1.4),
]

# An open box, with a dip at its front.
TRAY = [
    *stroke([(26, 134), *arc(80, 80, 18, 218, 270), *arc(176, 80, 18, 270, 322), (230, 134),
             *arc(208, 184, 22, 0, 90), *arc(48, 184, 22, 90, 180), (26, 134)]),
    *stroke([(26, 134), (96, 134), *arc(128, 138, 30, 175, 5), (160, 134), (230, 134)]),
]
# A window with a list at its side, and one with a bar at its top.
WINDOW = stroke([(33, 80), *arc(59, 82, 26, 180, 270), *arc(197, 82, 26, 270, 360), *arc(197, 174, 26, 0, 90),
                 *arc(59, 174, 26, 90, 180), (33, 80)])
SIDEBAR = [*WINDOW, ((99, 56), (99, 200)), *(((57, y), (75, y), 0.68) for y in (90, 113, 136))]
# What a player's buttons show. The arrow that skips forwards is the mirror image of the one that skips backwards.
def skip(forward, seconds):
    side = (lambda x: 256 - x) if forward else (lambda x: x)
    head = [(side(x), y) for x, y in ((138, 22), (138, 70), (102, 46))]
    return [
        *stroke([(side(x), y) for x, y in arc(128, 138, 92, -84, 226, 5)], 1.02),
        solid(head[::-1] if forward else head),
        *stroke([(80, 118), (98, 104), (98, 176)], 1.02),
        *stroke({
            10: [*arc(150, 123, 18, 180, 360), *arc(150, 157, 18, 0, 180), (132, 123)],
            15: [(166, 104), (138, 104), (135, 136), *arc(149, 153, 22, -115, 140)],
        }[seconds], 1.02),
    ]


AIRPLAY = [
    *stroke([(60, 176), *arc(50, 158, 18, 90, 180), *arc(50, 66, 18, 180, 270), *arc(206, 66, 18, 270, 360),
             *arc(206, 158, 18, 0, 90), (196, 176)]),
    solid([(128, 158), (170, 206), (86, 206)]),
]
AIRPLAY_AUDIO = [
    *stroke(arc(128, 120, 94, 137, 403), 0.66), *stroke(arc(128, 120, 65, 142, 398), 0.66),
    *stroke(arc(128, 120, 36, 158, 382), 0.66), solid([(128, 146), (168, 200), (88, 200)]),
]
FLASHLIGHT = [
    solid([(84, 32), (172, 32), (172, 44), (84, 44)]),
    solid([(84, 78), (172, 78), (150, 112), (150, 222), (106, 222), (106, 112)]),
]
ARROWS_OUT = [
    ((42, 100), (42, 42), (100, 42)), ((46, 46), (108, 108)),
    ((214, 156), (214, 214), (156, 214)), ((210, 210), (148, 148)),
]
ARROWS_IN = [
    ((108, 50), (108, 108), (50, 108)), ((104, 104), (40, 40)),
    ((148, 206), (148, 148), (206, 148)), ((152, 152), (216, 216)),
]
CAPTIONS = [
    *stroke([(108, 196), *arc(204, 174, 22, 90, 0), *arc(204, 66, 22, 0, -90), *arc(52, 66, 22, -90, -180),
             *arc(52, 174, 22, 180, 90), (66, 196), (74, 228), (108, 196)]),
    ((66, 104), (106, 104), 0.9), ((138, 104), (190, 104), 0.9),
    ((66, 146), (130, 146), 0.9), ((162, 146), (190, 146), 0.9),
]
GAUGE = [
    ((128, 128), 92),
    *(((128 + 58 * math.cos(a), 128 + 58 * math.sin(a)), (128.1 + 58 * math.cos(a), 128 + 58 * math.sin(a)), 0.95)
      for a in (math.radians(angle) for angle in (135, 180, 225, 270, 0, 45))),
    ((120, 138), (166, 86), 1.5), ((120, 138), (120.1, 138), 2.1),
]


def pip(inward):
    corners = [(66, 122), (112, 122), (112, 76)] if inward else [(112, 76), (66, 76), (66, 122)]
    line = ((58, 68), (110, 120)) if inward else ((68, 78), (112, 122))
    return [
        *stroke([(98, 194), *arc(44, 172, 22, 90, 180), *arc(44, 58, 22, 180, 270), *arc(196, 58, 22, 270, 360),
                 (218, 100)]),
        tuple(corners), line,
        solid([(134, 132), (236, 132), (236, 208), (134, 208)]),
    ]


PHOTO = [*WINDOW, ((82, 97), (82.1, 97), 1.75),
         solid([(42, 178), (88, 146), (118, 166), (162, 124), (214, 166), (212, 188), (196, 194), (60, 194)])]
TAB_BAR = [*WINDOW, ((90, 83), (166, 83), 0.75)]
# A head over shoulders that close at the bottom.
PERSON = [
    *stroke(arc(128, 72, 40, 0, 360)),
    *stroke([*((128 - 88 * math.cos(math.radians(t)), 206 - 54 * math.sin(math.radians(t))) for t in range(0, 181, 10)),
             *arc(202, 208, 14, 0, 90), *arc(54, 208, 14, 90, 180)]),
]
# A roof that reaches beyond its walls, and an open door.
HOUSE = [
    ((26, 122), (128, 32), (230, 122)),
    *stroke([(52, 100), *arc(70, 200, 18, 180, 90), *arc(186, 200, 18, 90, 0), (204, 100)]),
    solid([(104, 152), (152, 152), (152, 214), (104, 214)]),
]
WAVES = [
    ((128, 128), (128.1, 128), 2),
    *(line for radius in (54, 88, 122) for first in (-42, 138) for line in stroke(arc(128, 128, radius, first, first + 84), 0.85)),
]
MUSIC_LIST = [
    ((28, 70), (126, 70), 0.8), ((28, 114), (126, 114), 0.8), ((28, 158), (108, 158), 0.8),
    ((172, 48), (172, 196)), solid([(172, 48), (230, 34), (230, 68), (172, 82)]), ((145, 199), (154, 195), 2.7),
]
MUSIC_NOTE = [
    ((106, 52), (106, 196)), solid([(106, 52), (160, 36), (160, 78), (106, 94)]), ((72, 202), (84, 197), 3.2),
]
# A screen on its base, which is wider than Phosphor's.
LAPTOP = [
    *stroke([(23, 203.5), *arc(45, 74.5, 22, 180, 270), *arc(211, 74.5, 22, 270, 360), (233, 203.5)]),
    ((-11, 203.5), (267, 203.5)),
]
# Two marks of quotation in a balloon.
QUOTE_BUBBLE = [
    *stroke([(104, 196), *arc(198, 170, 26, 90, 0), *arc(198, 70, 26, 0, -90), *arc(58, 70, 26, -90, -180),
             *arc(58, 170, 26, 180, 90), (64, 196), (68, 230), (104, 196)]),
    *(line for x in (92, 160) for line in (((x, 109), (x + 0.1, 109), 1.8), *stroke(arc(x - 14, 113, 21, -10, 72), 0.75))),
]


def queue(first):
    """The lines of a text, with a triangle before the one that comes first, or last."""
    rows = [line[0][1] for line in text_lines((1, 1, 1, 1), "left")]
    marked = rows[0] if first else rows[-1]
    return [
        *(((74 if y == marked else 1.5, y), (254.5, y)) for y in rows),
        solid([(5, marked - 17), (36, marked), (5, marked + 17)]),
    ]


XMARK = [((56.5, 56.5), (199.5, 199.5)), ((56.5, 199.5), (199.5, 56.5))]
MINUS = [((53, 128), (203, 128))]
PLUS = [*MINUS, ((128, 53), (128, 203))]
# A ring, by its center and radius, and a handle that is heavier than it.
# A letter beside the cursor.
TYPING = [
    ((46.4, 209), (98.8, 75.9), (151.4, 209)), ((70, 166), (128, 166), 0.84), ((203.1, 42.4), (203.1, 241.5), 0.84),
    ((172, 42.4), (234, 42.4), 0.72), ((172, 241.5), (234, 241.5), 0.72),
]
MAGNIFIER = [((110, 110), 72.4), ((161, 161), (214, 214), 1.5)]
# Symbol: Phosphor icon, or lines of its own, whether it is the filled one or the one style to take, and its size relative to Phosphor's.
SYMBOLS = {
    "1.circle": ("number-circle-one", False, 1),
    "2.circle": ("number-circle-two", False, 1),
    "archivebox": ("archive", False, 1),
    "arrow.up.and.down.text.horizontal": ("arrows-out-line-vertical", False, 1),
    "arrow.up.arrow.down": ("arrows-down-up", False, 1.2),
    "bell.fill": ("bell", True, 1),
    "bookmark": ("bookmark-simple", False, 1.03),
    "bubble.left": ("chat-circle", False, 1),
    "button.horizontal": ("rectangle", False, 1),
    "chart.bar.fill": ("chart-bar", True, 1),
    "checkmark": (CHECKMARK, False, 1),
    "chevron.backward": (CHEVRONS["backward"], False, 1),
    "chevron.down": (CHEVRONS["down"], False, 1),
    "chevron.forward": (CHEVRONS["forward"], False, 1),
    "chevron.up.chevron.down": (CHEVRONS["up.down"], False, 1),
    "circle": ("circle", False, 1),
    "circle.fill": ("circle", True, 1),
    "circle.righthalf.filled": ("circle-half", True, 1),
    "circlebadge.fill": ("circle", True, 0.765),
    "clock": ("clock", False, 1),
    "decrease.indent": ("text-outdent", False, 1),
    "doc.badge.plus": ("file-plus", False, 1),
    "delete.left": ("backspace", False, 1),
    "doc.on.clipboard": (PASTE, False, 1),
    "doc.on.clipboard.fill": ("clipboard-text", True, 0.95),
    "arrow.uturn.backward": ("arrow-u-up-left", False, 1),
    "arrow.uturn.forward": ("arrow-u-up-right", False, 1),
    "doc.on.doc": ("files", False, 1.19),
    "dock.rectangle": ("square-half-bottom", False, 1),
    "drop.halffull": ("drop-half-bottom", False, 1),
    "ellipsis": ("dots-three", "bold", 1.18),
    "exclamationmark.triangle": ("warning", False, 1),
    "flag": ("flag", False, 1),
    "folder.badge.plus": ("folder-plus", False, 1.09),
    "hand.tap": ("hand-tap", False, 1),
    "heart": ("heart", False, 1),
    "heart.fill": ("heart", True, 1),
    "house.fill": ("house", True, 1.17),
    "increase.indent": ("text-indent", False, 1),
    "info.circle": ("info", False, 1),
    "keyboard": ("keyboard", False, 1),
    "line.3.horizontal": (LINES, False, 1),
    "list.number": (digits(), False, 1),
    "list.dash": ([((36, y), (52.5, y), 1.2) for y in ROWS], False, 1),
    "location.fill": ("navigation-arrow", True, 1),
    "magnifyingglass": (MAGNIFIER, False, 1),
    "magnifyingglass.and.chevron.down": (
        [*MAGNIFIER, ((221.2, 109.8), (262, 152.7), (302.9, 109.8), 0.92)], False, 1
    ),
    "minus": (MINUS, False, 1),
    "minus.circle.fill": ("minus-circle", True, 1),
    "nosign": ("prohibit", False, 1),
    "person.crop.circle": ("user-circle", False, 1),
    "photo": (PHOTO, False, 1.15),
    "pin": ("push-pin", False, 1),
    "play.fill": ("play", True, 1),
    "pause.fill": (PAUSE, False, 1),
    "backward.fill": (triangles(-1), False, 1),
    "gobackward.10": (skip(False, 10), False, 1.12),
    "goforward.10": (skip(True, 10), False, 1.12),
    "gobackward.15": (skip(False, 15), False, 1.12),
    "goforward.15": (skip(True, 15), False, 1.12),
    "airplay.video": (AIRPLAY, False, 1.12),
    "airplay.audio": (AIRPLAY_AUDIO, False, 1.12),
    "flashlight.off.fill": (FLASHLIGHT, False, 1),
    "arrow.up.left.and.arrow.down.right": (ARROWS_OUT, False, 0.98),
    "arrow.down.right.and.arrow.up.left": (ARROWS_IN, False, 0.98),
    "captions.bubble": (CAPTIONS, False, 1.1),
    "gauge.with.needle": (GAUGE, False, 1.1),
    "pip.enter": (pip(True), False, 1.1),
    "pip.exit": (pip(False), False, 1.1),
    "chevron.forward.2": ([((44, 46), (126, 128), (44, 210)), ((130, 46), (212, 128), (130, 210))], False, 1),
    "speaker.slash.fill": ("speaker-slash", True, 1),
    "speaker.wave.1.fill": ("speaker-low", True, 1),
    "forward.fill": (triangles(1), False, 1),
    "plus": (PLUS, False, 1),
    "plus.circle.fill": ("plus-circle", True, 1),
    "plus.square.on.square": ("stack-plus", False, 1),
    "plusminus": ("plus-minus", False, 1),
    "progress.indicator": ("spinner", False, 1),
    "questionmark": ("question-mark", False, 1),
    "rectangle.split.3x1": ("columns", False, 1),
    "scissors": ("scissors", False, 1.24),
    "rectangle.line.horizontal.inset.top": (TAB_BAR, False, 1.15),
    "sidebar.left": (SIDEBAR, False, 1.15),
    "slider.horizontal.3": ("sliders-horizontal", False, 1),
    "sparkles": ("sparkle", False, 1.05),
    "speaker.fill": ("speaker-none", True, 0.86),
    "speaker.wave.3.fill": ("speaker-high", True, 1.09),
    "square.and.arrow.up": (SHARE, False, 1),
    "square.grid.2x2": ("squares-four", False, 1.07),
    "square.on.square": ("copy", False, 1),
    "star": ("star", False, 1),
    "sun.max.fill": ("sun", True, 1),
    "sun.min": ("sun-dim", False, 1),
    "sun.horizon.fill": ("sun-horizon", True, 1),
    "sun.min.fill": ("sun-dim", True, 1),
    "switch.2": ([switches], False, 1),
    "wifi": ("wifi-high", False, 1),
    "wifi.slash": ("wifi-slash", False, 1),
    "bolt.fill": ("lightning", True, 1),
    "headphones": ("headphones", False, 1),
    "computermouse.fill": ("mouse-simple", True, 1),
    "gamecontroller.fill": ("game-controller", True, 1),
    # The platform has no symbol of this name.
    "bluetooth": ("bluetooth", False, 1),
    "moon.fill": ("moon", True, 1),
    "power": ("power", False, 1),
    "rectangle.portrait.and.arrow.right": ("sign-out", False, 1),
    "lightbulb": ("lightbulb", False, 1),
    "person.2": ("users", False, 1),
    "tag": ("tag", False, 1),
    "textformat": ("text-aa", False, 1),
    "trash": (TRASH, False, 1),
    "waveform": ("waveform", False, 1),
    "xmark.circle.fill": ("x-circle", True, 1),
    "character.cursor.ibeam": (TYPING, False, 1),
    "square.stack": ("stack", False, 1),
    "calendar": ("calendar-blank", False, 1),
    "tray": (TRAY, False, 1.08),
    "xmark": (XMARK, False, 1),
    "mic.fill": ("microphone", True, 0.92),
    "star.fill": ("star", True, 1),
    "lightbulb.fill": ("lightbulb", True, 1),
    "person.2.fill": ("users", True, 1),
    "music.note.list": (MUSIC_LIST, False, 1.02),
    "music.note": (MUSIC_NOTE, False, 1),
    "music.mic": ("microphone-stage", False, 0.97),
    "infinity": ("infinity", False, 1.1),
    "laptopcomputer": (LAPTOP, False, 1),
    "person.crop.circle.badge.plus": ("user-circle-plus", False, 1.07),
    "plus.circle": ("plus-circle", False, 1),
    "quote.bubble": (QUOTE_BUBBLE, False, 1.05),
    "repeat": ("repeat", False, 1),
    "repeat.1": ("repeat-once", False, 1),
    "shuffle": ("shuffle", False, 1.07),
    "text.badge.plus": ("list-plus", False, 1),
    "text.line.first.and.arrowtriangle.forward": (queue(True), False, 1),
    "text.line.last.and.arrowtriangle.forward": (queue(False), False, 1),
    "house": (HOUSE, False, 1.1),
    "person": (PERSON, False, 0.95),
    "person.fill": ("user", True, 0.91),
    "paintpalette": ("palette", False, 1),
    "eyedropper": ("eyedropper", False, 1),
    "iphone": ("device-mobile", False, 1),
    "arrow.clockwise": ("arrow-clockwise", False, 1),
    "folder": ("folder", False, 1.09),
    "envelope": ("envelope-simple", False, 1),
    "book": (BOOK, False, 1),
    "square.and.pencil": (SQUARE_AND_PENCIL, False, 0.95),
    "chevron.up": (CHEVRONS["up"], False, 1),
    "bold": (BOLD, False, 0.8),
    "italic": ("text-italic", False, 0.8),
    "underline": ("text-underline", False, 0.92),
    "strikethrough": ("text-strikethrough", False, 0.86),
    "checkmark.circle.fill": ("check-circle", True, 1),
    "gear": ("gear-fine", False, 1.04),
    "gearshape": ("gear", False, 1),
    "radio": ("radio", False, 1),
    "arrowshape.turn.up.left": ("arrow-bend-up-left", False, 1),
    "paperplane": ("paper-plane-tilt", False, 1),
    "line.3.horizontal.decrease": ("funnel-simple", False, 1),
    "text.alignleft": (text_lines((1, 0.592, 1, 0.592), "left"), False, 1),
    "text.aligncenter": (text_lines((1, 0.592, 1, 0.592), "center"), False, 1),
    "text.alignright": (text_lines((1, 0.592, 1, 0.592), "right"), False, 1),
    "text.justify": (text_lines((1, 1, 1, 1), "left"), False, 1),
    "highlighter": ("pencil-simple", False, 1),
    "printer": ("printer", False, 1),
    "list.bullet": ([((38, y), (38.1, y), 1.45) for y in ROWS], False, 1),
    "tablecells": ("table", False, 1),
    "gauge": ("gauge", False, 1),
    "link": ("link", False, 1),
    "pencil": ([pencil((44, 212), (208, 48), 2)], False, 1),
    "questionmark.circle": ("question", False, 1),
    "globe": ("globe", False, 1),
    "safari": ("compass", False, 1),
    "paintbrush": ("paint-brush", False, 1),
    "doc": ("file", False, 1),
    "rectangle.stack": ("cards", False, 1),
    "list.bullet.indent": ("tree-view", False, 1),
    "checklist": ("list-checks", False, 1),
    "lightbulb": ("lightbulb", False, 1),
    "camera": ("camera", False, 1),
    "camera.fill": ("camera", True, 1),
    "video.fill": ("video-camera", True, 1),
    "cpu": ("cpu", False, 1),
    "cube": ("cube", False, 1),
    "internaldrive": ("hard-drive", False, 1),
    "memorychip": ("memory", False, 1),
    "eject.fill": ("eject", True, 1),
    "map": ("map-trifold", False, 1),
    "lock": (LOCK, False, 0.9),
    "person.2": ("users", False, 1),
    "hand.draw": ("hand-swipe-right", False, 1),
    "books.vertical": ("books", False, 1.17),
    "dot.radiowaves.left.and.right": (WAVES, False, 1.02),
    "mic": ("microphone", False, 0.92),
    "photo.fill": ("image", True, 1.09),
    "pin.fill": ("push-pin", True, 1),
}


# Symbol: the filled icon of its other variant, which is as wide as the symbol.
FILLED = {
    "1.circle": "number-circle-one",
    "2.circle": "number-circle-two",
    "archivebox": "archive",
    "book": "book-open",
    "bookmark": "bookmark-simple",
    "books.vertical": "books",
    "bubble.left": "chat-circle",
    "clock": "clock",
    "doc": "file",
    "doc.on.doc": "files",
    "envelope": "envelope-simple",
    "exclamationmark.triangle": "warning",
    "flag": "flag",
    "folder": "folder",
    "gearshape": "gear",
    "hand.tap": "hand-tap",
    "info.circle": "info",
    "keyboard": "keyboard",
    "lock": "lock",
    "map": "map-trifold",
    "paintbrush": "paint-brush",
    "paintpalette": "palette",
    "paperplane": "paper-plane-tilt",
    "person.crop.circle": "user-circle",
    "printer": "printer",
    "questionmark.circle": "question",
    "radio": "radio",
    "rectangle.stack": "cards",
    "safari": "compass",
    "square.grid.2x2": "squares-four",
    "square.on.square": "copy",
    "square.stack": "stack",
    "tag": "tag",
    "trash": "trash",
}


# Lines that complete a symbol, in its second level: hierarchical rendering lightens them.
SECONDARY = {
    "highlighter": [((33.6, 227), (222.4, 227))],
    "list.bullet": [((82, y), (221.5, y), 0.95) for y in ROWS],
    "list.dash": [((92, y), (221.5, y), 0.95) for y in ROWS],
    "list.number": [((90, y), (221.5, y), 0.95) for y in ROWS],
}
# The size and the offset of the icons that leave room for those lines, and of the stars, whose middle is that
# of the circle through their points.
PLACED = {"highlighter": (0.9, -0.8, -1.1), "star": (1, 0, -5.3), "star.fill": (1, 0, -5.3), "text.badge.plus": (1, 0, -21)}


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


def line(corners, width):
    """The outline of a line of two or three corners, with round ends, and round outside the middle one. A number
    at its end makes it heavier, or is the radius of a ring after its center. A function draws its own."""
    if callable(corners):
        return corners(width)
    if len(corners) == 2 and not isinstance(corners[1], tuple):
        return ring(*corners, width)
    if not isinstance(corners[-1], tuple):
        corners, width = corners[:-1], width * corners[-1]
    half = width / 2

    def normal(p, q):
        length = math.dist(p, q)
        return (q[1] - p[1]) / length * half, (p[0] - q[0]) / length * half

    if len(corners) == 3:
        a, b, c = corners
        if (b[0] - a[0]) * (c[1] - b[1]) > (b[1] - a[1]) * (c[0] - b[0]):
            a, c = c, a
        (ux, uy), (vx, vy) = normal(a, b), normal(b, c)
        # Where the inner sides meet.
        scale = half * half * 2 / ((ux + vx) ** 2 + (uy + vy) ** 2)
        middle = [("L", (b[0] + (ux + vx) * scale, b[1] + (uy + vy) * scale))]
        corner = [("L", (b[0] - vx, b[1] - vy)), ("A", (b[0] - ux, b[1] - uy))]
    else:
        a, c = corners
        ux, uy = vx, vy = normal(a, c)
        middle = corner = []
    path = [
        ("M", (a[0] + ux, a[1] + uy)), *middle, ("L", (c[0] + vx, c[1] + vy)), ("A", (c[0] - vx, c[1] - vy)),
        *corner, ("L", (a[0] - ux, a[1] - uy)), ("A", (a[0] + ux, a[1] + uy)), ("Z", ()),
    ]
    result = []
    x = y = 0
    for command, values in path:
        if command == "A":
            result += [("C", curve) for curve in arc_to_cubics(x, y, half, half, 0, False, True, *values)]
        else:
            result.append((command, values))
        if values:
            x, y = values
    return result


def ring(center, radius, width):
    x, y = center
    result = []
    for r, sweep in ((radius + width / 2, True), (radius - width / 2, False)):
        result.append(("M", (x - r, y)))
        for start, end in ((x - r, x + r), (x + r, x - r)):
            result += [("C", curve) for curve in arc_to_cubics(start, y, r, r, 0, False, sweep, end, y)]
        result.append(("Z", ()))
    return result


def subpaths(path):
    result = []
    for command in path:
        if command[0] == "M":
            result.append([])
        result[-1].append(command)
    return result


def between(light, bold, amount):
    """The outline between two of the same structure, or None."""
    # Two weights can have the same parts in another order.
    parts = subpaths(bold)
    ordered = []
    for part in subpaths(light):
        left, top, right, bottom = bounds(part)

        def distance(other):
            box = bounds(other)
            return math.dist((left + right, top + bottom), (box[0] + box[2], box[1] + box[3]))

        same = [other for other in parts if [command for command, _ in other] == [command for command, _ in part]]
        if not same:
            return None
        nearest = min(same, key=distance)
        parts.remove(nearest)
        ordered += nearest
    if parts:
        return None
    bold = ordered
    # Nor do their outlines have to begin at the same corner.
    if any(abs(a - b) > MOVES for (_, first), (_, second) in zip(light, bold) for a, b in zip(first, second)):
        return None
    return [
        (command, tuple(a + (b - a) * amount for a, b in zip(first, second)))
        for (command, first), (_, second) in zip(light, bold)
    ]


def variant(paths, weight, scale, size, room):
    left, top, right, bottom = bounds([command for path in paths for command in path])
    unit = UNIT * size * SCALES[scale]
    room_x, room_y = (value * SCALES[scale] for value in room)
    number = lambda value: f"{round(value, 4) + 0:g}"
    # The archive's y points up from the outline's bottom-left corner.
    data = [
        " ".join(
            command + " ".join(
                number((value - left) * unit + room_x if index % 2 == 0 else (bottom - value) * unit + room_y)
                for index, value in enumerate(values)
            )
            for command, values in path
        )
        for path in paths
    ]
    width, height = round((right - left) * unit + 2 * room_x, 4), round((bottom - top) * unit + 2 * room_y, 4)
    return {
        "weight": weight,
        "scale": scale,
        "contentSize": [width, height],
        "alignmentRect": [0, 0, width, height],
        # Icons are centered on the capitals beside them.
        "baselineOffset": round((bottom - 128) * unit + room_y - CAP_CENTER, 4),
        "layers": [
            {"path": path, "operation": "fill", "fillRule": "nonZero", **({"level": level} if level else {})}
            for level, path in enumerate(data)
        ],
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

    uneven = set()
    widths = {}
    symbols = {**SYMBOLS, **{f"{name}.fill": (icon, True, None) for name, icon in FILLED.items()}}
    for name, (icon, filled, size) in symbols.items():
        if size is None:
            left, _, right, _ = bounds(outline(icon, "fill"))
            size = widths[name.removesuffix(".fill")] / (right - left)
        if filled:
            drawn = {"regular": outline(icon, "fill" if filled is True else filled)}
        elif isinstance(icon, str):
            drawn = {style: outline(icon, style) for style in DRAWN}

        place, move_x, move_y = PLACED.get(name, (1, 0, 0))

        def lined(lines, weight, width):
            width *= LINE_STROKES[weight]
            return [command for corners in lines for command in line(corners, width)]

        def weighted(weight, scale):
            width = STROKES[weight] * SCALE_STROKES[scale] / size
            second = [lined(SECONDARY[name], weight, width)] if name in SECONDARY else []
            return [
                [
                    (command, tuple(value * place + (move_y if index % 2 else move_x) for index, value in enumerate(values)))
                    for command, values in main_path(weight, width / place)
                ],
                *second,
            ]

        def main_path(weight, width):
            if filled:
                return drawn["regular"]
            if not isinstance(icon, str):
                return lined(icon, weight, width)
            width = min(max(width, DRAWN["light"]), DRAWN["bold"])
            lower, upper = ("light", "regular") if width < DRAWN["regular"] else ("regular", "bold")
            amount = (width - DRAWN[lower]) / (DRAWN[upper] - DRAWN[lower])
            path = between(drawn[lower], drawn[upper], amount)
            if not path:
                uneven.add(name)
                path = drawn[min(DRAWN, key=lambda style: abs(DRAWN[style] - width))]
            return path

        if name in FILLED:
            left, _, right, _ = bounds(main_path("regular", STROKES["regular"] / size))
            widths[name] = (right - left) * size
        symbol = {
            "name": name,
            "source": f"Phosphor Icons, {icon}" if isinstance(icon, str) else "Morphglass",
            "variants": [
                variant(weighted(weight, scale), weight, scale, size, ROOMS.get(name, ROOM))
                for weight in (["regular"] if filled else STROKES)
                for scale in SCALES
            ],
        }
        (arguments.output / f"{name}.json").write_text(json.dumps(symbol, separators=(",", ":")) + "\n")
    # The bundle only has what its catalog names.
    path = arguments.output.parent / "System.json"
    catalog = json.loads(path.read_text())
    for name in sorted(set(symbols) - set(catalog["symbols"])):
        bisect.insort(catalog["symbols"], name)
    path.write_text(json.dumps(catalog, indent=2) + "\n")
    print(f"{len(symbols)} symbols; {len(uneven)} without intermediate weights: {', '.join(sorted(uneven))}")


if __name__ == "__main__":
    main()
