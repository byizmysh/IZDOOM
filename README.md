# IZDOOM 0.2.0

<img src="assets/izdoom-icon.png" width="128" alt="IZDOOM">

IZDOOM is a native DOOM homebrew port for Nintendo Switch 2. It uses libounce and runs directly from SD with **IZ2S** or **KaiHEN**. The bundle includes all nine maps of the first episode, the original sound effects and the OPL soundtrack.

## Project history

- **October 24, 2026** — An early DOOM gameplay demo was shown on Switch 2. [Original video](https://x.com/byizmysh/status/2113856798604321045) · [Coverage](https://switch2unlock.com/en/news/doom-byizmysh-demo/)
- **October 28, 2026** — IZDOOM 0.17.1 became the project's first public release. The game logic ran in an RV32 interpreter on the Switch 2 GPU. [Release and source](https://github.com/byizmysh/IZDOOM/releases/tag/v0.17.1) · [Original announcement](https://x.com/byizmysh/status/2115297151118950527)
- **December 3, 2026** — IZDOOM 0.2.0 shipped as a standalone AArch64 NRO built with libounce. [Release](https://github.com/byizmysh/IZDOOM/releases/tag/v0.2.0) · [Build script](https://github.com/byizmysh/IZDOOM/blob/v0.2.0/tools/build-native.py) · [SHA-256 checksums](https://github.com/byizmysh/IZDOOM/releases/download/v0.2.0/SHA256SUMS)

## Download and install

[NRO for IZ2S and KaiHEN](https://github.com/byizmysh/IZDOOM/releases/download/v0.2.0/izdoom.nro) · [IZA for the IZ2S App library](https://github.com/byizmysh/IZDOOM/releases/download/v0.2.0/izdoom.iza) · [SHA-256 checksums](https://github.com/byizmysh/IZDOOM/releases/download/v0.2.0/SHA256SUMS)

- **IZ2S** — Import `izdoom.iza` through the desktop **App library** with the SD card mounted, import `izdoom.nro` through PC Link, or copy the NRO to `SD:/iz2s/modules/izdoom/launcher.nro`. Open **IZDOOM** in the console launcher.
- **KaiHEN** — Copy `izdoom.nro` to `SD:/switch/izdoom/izdoom.nro` and open **IZDOOM** in hbmenu.

The IZA import package contains the same executable as the standalone NRO.

[Release notes](https://github.com/byizmysh/IZDOOM/releases/tag/v0.2.0) · [Installation and controls](INSTALL-IZ2S.md) · [Build from source](BUILD-FROM-SOURCE.md) · [Validation](docs/VALIDATION.md)

## Gameplay

- **Display** in the main menu switches between 4:3 and 16:9 and saves the choice immediately. The wider mode extends the game view, its border, the status bar and the automap while keeping the original menu lettering and HUD proportions.
- Move and strafe with the left stick, turn with the right stick and hold ZL to run. The D-pad also supports movement and menu navigation.
- Sound effects and OPL music play on the console at 48 kHz, with separate volume controls.
- Save slots and settings are shared between the two launchers at `SD:/switch/izdoom/`.
- Once the selected launcher is running, gameplay is independent of the PC and network.

The [0.18.2 GPU build](https://github.com/byizmysh/IZDOOM/tree/v0.18.2) is the older RV32/`.izm` edition.

## Source and licenses

The engine is GPL version 2. The original DOOM shareware v1.9 episode-one IWAD has [separate game-data terms](LICENSES/DOOM1-SHAREWARE.txt). See [LICENSE-SCOPE.md](LICENSE-SCOPE.md) and [NOTICE.md](NOTICE.md) for attribution and component grants. IZDOOM is an unofficial project.
