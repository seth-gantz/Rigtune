#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
#
# fetch_tool.sh <file> <folder>: downloads <file> from its URL in
# tools.sha256 into <folder>, unless it is there already, and fails unless
# its SHA-256 is the one listed. Prints the file's path.
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
name="$1"
folder="$2"
line="$(grep -v '^#' "$here/tools.sha256" | awk -v n="$name" '$2 == n')"
if [ -z "$line" ]; then
    echo "fetch_tool.sh: $name is not in tools.sha256" >&2
    exit 1
fi
read -r sha file url <<<"$line"
mkdir -p "$folder"
path="$folder/$file"
if [ ! -f "$path" ]; then
    curl -sSfL --retry 4 -o "$path.part" "$url"
    mv "$path.part" "$path"
fi
if ! echo "$sha  $path" | sha256sum -c --quiet - >&2; then
    echo "fetch_tool.sh: $file does not have the SHA-256 in tools.sha256; it was not run" >&2
    rm -f "$path"
    exit 1
fi
chmod +x "$path"
echo "$path"
