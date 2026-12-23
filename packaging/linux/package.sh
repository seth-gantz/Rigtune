#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
#
# package.sh <build> <output>: the Linux AppImage (PLAN.md Phase 5).
#
#   <build>   a configured Release build, already built
#   <output>  the folder for RigTune-<version>-x86_64.AppImage
#
# Needs QT_ROOT_DIR (the Qt the build used). Runs on the oldest Ubuntu the
# package supports, as every library it bundles then works on newer ones.
# The tools come from tools.sha256 and are checked before they run.
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source_dir="$(cd "$here/../.." && pwd)"
build="$(cd "$1" && pwd)"
mkdir -p "$2"
output="$(cd "$2" && pwd)"
: "${QT_ROOT_DIR:?set QT_ROOT_DIR to the Qt the build used}"

work="$build/appimage"
rm -rf "$work"
mkdir -p "$work"
tools="${PACKAGING_TOOLS:-$work/tools}"
linuxdeploy="$("$here/../fetch_tool.sh" linuxdeploy-x86_64.AppImage "$tools")"
"$here/../fetch_tool.sh" linuxdeploy-plugin-qt-x86_64.AppImage "$tools" >/dev/null
appimagetool="$("$here/../fetch_tool.sh" appimagetool-x86_64.AppImage "$tools")"
# the start of the AppImage; appimagetool would otherwise download the
# runtime's "continuous" build
runtime="$("$here/../fetch_tool.sh" runtime-x86_64 "$tools")"
runtime_url="$(awk '$2 == "runtime-x86_64" {print $3}' "$here/../tools.sha256")"

# what the build was configured with
cache() { sed -n "s/^$1:[A-Z]*=//p" "$build/CMakeCache.txt"; }
name="$(cache APP_NAME)"
id="$(cache APP_ID)"
bundle_id="$(cache APP_BUNDLE_ID)"
linux_id="${bundle_id//-/_}"
version="$(sed -n 's/^CMAKE_PROJECT_VERSION:[A-Z]*=//p' "$build/CMakeCache.txt")"

appdir="$work/AppDir"
DESTDIR="$appdir" cmake --install "$build" --prefix /usr >/dev/null

# The AppImage tools run without FUSE (containers, CI runners).
export APPIMAGE_EXTRACT_AND_RUN=1
export PATH="$tools:$PATH"                       # linuxdeploy finds its Qt plugin on PATH
export QMAKE="$QT_ROOT_DIR/bin/qmake"
export LD_LIBRARY_PATH="$QT_ROOT_DIR/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export QML_SOURCES_PATHS="$source_dir/app/ui"    # the QML the app imports from
export EXTRA_QT_MODULES="svg"                    # the icons
# X11 only (XWayland on Wayland desktops), and no platform theme: the app
# draws its own theme and dialogs, and a bundled GTK breaks on other
# distributions (D81)
(cd "$work" && "$linuxdeploy" --appdir "$appdir" \
    --executable "$appdir/usr/bin/$id" \
    --desktop-file "$appdir/usr/share/applications/$linux_id.desktop" \
    --icon-file "$appdir/usr/share/icons/hicolor/256x256/apps/$linux_id.png" \
    --plugin qt)

# The Ubuntu libraries linuxdeploy bundled: each one's copyright file,
# and a list at the end of the notices (D79).
docs="$appdir/usr/share/doc/$id"
notices="$docs/THIRD-PARTY-NOTICES.txt"
mkdir -p "$docs/ubuntu"
{
    # shellcheck source=/dev/null
    printf '\n\nLibraries from Ubuntu %s\n' "$(. /etc/os-release && echo "$VERSION_ID")"
    printf -- '----------------------------------------------------------------\n\n'
    printf 'The AppImage contains these libraries from Ubuntu, unchanged. Each\n'
    printf "package's copyright and licence file is in ubuntu/ next to this file;\n"
    printf 'the source of each is at https://packages.ubuntu.com and on Launchpad.\n\n'
} >>"$notices"
qt_lib="$(readlink -f "$QT_ROOT_DIR/lib")"
for lib in "$appdir"/usr/lib/*.so*; do
    base="$(basename "$lib")"
    [ -e "$qt_lib/$base" ] && continue           # Qt's own: in the Qt section
    system="$(ldconfig -p | awk -v n="$base" '$1 == n {print $NF; exit}')"
    [ -n "$system" ] || { echo "package.sh: no system copy of $base" >&2; exit 1; }
    # Ubuntu 22.04's packages list their libraries under /lib, which is a
    # link to /usr/lib, so the resolved path is not found there: then the
    # path ldconfig gave. "|| true" keeps pipefail from ending the script
    # before that second try.
    package="$(dpkg -S "$(readlink -f "$system")" 2>/dev/null | head -1 | cut -d: -f1 || true)"
    [ -n "$package" ] || package="$(dpkg -S "$system" | head -1 | cut -d: -f1)"
    package_version="$(dpkg-query -W -f='${Version}' "$package")"
    source_package="$(dpkg-query -W -f='${source:Package}' "$package")"
    printf '  %-40s %s %s (source %s)\n' "$base" "$package" "$package_version" "$source_package" >>"$notices"
    cp "/usr/share/doc/$package/copyright" "$docs/ubuntu/$package.copyright"
done
{
    printf '\n\nThe AppImage runtime\n'
    printf -- '----------------------------------------------------------------\n\n'
    printf 'The start of the AppImage file is the AppImage type 2 runtime, with only\n'
    printf "the image's MD5 digest written into the section it keeps for it:\n"
    printf '%s\n' "$runtime_url"
    printf 'It is MIT-licensed (Copyright (c) 2004-23 probonopd), and statically\n'
    printf 'linked with libfuse 3 (GNU LGPL 2.1), squashfuse (BSD-2-Clause), zstd\n'
    printf '(BSD-3-Clause), zlib (zlib licence), mimalloc (MIT) and musl (MIT). Its\n'
    printf 'source, with the build scripts that link these, is at\n'
    printf 'https://github.com/AppImage/type2-runtime (tag %s).\n' "$(basename "$(dirname "$runtime_url")")"
} >>"$notices"

file="$output/$name-$version-x86_64.AppImage"
rm -f "$file"
(cd "$work" && ARCH=x86_64 "$appimagetool" --no-appstream --runtime-file "$runtime" "$appdir" "$file")
echo "$file"
