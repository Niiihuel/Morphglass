#!/usr/bin/env python3
# Created by niihuel on 2026/12/25.
# Copyright (c) 2026 ktiays. All rights reserved.
"""Draws KitGallery's wallpapers (KitGallery/Resources/KitGallery/Wallpapers) with rsvg-convert and ImageMagick.

The gallery shows glass and materials over them, so they mix sharp edges with soft gradients.
"""
import math
import pathlib
import subprocess

OUTPUT = pathlib.Path(__file__).resolve().parents[2] / "KitGallery/Resources/KitGallery/Wallpapers"
WIDTH, HEIGHT = 2400, 1800


def gradient(name, top, bottom, x2=0, y2=1):
    return (f'<linearGradient id="{name}" x1="0" y1="0" x2="{x2}" y2="{y2}">'
            f'<stop offset="0" stop-color="{top}"/><stop offset="1" stop-color="{bottom}"/></linearGradient>')


SHADOW = ('<filter id="shadow" x="-20%" y="-20%" width="140%" height="140%">'
          '<feDropShadow dx="0" dy="-14" stdDeviation="34" flood-color="#001028" flood-opacity="0.28"/></filter>')


def document(definitions, shapes):
    return (f'<svg xmlns="http://www.w3.org/2000/svg" width="{WIDTH}" height="{HEIGHT}">'
            f'<defs>{SHADOW}{"".join(definitions)}</defs>{"".join(shapes)}</svg>')


def waves(sky, bands):
    definitions = [gradient("sky", *sky)]
    shapes = ['<rect width="100%" height="100%" fill="url(#sky)"/>']
    for index, (top, bottom) in enumerate(bands):
        definitions.append(gradient(f"band{index}", top, bottom))
        base = HEIGHT * (0.26 + 0.155 * index)
        crest = 150 - 12 * index
        points = [
            (x, base + crest * math.sin(x / WIDTH * math.tau * (0.85 + 0.09 * index) + 1.9 * index)
             + crest * 0.35 * math.sin(x / WIDTH * math.tau * 1.9 + index))
            for x in range(-60, WIDTH + 61, 20)
        ]
        line = " ".join(f"{x},{y:.1f}" for x, y in points)
        shapes.append(f'<polygon points="{line} {WIDTH + 60},{HEIGHT + 60} -60,{HEIGHT + 60}" '
                      f'fill="url(#band{index})" filter="url(#shadow)"/>')
    return document(definitions, shapes)


def circles(background, discs):
    definitions = [gradient("sky", *background, 1, 1)]
    shapes = ['<rect width="100%" height="100%" fill="url(#sky)"/>']
    for index, (x, y, radius, top, bottom) in enumerate(discs):
        definitions.append(gradient(f"disc{index}", top, bottom, 0.6, 1))
        shapes.append(f'<circle cx="{x * WIDTH:.0f}" cy="{y * HEIGHT:.0f}" r="{radius * HEIGHT:.0f}" '
                      f'fill="url(#disc{index})" filter="url(#shadow)"/>')
    return document(definitions, shapes)


def folds(background, bands):
    definitions = [gradient("sky", *background, 1, 1)]
    shapes = ['<rect width="100%" height="100%" fill="url(#sky)"/>']
    for index, (left, top, bottom) in enumerate(bands):
        definitions.append(gradient(f"fold{index}", top, bottom, 1, 0.5))
        x = left * WIDTH
        shapes.append(f'<path d="M{x:.0f} -80 C{x + 520:.0f} {HEIGHT * 0.32:.0f} {x - 620:.0f} {HEIGHT * 0.66:.0f} '
                      f'{x + 60:.0f} {HEIGHT + 80} H{WIDTH + 200} V-80 Z" fill="url(#fold{index})" '
                      f'filter="url(#shadow)"/>')
    return document(definitions, shapes)


PLACES = [(0.16, 0.24, 0.42), (0.80, 0.16, 0.34), (0.55, 0.62, 0.46), (0.10, 0.92, 0.36), (0.93, 0.80, 0.33),
          (0.42, 0.20, 0.15), (0.70, 0.93, 0.13)]


def discs(colors):
    return [(*place, *color) for place, color in zip(PLACES, colors)]


WALLPAPERS = {
    "waves_light": waves(("#d8f4f7", "#8fd6e2"), [
        ("#8edce6", "#5fbfd3"), ("#5cc3d6", "#38a0bf"), ("#37a3c0", "#1f7fa6"), ("#1f82a5", "#155f88"), ("#176488", "#0d4468")]),
    "waves_dark": waves(("#0d2036", "#123352"), [
        ("#17466b", "#123a5b"), ("#125074", "#0e3a5a"), ("#0f4263", "#0a2c47"), ("#0b304c", "#072037"), ("#082339", "#041424")]),
    "circles_blue_light": circles(("#e6f3ff", "#b7d8fb"), discs([
        ("#8cc4ff", "#4b95f3"), ("#c9e6ff", "#86bdf8"), ("#5aa9ff", "#1f6fe0"), ("#a5e3f5", "#4fb6dd"),
        ("#3f83f0", "#1f4fc4"), ("#ffffff", "#cfe6ff"), ("#bff0ff", "#6fcbe8")])),
    "circles_blue_dark": circles(("#050b2c", "#0a1a52"), discs([
        ("#1c3f9e", "#0f2468"), ("#14306f", "#0a1b4a"), ("#2a5bd7", "#12318c"), ("#0f5277", "#083250"),
        ("#3a3fc0", "#1d1f73"), ("#6d9bff", "#3563d6"), ("#2f93b8", "#155a78")])),
    "circles_pink_light": circles(("#fff0f5", "#f9cfde"), discs([
        ("#ffb3cd", "#f5759f"), ("#ffd9c7", "#ffa98a"), ("#ff8fb4", "#e4487f"), ("#ffd1ea", "#f093c8"),
        ("#ff9a76", "#ef6350"), ("#ffffff", "#ffdbe8"), ("#ffe0b8", "#ffb877")])),
    "circles_pink_dark": circles(("#26061a", "#4a0f2e"), discs([
        ("#8a1f4f", "#561034"), ("#7a2f22", "#4b1a16"), ("#c1346c", "#7a1743"), ("#6b1f58", "#421038"),
        ("#a8402f", "#6a2119"), ("#ff8fb3", "#cc4a78"), ("#d98343", "#8f4a22")])),
    "mini_purple_light": folds(("#f1e4ff", "#d7bdf7"), [
        (0.10, "#cfaef5", "#b184ea"), (0.28, "#b488ee", "#925fdb"), (0.46, "#9c66df", "#7541c4"),
        (0.64, "#8a4fd0", "#5c2fa6"), (0.82, "#7440b8", "#441f86")]),
    "mini_purple_dark": folds(("#150a26", "#241041"), [
        (0.10, "#321a57", "#251244"), (0.28, "#43226f", "#2c1550"), (0.46, "#532b87", "#351a60"),
        (0.64, "#432270", "#28124a"), (0.82, "#2f184f", "#190b30")]),
}

if __name__ == "__main__":
    OUTPUT.mkdir(parents=True, exist_ok=True)
    for name, svg in WALLPAPERS.items():
        png = subprocess.run(["rsvg-convert"], input=svg.encode(), capture_output=True, check=True).stdout
        subprocess.run(["magick", "png:-", "-strip", "-quality", "88", str(OUTPUT / f"{name}.jpg")], input=png, check=True)
