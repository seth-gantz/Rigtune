#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""The branding check every package goes through (PLAN.md Phase 5, D82).

    check_branding.py [--require TEXT]... PATH...

Each PATH is a folder (searched through), a .zip (searched member by member)
or any other file. Everything is read as bytes, binaries included:

* The original project's name ("Open Sound Meter", "OpenSoundMeter", any
  case, with or without a space, "_" or "-") may appear only inside one of
  the ALLOWED strings below, in UTF-8 or UTF-16LE (Qt and the compiled QML
  keep strings in UTF-16). A file whose name has it fails too.
* None of the original project's images (old-images.txt) may be there,
  whole or embedded.
* Each --require TEXT must be in at least one file (the ASIO trademark
  sentence in the Windows packages).

Exits 1 and lists every finding when one fails. Standard library only.
"""

import argparse
import hashlib
import os
import pathlib
import re
import sys
import zipfile

HERE = pathlib.Path(__file__).resolve().parent

# (text, whole): where the name may appear. A "whole" string must be a
# string of its own in the binary (NUL or the file's edge on both sides):
# the bare name is allowed only as the engine's remote API identifier, not
# inside some longer text.
ALLOWED = [
    # About's attribution (DESIGN.md §16.1)
    ("Based on Open Sound Meter by Pavel Smokotnin", False),
    # naming the .osm file format (D15): the banner after opening one
    ("Opened an Open Sound Meter 1.5 file.", False),
    # the remote API's wire identifier, which OSM's clients expect (D23)
    ("Open Sound Meter", True),
]

LETTERS = "open sound meter"


def name_pattern(utf16):
    """The name as a case-insensitive regex over bytes."""
    def one_of(characters):
        encoding = "utf-16-le" if utf16 else "ascii"
        return b"(?:" + b"|".join(re.escape(c.encode(encoding)) for c in characters) + b")"

    words = [b"".join(one_of(c.lower() + c.upper()) for c in word) for word in LETTERS.split()]
    return re.compile((one_of(" _-") + b"?").join(words))


PATTERNS = {"UTF-8": name_pattern(False), "UTF-16LE": name_pattern(True)}
ENCODINGS = {"UTF-8": "utf-8", "UTF-16LE": "utf-16-le"}


def allowed_spans(data, encoding):
    """The byte ranges inside which the name is allowed."""
    spans = []
    nul = b"\x00" if encoding == "UTF-8" else b"\x00\x00"
    for text, whole in ALLOWED:
        needle = text.encode(ENCODINGS[encoding])
        start = data.find(needle)
        while start >= 0:
            end = start + len(needle)
            if not whole or ((start == 0 or data[start - len(nul):start] == nul)
                             and (end == len(data) or data[end:end + len(nul)] == nul)):
                spans.append((start, end))
            start = data.find(needle, start + 1)
    return spans


def context(data, start, end, encoding):
    width = 60 if encoding == "UTF-8" else 120
    piece = data[max(0, start - width):end + width]
    text = piece.decode(ENCODINGS[encoding], errors="replace")
    return "".join(c if c.isprintable() else "·" for c in text)


def load_images():
    images = []
    for line in (HERE / "old-images.txt").read_text().splitlines():
        if line.startswith("#") or not line.strip():
            continue
        digest, probe, path = line.split(maxsplit=2)
        images.append((digest, bytes.fromhex(probe), path))
    return images


class Check:
    def __init__(self, required):
        self.images = load_images()
        self.required = {text: False for text in required}
        self.findings = []
        self.files = 0

    def scan(self, label, data):
        self.files += 1
        for encoding, pattern in PATTERNS.items():
            spans = None
            for match in pattern.finditer(data):
                if spans is None:
                    spans = allowed_spans(data, encoding)
                if not any(s <= match.start() and match.end() <= e for s, e in spans):
                    self.findings.append(f"{label}: {encoding} at {match.start()}: "
                                         f"…{context(data, match.start(), match.end(), encoding)}…")
        digest = hashlib.sha256(data).hexdigest()
        for image_digest, probe, path in self.images:
            if digest == image_digest:
                self.findings.append(f"{label}: is the original project's {path}")
            elif probe in data:
                self.findings.append(f"{label}: contains the original project's {path}")
        for text, found in self.required.items():
            if not found and any(text.encode(e) in data for e in ENCODINGS.values()):
                self.required[text] = True

    def name(self, label):
        if PATTERNS["UTF-8"].search(label.encode()):
            self.findings.append(f"{label}: the file's name has the original project's name")

    def path(self, path):
        if not path.is_dir():
            self.file(path)
            return
        # never into a link (the disk image's link to /Applications)
        for folder, subfolders, files in os.walk(path):
            subfolders.sort()
            for name in subfolders:
                self.name(os.path.join(folder, name))
            for name in sorted(files):
                child = pathlib.Path(folder, name)
                if child.is_symlink() or not child.is_file():
                    self.name(str(child))
                else:
                    self.file(child)

    def file(self, path):
        self.name(str(path))
        if path.suffix.lower() == ".zip":
            with zipfile.ZipFile(path) as archive:
                for member in archive.infolist():
                    if member.is_dir():
                        continue
                    label = f"{path}!{member.filename}"
                    self.name(label)
                    self.scan(label, archive.read(member))
        self.scan(str(path), path.read_bytes())


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--require", action="append", default=[], metavar="TEXT",
                        help="text that must be in at least one file")
    parser.add_argument("paths", nargs="+", type=pathlib.Path)
    args = parser.parse_args()

    check = Check(args.require)
    for path in args.paths:
        if not path.exists():
            parser.error(f"{path} does not exist")
        check.path(path)
    for text, found in check.required.items():
        if not found:
            check.findings.append(f"nowhere: {text!r}, which this package must contain")

    if check.findings:
        print(f"Branding check failed ({check.files} files):")
        for finding in check.findings:
            print(f"  {finding}")
        return 1
    print(f"Branding check passed: {check.files} files, "
          f"{len(check.images)} images, {len(check.required)} required texts.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
