#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
#
# package.sh <build> <output>: the Windows installer and portable zip
# (PLAN.md Phase 5). Runs in Git Bash, in the MSVC x64 environment the
# build used.
#
#   <build>   a configured Release build, already built (ASIO is in it
#             unless APP_ENABLE_ASIO was OFF)
#   <output>  the folder for RigTune-<version>-Windows-x64-setup.exe and
#             RigTune-<version>-Windows-x64.zip
#
# Needs QT_ROOT_DIR (the Qt the build used) and ISCC, the path of Inno
# Setup's compiler (the release workflow installs the version that
# tools.sha256 pins).
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source_dir="$(cd "$here/../.." && pwd)"
build="$(cd "$1" && pwd)"
mkdir -p "$2"
output="$(cd "$2" && pwd)"
: "${QT_ROOT_DIR:?set QT_ROOT_DIR to the Qt the build used}"
: "${ISCC:?set ISCC to the path of ISCC.exe, the Inno Setup compiler}"
: "${VCToolsRedistDir:?run in the MSVC x64 environment (VCToolsRedistDir is not set)}"
win() { cygpath -w "$1"; }

cache() { sed -n "s/^$1:[A-Z]*=//p" "$build/CMakeCache.txt"; }
name="$(cache APP_NAME)"
version="$(cache CMAKE_PROJECT_VERSION)"
url="$(cache APP_SOURCE_URL)"
base="$name-$version-Windows-x64"

work="$build/windows"
rm -rf "$work"
stage="$work/$name"
mkdir -p "$stage"
cmake --install "$build" --prefix "$stage" >/dev/null

"$(cygpath -u "$QT_ROOT_DIR")/bin/windeployqt.exe" --release --qmldir "$(win "$source_dir/app/ui")" \
    --no-translations --no-compiler-runtime "$(win "$stage/$name.exe")"

# The C++ runtime next to the app, so neither package needs the
# Visual C++ Redistributable installed (Microsoft's app-local deployment).
crt="$(find "$(cygpath -u "$VCToolsRedistDir")/x64" -maxdepth 1 -type d -name 'Microsoft.VC*.CRT' | sort | tail -1)"
[ -n "$crt" ] || { echo "package.sh: no C++ runtime under $VCToolsRedistDir" >&2; exit 1; }
cp "$crt"/*.dll "$stage/"

# The installer's information page: the licence and the notices, which in
# an ASIO build carry the SDK's licence and the trademark sentence.
info="$work/LICENSE-AND-NOTICES.txt"
{
    printf '\xef\xbb\xbf'   # UTF-8 byte order mark, so Inno Setup reads it as UTF-8
    printf '%s is free software under the GNU General Public License, version 3\n' "$name"
    printf 'or later. The licence follows the third-party notices below; both are\n'
    printf 'also installed next to the app.\n\n'
    cat "$stage/THIRD-PARTY-NOTICES.txt"
    printf '\n\n'
    cat "$stage/LICENSE.txt"
} >"$info"

rm -f "$output/$base-setup.exe" "$output/$base.zip"
# MSYS_NO_PATHCONV: Git Bash would read /Qp and /D… as paths; the paths
# here are already Windows paths.
MSYS_NO_PATHCONV=1 "$ISCC" /Qp \
    "/DAppName=$name" "/DAppVersion=$version" "/DAppExe=$name.exe" "/DAppUrl=$url" \
    "/DStageDir=$(win "$stage")" "/DInfoFile=$(win "$info")" \
    "/DIconFile=$(win "$source_dir/packaging/icons/rigtune.ico")" \
    "/DOutputDir=$(win "$output")" "/DOutputBase=$base-setup" \
    "$(win "$here/rigtune.iss")"

(cd "$work" && cmake -E tar cf "$output/$base.zip" --format=zip "$name")
echo "$output/$base-setup.exe"
echo "$output/$base.zip"
