#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
#
# package.sh <build> <output>: the macOS disk image (PLAN.md Phase 5).
#
#   <build>   a configured Release build, already built; for the release,
#             universal (CMAKE_OSX_ARCHITECTURES="arm64;x86_64")
#   <output>  the folder for RigTune-<version>-macOS.dmg
#
# Needs QT_ROOT_DIR (the Qt the build used). The app is signed ad hoc, not
# notarised: README.md says how to open it the first time (D81).
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source_dir="$(cd "$here/../.." && pwd)"
build="$(cd "$1" && pwd)"
mkdir -p "$2"
output="$(cd "$2" && pwd)"
: "${QT_ROOT_DIR:?set QT_ROOT_DIR to the Qt the build used}"

cache() { sed -n "s/^$1:[A-Z]*=//p" "$build/CMakeCache.txt"; }
name="$(cache APP_NAME)"
version="$(cache CMAKE_PROJECT_VERSION)"

work="$build/dmg"
rm -rf "$work"
mkdir -p "$work/root"
cmake --install "$build" --prefix "$work/root" >/dev/null
bundle="$work/root/$name.app"

"$QT_ROOT_DIR/bin/macdeployqt" "$bundle" -qmldir="$source_dir/app/ui" -always-overwrite -verbose=1

# Ad-hoc signatures, inside out: macdeployqt rewrote the install names, which
# breaks the linker's own signatures, and arm64 code must be signed to run.
# No hardened runtime: it only matters for notarisation.
sign() { codesign --force --sign - --timestamp=none "$@"; }
while IFS= read -r -d '' file; do
    if file -b "$file" | grep -q 'Mach-O'; then sign "$file"; fi
done < <(find "$bundle/Contents/Frameworks" "$bundle/Contents/PlugIns" "$bundle/Contents/Resources" \
    -type f \( -name '*.dylib' -o -name '*.so' -o -perm -u+x \) -print0 2>/dev/null)
for framework in "$bundle"/Contents/Frameworks/*.framework; do
    [ -e "$framework" ] && sign "$framework"
done
sign "$bundle"
codesign --verify --deep --strict --verbose=2 "$bundle"
lipo -info "$bundle/Contents/MacOS/$name"

# The image: the app, a link to Applications, the licence and the notices.
staging="$work/image"
mkdir -p "$staging"
cp -R "$bundle" "$staging/"
ln -s /Applications "$staging/Applications"
cp "$bundle/Contents/Resources/LICENSE.txt" "$bundle/Contents/Resources/THIRD-PARTY-NOTICES.txt" "$staging/"
file="$output/$name-$version-macOS.dmg"
rm -f "$file"
hdiutil create -volname "$name $version" -srcfolder "$staging" -fs HFS+ -format UDZO -ov "$file"
echo "$file"
