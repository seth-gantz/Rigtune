# Packaging

How RigTune's packages are made (docs/PLAN.md Phase 5; decisions D77–D82 in docs/DESIGN.md). The *Release packages* workflow (`.github/workflows/release.yml`) runs all of this on a tag `v*` or by hand. It never publishes: the packages are the run's artifacts, and making a GitHub release from them is a separate step.

| Folder or file | What it is |
|---|---|
| `icons/` | The app icon: `rigtune.svg` and the PNG, `.ico` and `.icns` files `make_icons.py` renders from it (D78). |
| `THIRD-PARTY-NOTICES.txt.in` | The notices template the build fills in (`cmake/Notices.cmake`, D79). |
| `linux/` | The `.desktop` and AppStream templates, and `package.sh` for the AppImage. |
| `macos/` | `Info.plist.in`, and `package.sh` for the disk image. |
| `windows/` | The version resource template, the Inno Setup script `rigtune.iss`, and `package.sh` for the installer and zip. |
| `tools.sha256` | The packaging tools: fixed release URLs and their SHA-256. |
| `fetch_tool.sh` | Downloads a tool from `tools.sha256` and refuses to run it unless its SHA-256 matches. |
| `branding/` | The branding check and the original project's images it looks for (D82). |

Each `package.sh` takes a configured, built Release build folder and an output folder, and reads the app's name and version from the build's CMake cache. They need `QT_ROOT_DIR`, the Qt the build used. The CMake install rules (`app/CMakeLists.txt`) put the executable, `LICENSE.txt` and `THIRD-PARTY-NOTICES.txt` in place; the scripts add Qt and package the result.

## Linux: AppImage

```sh
QT_ROOT_DIR=/opt/Qt/6.12.1/gcc_64 packaging/linux/package.sh build dist
```

* Build on the oldest Ubuntu the package supports, Ubuntu 22.04: the AppImage brings the libraries it uses except the C and C++ runtimes and the graphics stack, so it runs where those are at least as new as the build machine's (D81). From the system it uses: glibc, `libstdc++` and `libgcc_s`; libglvnd's `libGL`, `libGLX`, `libOpenGL` and `libEGL`, and the drivers; `libX11`, `libX11-xcb` and `libxcb`; fontconfig and FreeType; ALSA; zlib; `libcom_err` and `libgpg-error`. Ubuntu's 22.04.5 and 24.04.3 desktop images include every one of these packages (their manifests); a minimal install may need `sudo apt install libopengl0 libegl1`. The release workflow's Linux smoke test installs the ones a runner lacks.
* `linuxdeploy` with its Qt plugin collects Qt, the QML modules `app/ui` imports, and the system libraries they need; `appimagetool` makes the AppImage. The tools run without FUSE (`APPIMAGE_EXTRACT_AND_RUN`).
* Only the X11 platform plugin is included, and no platform theme: Wayland desktops run the app through XWayland, and a bundled GTK theme plugin would drag in a GTK that breaks on other distributions (D81).
* For each Ubuntu library in the AppImage, the script copies the package's copyright file to `usr/share/doc/rigtune/ubuntu/` and lists the library, package, version and source package at the end of the notices (D79).
* `PACKAGING_TOOLS=<folder>` reuses tools downloaded before.

## macOS: disk image

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$QT_ROOT_DIR" \
  "-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET=13.0
cmake --build build
packaging/macos/package.sh build dist
```

* A universal app (arm64 and x86_64) for macOS 13 or later, the oldest Qt 6.12 supports.
* `macdeployqt` adds Qt and the QML modules. Then every library, plugin and framework is signed ad hoc, inside out, and the app last (`codesign --sign -`). Without notarisation there is no hardened runtime; the first start needs the steps in the top-level README.
* The image holds the app, a link to Applications, `LICENSE.txt` and `THIRD-PARTY-NOTICES.txt` (both also inside the app's `Contents/Resources`).

## Windows: installer and portable zip

In Git Bash, in the MSVC x64 environment the build used:

```sh
ISCC=/path/to/ISCC.exe QT_ROOT_DIR=... packaging/windows/package.sh build dist
```

* `windeployqt` adds Qt and the QML modules; the Visual C++ runtime DLLs are copied next to the app, so neither package needs the Redistributable.
* ASIO is built in from `third_party/asiosdk/` (unless `APP_ENABLE_ASIO=OFF`), so the notices carry the SDK's licence, its BSD notice and the trademark sentence.
* `rigtune.iss` makes the installer: per user by default without administrator rights (all users on request), a Start menu entry, an optional desktop shortcut, and an information page with the notices and the licence. GPL-3.0 asks nobody to accept it to run the program, so this is an information page, not "I accept". Its AppId must never change: it is how an update finds the installed version.
* The zip holds the same folder as the installer.
* The workflow installs the Inno Setup version that `tools.sha256` pins (7.1.1, the 64-bit edition), never the one the runner image may have. The script needs Inno Setup 6.3 or later.

## The tools (`tools.sha256`)

Each line is `<sha256> <file> <url>`, with the URL a fixed release, never "latest". `fetch_tool.sh <file> <folder>` downloads the file once and fails, deleting it, if the SHA-256 differs. To update a tool, read its release notes and licence, then change the URL and the SHA-256 together, in one commit. Inno Setup publishes an `.issig` signature next to each installer: check it against the public key in Inno Setup's own source before taking the new SHA-256 (`tools.sha256` says how).

| Tool | Licence | Used for |
|---|---|---|
| linuxdeploy, linuxdeploy-plugin-qt | MIT | collecting the AppImage's libraries |
| appimagetool | MIT | making the AppImage |
| AppImage type 2 runtime | MIT, statically linked with libfuse 3 (LGPL-2.1) and others | the start of the AppImage file: pinned, so appimagetool does not download its "continuous" build. The AppImage's notices name it and its source. |
| Inno Setup | Inno Setup License (any use, commercial included; the authors ask commercial users to buy a licence) | the Windows installer |

Apart from the runtime, none of them is shipped. The installer contains Inno Setup's setup program, which keeps its own copyright notice in Setup's About box.

## Branding check (D82)

```sh
python3 packaging/branding/check_branding.py [--require TEXT]... PATH...
```

It reads every file of a package as bytes, binaries included, in UTF-8 and UTF-16LE:

* the original project's name, in any case and with or without a space, `_` or `-`, may appear only inside the strings `ALLOWED` lists: About's attribution, the banner after opening an `.osm` file (D15), and the remote API's bare identifier, which OSM's clients expect (D23), and only as a string of its own;
* none of the original project's images (`branding/old-images.txt`: SHA-256 and a 64-byte probe of each) may be there, whole or embedded;
* `--require` texts must be there: the Windows packages must carry the ASIO trademark sentence.

The workflow runs it on what each package installs: the extracted AppImage, the mounted disk image, and for Windows the zip, the installer, the folder the installer was made from, and its script and information page (the installer's payload itself is compressed).
