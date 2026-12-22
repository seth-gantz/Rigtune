#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Render rigtune.svg into the icon files the packages use.

    python3 packaging/icons/make_icons.py <build>/tools/icon-render/icon-render

writes, next to this script:

* png/rigtune-<size>.png, 16 to 512 px: the window icon, About, and the
  Linux hicolor theme;
* rigtune.ico: Windows, 16 to 256 px, PNG entries (Windows Vista and later);
* rigtune.icns: macOS, 16 to 1024 px, PNG entries, as iconutil writes them.

The outputs are committed, so building needs neither this script nor the
renderer; run it again after changing the SVG. It uses only the standard
library: ICO and ICNS are simple containers of PNG files.
"""

import os
import shutil
import struct
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
SVG = os.path.join(HERE, "rigtune.svg")
PNG_SIZES = [16, 24, 32, 48, 64, 128, 256, 512]
ICO_SIZES = [16, 24, 32, 48, 64, 128, 256]
# iconutil's types for an .iconset: (type, pixels)
ICNS_TYPES = [
    (b"icp4", 16), (b"ic11", 32),     # 16 and 16@2x
    (b"icp5", 32), (b"ic12", 64),     # 32 and 32@2x
    (b"ic07", 128), (b"ic13", 256),   # 128 and 128@2x
    (b"ic08", 256), (b"ic14", 512),   # 256 and 256@2x
    (b"ic09", 512), (b"ic10", 1024),  # 512 and 512@2x
]


def render(renderer, sizes, folder):
    args = [renderer, SVG] + [f"{size}:{os.path.join(folder, f'{size}.png')}" for size in sizes]
    env = dict(os.environ, QT_QPA_PLATFORM="offscreen")
    subprocess.run(args, check=True, env=env)
    pngs = {}
    for size in sizes:
        with open(os.path.join(folder, f"{size}.png"), "rb") as f:
            pngs[size] = f.read()
    return pngs


def ico(pngs):
    header = struct.pack("<HHH", 0, 1, len(ICO_SIZES))
    offset = len(header) + 16 * len(ICO_SIZES)
    entries, data = b"", b""
    for size in ICO_SIZES:
        png = pngs[size]
        side = 0 if size == 256 else size    # 0 means 256
        entries += struct.pack("<BBBBHHII", side, side, 0, 0, 1, 32, len(png), offset + len(data))
        data += png
    return header + entries + data


def icns(pngs):
    body = b"".join(kind + struct.pack(">I", 8 + len(pngs[size])) + pngs[size]
                    for kind, size in ICNS_TYPES)
    return b"icns" + struct.pack(">I", 8 + len(body)) + body


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    sizes = sorted(set(PNG_SIZES + ICO_SIZES + [size for _, size in ICNS_TYPES]))
    with tempfile.TemporaryDirectory() as folder:
        pngs = render(sys.argv[1], sizes, folder)
    out = os.path.join(HERE, "png")
    shutil.rmtree(out, ignore_errors=True)
    os.makedirs(out)
    for size in PNG_SIZES:
        with open(os.path.join(out, f"rigtune-{size}.png"), "wb") as f:
            f.write(pngs[size])
    with open(os.path.join(HERE, "rigtune.ico"), "wb") as f:
        f.write(ico(pngs))
    with open(os.path.join(HERE, "rigtune.icns"), "wb") as f:
        f.write(icns(pngs))


if __name__ == "__main__":
    main()
