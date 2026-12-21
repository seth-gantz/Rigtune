# Lucide icons (subset)

The interface's icons (DESIGN.md §10.1, D12). Each `.svg` file in `icons/` is an **unchanged** copy from the `lucide-static` package. Do not edit them: the app tints them with the theme's text colour when it draws them (Qt Quick Controls' `icon.color`), so the files can stay as published. To change or add icons, follow "Updating" below.

## Source

| | |
|---|---|
| Package | `lucide-static` 1.94.0, from the npm registry |
| Downloaded | 2026-12-21 |
| From | `https://registry.npmjs.org/lucide-static/-/lucide-static-1.94.0.tgz` |
| Tarball SHA-256 | `87657154b89374c1d11842cfe2e86f128d5a0991ef28324e6442d8b1ec8fe124` |
| npm integrity | `sha512-g/BZwgqPboPZwtf7CUJgHCK//zBBzVB4xbFRSBEgY6vad5fFY+YkgIWvRtsxQHnW8QM1WlAkrL/wD48xk8QmuQ==` |

`SHA256SUMS` lists every icon here. To check them, run `sha256sum -c SHA256SUMS` in this folder.

## Licence

`LICENSE` is the package's licence file, unchanged:

* the icons are under the **ISC licence**, Copyright (c) 2026 Lucide Icons and Contributors;
* the icons derived from the Feather project are also under the **MIT licence**, Copyright (c) 2013-present Cole Bemis. Of the icons here, these are: `check`, `chevron-down`, `chevron-left`, `chevron-right`, `circle`, `crosshair`, `download`, `info`, `maximize`, `plus`, `search`, `square`, `trash-2`, `upload` and `x`.

Both licences ask for the copyright and permission notice in every copy. The app's third-party notices (About, DESIGN.md §16.1) include `LICENSE` in full, and every package ships it (PLAN Phase 5).

## Updating

1. `npm pack lucide-static@<version>` in an empty folder, and note the tarball's SHA-256 and the registry's `dist.integrity` (`npm view lucide-static@<version> dist.integrity`).
2. Extract it, and copy the needed files from `package/icons/` here without changing them. Copy `package/LICENSE` over `LICENSE`.
3. Run `sha256sum icons/*.svg > SHA256SUMS`, update the table above and the Feather list (from `LICENSE`), and check that each icon `app/ui/CMakeLists.txt` lists still exists.
