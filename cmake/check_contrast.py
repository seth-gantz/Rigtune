#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Check the colour contrast of DESIGN.md §9.1 and §17 in both themes.

Reads the colour tokens from app/ui/Theme.qml and the application palette
from app/ui/Main.qml, and checks each pair the design relies on against
WCAG 2.1: 4.5:1 for text (1.4.3), 3:1 for the graphics and outlines a user
needs to see a control or a value (1.4.11). A few colours are literals in
QML rather than tokens; they are checked here too, and the check fails if
the literal is no longer in its file, so this list cannot drift.

Usage: check_contrast.py [source root]   (default: this file's ../)
Exit status 1 when a pair is below its minimum.
"""

import pathlib
import re
import sys

TEXT = 4.5      # WCAG 1.4.3, normal-size text
GRAPHIC = 3.0   # WCAG 1.4.11, user-interface components and graphics

# The light theme's trace colours that are under 3:1 on white, by design
# (DESIGN.md §9.2): names, the readout and the values table carry identity.
LIGHT_TRACE_EXCEPTIONS = {"orange", "aqua", "yellow", "magenta"}


def luminance(hex_colour):
    rgb = [int(hex_colour[i:i + 2], 16) / 255 for i in (1, 3, 5)]
    lin = [c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4 for c in rgb]
    return 0.2126 * lin[0] + 0.7152 * lin[1] + 0.0722 * lin[2]


def contrast(a, b):
    la, lb = sorted((luminance(a), luminance(b)), reverse=True)
    return (la + 0.05) / (lb + 0.05)


def read_tokens(text, prefix):
    """name -> (dark, light) for `name: <prefix>dark ? "#a" : "#b"` and `name: "#a"`."""
    tokens = {}
    pair = re.compile(r'(\w+):\s*' + re.escape(prefix) + r'dark\s*\?\s*"(#[0-9a-fA-F]{6})"\s*:\s*"(#[0-9a-fA-F]{6})"')
    single = re.compile(r'property color (\w+):\s*"(#[0-9a-fA-F]{6})"')
    for match in pair.finditer(text):
        tokens[match.group(1)] = (match.group(2).lower(), match.group(3).lower())
    for match in single.finditer(text):
        tokens[match.group(1)] = (match.group(2).lower(), match.group(2).lower())
    return tokens


def read_traces(text):
    match = re.search(r'traceColors:\s*dark\s*\?\s*\[([^\]]*)\]\s*:\s*\[([^\]]*)\]', text, re.S)
    names = re.search(r'traceColorNames:\s*\[([^\]]*)\]', text).group(1)
    dark, light = (re.findall(r'#[0-9a-fA-F]{6}', group) for group in match.groups())
    return [n.strip().strip('"') for n in names.split(",")], dark, light


def main():
    # "≥" and the theme names are not in Windows' console code page; CTest
    # reads a pipe, where Python would use that code page and fail
    sys.stdout.reconfigure(encoding="utf-8")
    sys.stderr.reconfigure(encoding="utf-8")
    root = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else pathlib.Path(__file__).resolve().parent.parent
    theme_text = (root / "app/ui/Theme.qml").read_text(encoding="utf-8")
    main_text = (root / "app/ui/Main.qml").read_text(encoding="utf-8")
    theme = read_tokens(theme_text, "")
    palette = read_tokens(main_text, "Theme.")
    names, dark_traces, light_traces = read_traces(theme_text)

    failures = []
    rows = []

    def check(what, foreground, background, minimum, why, theme_index=None):
        for index, mode in enumerate(("dark", "light")):
            if theme_index is not None and index != theme_index:
                continue
            fg = foreground[index] if isinstance(foreground, tuple) else foreground
            bg = background[index] if isinstance(background, tuple) else background
            ratio = contrast(fg, bg)
            ok = ratio >= minimum - 1e-9
            rows.append((mode, what, fg, bg, ratio, minimum, why, ok))
            if not ok:
                failures.append(rows[-1])

    def literal(path, value):
        if value not in (root / path).read_text(encoding="utf-8"):
            print(f"check_contrast: {value} is no longer in {path}; update this script's list", file=sys.stderr)
            sys.exit(1)
        return value

    surfaces = ["window", "panel", "chartSurface", "field"]
    for token in ("textPrimary", "textSecondary"):
        for surface in surfaces:
            check(f"{token} on {surface}", theme[token], theme[surface], TEXT, "text")
    for token in ("warningText", "criticalText", "good", "accent"):
        for surface in ("window", "panel", "chartSurface"):
            check(f"{token} on {surface}", theme[token], theme[surface], TEXT, "status text, links")
    check("axis on chartSurface", theme["axis"], theme["chartSurface"], GRAPHIC, "axis lines, plot frames")
    for surface in ("window", "panel", "chartSurface"):
        check(f"fieldOutline on {surface}", theme["fieldOutline"], theme[surface], GRAPHIC,
              "the outline of fields and boxes (D60)")
    for surface in surfaces:
        check(f"accent on {surface}", theme["accent"], theme[surface], GRAPHIC, "the focus ring (§17.1)")
    for surface in ("panel", "chartSurface"):
        check(f"critical on {surface}", theme["critical"], theme[surface], GRAPHIC, "clip and error icons")
        check(f"good on {surface}", theme["good"], theme[surface], GRAPHIC, "the quality dot, the pulse")
    check("highlightedText on accent", palette["highlightedText"], theme["accent"], TEXT,
          "selected items, primary buttons")
    check("buttonText on button", palette["buttonText"] if "buttonText" in palette else theme["textPrimary"],
          palette["button"], TEXT, "buttons")
    signal_text = literal("app/ui/workspace/SignalGroup.qml", '"#1a1a1a"').strip('"')
    check("signal text on warning", signal_text, theme["warning"], TEXT, "the playing signal group")
    clip = literal("app/ui/controls/LevelMeter.qml", '"#c62828"').strip('"')
    check("CLIP label", "#ffffff", clip, TEXT, "white on the clip red")

    for name, colour in zip(names, dark_traces):
        check(f"trace {name} on chartSurface", colour.lower(), theme["chartSurface"], GRAPHIC, "§9.2", 0)
    for name, colour in zip(names, light_traces):
        ratio = contrast(colour.lower(), theme["chartSurface"][1])
        if name in LIGHT_TRACE_EXCEPTIONS:
            rows.append(("light", f"trace {name} on chartSurface", colour.lower(), theme["chartSurface"][1], ratio,
                         0.0, "§9.2 exception", True))
        else:
            check(f"trace {name} on chartSurface", colour.lower(), theme["chartSurface"], GRAPHIC, "§9.2", 1)

    for mode, what, fg, bg, ratio, minimum, why, ok in rows:
        mark = "ok  " if ok else "FAIL"
        need = f"≥ {minimum:g}, " if minimum else ""
        print(f"{mark} {mode:5} {what:34} {fg} on {bg}  {ratio:5.2f}:1  ({need}{why})")
    if failures:
        print(f"\n{len(failures)} pair(s) below their minimum", file=sys.stderr)
        return 1
    print(f"\nall {len(rows)} pairs meet their minimum")
    return 0


if __name__ == "__main__":
    sys.exit(main())
