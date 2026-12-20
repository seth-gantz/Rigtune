#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Screenshots of every chart-gallery page, in both themes, at each scale
# (docs/PLAN.md §2.5):
#
#   tools/chart-gallery/screenshots.sh <chart-gallery> <output dir> [scale...]
#
# Scales default to 1 and 2. Files are named <page>-<theme>-<scale>.png. The
# live pages (level, spectrogram, stress) wait 8 s for the measurements to
# fill. On Linux without a display, run the script under xvfb-run with a
# screen large enough for the largest scale:
#
#   xvfb-run -a -s "-screen 0 2800x1800x24" tools/chart-gallery/screenshots.sh ...
#
# Exits non-zero if any screenshot failed; the others are still taken.

set -uo pipefail

if [ $# -lt 2 ]; then
    echo "usage: $0 <chart-gallery> <output dir> [scale...]" >&2
    exit 2
fi
gallery=$1
out=$2
shift 2
scales=("$@")
if [ ${#scales[@]} -eq 0 ]; then
    scales=(1 2)
fi

# the pages of app/ui/gallery/Gallery.qml
pages=(tf groupdelay rta impulse step table level spectrogram stress)
live=" level spectrogram stress "

mkdir -p "$out"
failed=0
for scale in "${scales[@]}"; do
    for theme in dark light; do
        for page in "${pages[@]}"; do
            delay=1500
            if [[ $live == *" $page "* ]]; then
                delay=8000
            fi
            file="$out/$page-$theme-$scale.png"
            if "$gallery" --page "$page" --theme "$theme" --scale "$scale" \
                    --screenshot "$file" --delay "$delay" >/dev/null 2>&1 && [ -s "$file" ]; then
                echo "saved $file"
            else
                echo "FAILED $file" >&2
                failed=1
            fi
        done
    done
done
exit $failed
