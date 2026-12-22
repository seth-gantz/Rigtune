# RigTune

[![CI](https://github.com/seth-gantz/Rigtune/actions/workflows/ci.yml/badge.svg)](https://github.com/seth-gantz/Rigtune/actions/workflows/ci.yml)

RigTune measures and tunes sound systems: transfer function (magnitude, phase, coherence, impulse response), spectrum and SPL. A Setup assistant takes you from plugging in a measurement mic to a running measurement. It runs on macOS, Windows and Linux.

RigTune is based on [Open Sound Meter](https://github.com/psmokotnin/osm) by Pavel Smokotnin. It uses Open Sound Meter 1.5.2's measurement engine with an all-new interface, and it opens Open Sound Meter 1.5 `.osm` files.

## Download

Packages are on the [releases page](https://github.com/seth-gantz/Rigtune/releases):

| System | Package |
|---|---|
| macOS 13 or later, Apple silicon and Intel | `RigTune-<version>-macOS.dmg` |
| Windows 10 (1809) or later, x64 | `RigTune-<version>-Windows-x64-setup.exe`, or the portable `RigTune-<version>-Windows-x64.zip` |
| Linux x86-64: Ubuntu 22.04 or later, or another distribution with glibc 2.35 or later | `RigTune-<version>-x86_64.AppImage` |

Each release lists the packages' SHA-256 checksums.

### First start

The packages are not signed with a paid certificate, so each system asks once whether to trust the app:

* **macOS.** Open the disk image and drag RigTune to Applications. The app is not notarised by Apple, so the first time you open it, macOS says it cannot check it for malicious software. Click **Done**, then open **System Settings ▸ Privacy & Security**, scroll down to the message about RigTune, and click **Open Anyway**. macOS then asks whether RigTune may use the microphone: it needs this to measure through your audio interface's inputs.
* **Windows.** Run the installer. It installs for your account only, without asking for administrator rights; the first page offers to install for all users instead. If SmartScreen says "Windows protected your PC", click **More info**, then **Run anyway**. The zip needs no installer: unpack it anywhere and run `RigTune.exe`.
* **Linux.** Make the AppImage executable (`chmod +x RigTune-*.AppImage`) and run it. AppImages need FUSE 2 (`sudo apt install libfuse2` on Ubuntu 22.04, `libfuse2t64` on 24.04 and later); without it, run it with `--appimage-extract-and-run`. RigTune uses ALSA, and runs on Wayland desktops through XWayland.

### ASIO®

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="third_party/asiosdk/logo/ASIO-compatible-logo-Steinberg-R-white-transparent-RGB.png">
  <img alt="ASIO Compatible logo" src="third_party/asiosdk/logo/ASIO-compatible-logo-Steinberg-TM-BW.png" height="48">
</picture>

The Windows packages support ASIO drivers as well as WASAPI. When your interface has an ASIO driver, Setup shows a Driver choice; pick ASIO there.

ASIO is a registered trademark of Steinberg Media Technologies GmbH.

## Build from source

You need CMake 3.24 or later, Ninja, a C++17 compiler and Qt 6.12 (Core, Gui, Network, Quick, Qml, QuickControls2, Svg; Test for the tests). On Linux, also the ALSA development files.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=/path/to/Qt/6.12.1/<platform>
cmake --build build
ctest --test-dir build --output-on-failure
```

The app is `build/app/rigtune` on Linux, `build/app/RigTune.app` on macOS and `build/app/RigTune.exe` on Windows. Windows builds include ASIO from `third_party/asiosdk/` unless you pass `-DAPP_ENABLE_ASIO=OFF`.

`packaging/README.md` describes how the packages are made; the *Release packages* workflow builds them in CI.

## Documentation

* `docs/PLAN.md`: phases, status and open questions.
* `docs/ARCHITECTURE.md`: the engine, the app and the build.
* `docs/DESIGN.md`: screens, wording and the decision log.
* `docs/PARITY.md`: what RigTune keeps, adds and drops relative to Open Sound Meter 1.5.
* `tests/README.md`: the measurement tests and their tolerances.

## Licence

RigTune is free software under the GNU General Public License, version 3 or later (`LICENSE`). Files that came from Open Sound Meter keep their copyright headers. The third-party notices (Qt, Lucide, the inferno colour map and, in Windows builds, the ASIO SDK) are in every package and in About ▸ Third-party notices.
