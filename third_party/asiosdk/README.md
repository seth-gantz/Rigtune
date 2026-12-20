# Steinberg ASIO® SDK 2.3.5 (subset)

![ASIO Compatible logo](logo/ASIO-compatible-logo-Steinberg-TM-BW.png)

ASIO is a registered trademark of Steinberg Media Technologies GmbH.

This folder holds the parts of Steinberg's ASIO SDK that the Windows build compiles, plus the SDK's licence and logo artwork. The files are **unchanged** copies of the official SDK. Do not edit them: to change behaviour, change our own code (`asioplugin.*`), and to update the SDK, follow "Updating" below.

## Source

| | |
|---|---|
| Version | ASIO SDK 2.3.5 |
| Downloaded | 2026-12-20, with the project owner's approval |
| From | `https://www.steinberg.net/asiosdk`, which redirects to `https://download.steinberg.net/sdk_downloads/ASIO-SDK_2.3.5_2026-12-10.zip` |
| Zip SHA-256 | `ef5c3d2d6ce0ee83adfd90dad9fc1c77a7e0e82e46218312ff610919503d8da6` |

`SHA256SUMS` lists every Steinberg file here. To check them, run this from this folder:

```sh
sha256sum -c SHA256SUMS
```

## Licence

* The SDK is dual-licensed by Steinberg Media Technologies GmbH: under the proprietary Steinberg ASIO License, or under the GNU General Public License version 3 (`LICENSE.txt`). **This project uses it under GPLv3**, which matches the project's own licence (GPL-3.0-or-later). The proprietary option's terms do not apply to this use.
* Licence by file:

| Files | Licence |
|---|---|
| `common/asio.h`, `common/asio.cpp`, `common/asiosys.h`, `common/asiodrvr.h`, `common/iasiodrv.h` | The SDK licence in `LICENSE.txt` (dual), used under GPLv3 |
| `host/asiodrivers.h`, `host/asiodrivers.cpp`, `host/ginclude.h`, `host/pc/asiolist.h`, `host/pc/asiolist.cpp` | The BSD-style licence in each file's header. It requires keeping the copyright notice and disclaimer, also in the documentation of binary releases, and forbids using Steinberg's name to endorse the product. |
| `logo/*` | Official ASIO Compatible logo artwork from the SDK. Use it unaltered, as the Steinberg ASIO Usage Guidelines describe. |

* Only file names were changed: the two "white transparent" logo files had "®" in their names in the SDK and are stored here with "R". Their contents are unchanged.
* Not included from the SDK: the sample driver and host, the Microsoft COM helper files in `common/` (needed only for writing drivers), the SDK's CMake files, and the PDF documents (ASIO SDK manual, Licensing Agreement, Usage Guidelines). Get them from the zip above.

## Trademark use

Under GPLv3, using the ASIO name and logo is optional. This project uses them and follows the *Steinberg ASIO Usage Guidelines* version 2.3.5:
* Windows builds with ASIO show the ASIO Compatible logo in the About box and next to every control that enables or configures ASIO.
* The first use of "ASIO" in product material is written "ASIO®".
* "ASIO is a registered trademark of Steinberg Media Technologies GmbH." appears in the credits and the documentation.
* "ASIO" is never part of the product name or logo.

The details are in `docs/ARCHITECTURE.md` §8 and `docs/DESIGN.md` §16.1.

## Updating

1. Ask the project owner before downloading a new SDK.
2. Re-read the new `LICENSE.txt`, README/FAQ and Usage Guidelines; they change between versions.
3. Replace the files here with unchanged copies, regenerate `SHA256SUMS` (`sha256sum` over every file except `README.md`, `.gitattributes` and `SHA256SUMS` itself, sorted by path), and update the table above and `docs/ARCHITECTURE.md` §8.
