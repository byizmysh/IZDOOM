# IZDOOM 0.2.0

<img src="assets/izdoom-icon.png" width="128" alt="IZDOOM">

IZDOOM is a Nintendo Switch 2 homebrew port of DOOM. The native Switch 2 build uses libounce and runs from SD with **IZ2S 0.5.0** or **KaiHEN 20261201.1**. The first shareware episode and its OPL soundtrack are bundled in a single NRO.

## Install

- **IZ2S** — Import `izdoom.iza` through the desktop **App library** with the SD card mounted, import `izdoom.nro` through PC Link, or copy the NRO to `SD:/iz2s/modules/izdoom/launcher.nro`. Open **IZDOOM** in the console launcher.
- **KaiHEN** — Copy `izdoom.nro` to `SD:/switch/izdoom/izdoom.nro` and open **IZDOOM** in hbmenu.

The IZA import package contains the same executable as the standalone NRO.

[Release notes](RELEASE_NOTES.md) · [Описание релиза на русском](RELEASE_NOTES.ru.md) · [Installation and controls](INSTALL-IZ2S.md) · [Build from source](BUILD-FROM-SOURCE.md) · [Validation](docs/VALIDATION.md)

## Native port

- **Display** in the main menu switches between 4:3 and 16:9 and saves the choice immediately. The wider mode extends the game view, its border, the status bar and the automap while keeping the original menu lettering and HUD proportions.
- The console mixes sound effects and OPL tracks at 48 kHz. A rolling AudioOut queue recycles buffers as they are played.
- Save slots and settings are shared between the two launchers at `SD:/switch/izdoom/`.
- Once the selected launcher is running, gameplay is independent of the PC and network.

The [0.18.2 GPU build](https://github.com/byizmysh/IZDOOM/tree/v0.18.2) is the older RV32/`.izm` edition.

## Source and licenses

The engine is GPL version 2. The original DOOM shareware v1.9 episode-one IWAD has [separate game-data terms](LICENSES/DOOM1-SHAREWARE.txt). See [LICENSE-SCOPE.md](LICENSE-SCOPE.md) and [NOTICE.md](NOTICE.md) for attribution and component grants. IZDOOM is an unofficial project.
