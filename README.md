# IZDOOM 0.18.2

<img src="assets/izdoom-icon.png" width="128" alt="IZDOOM - IZMYSH">

**IZDOOM is a homebrew port of DOOM for Nintendo Switch 2 and [IZ2S Platform](https://github.com/byizmysh/IZ2S-Platform).** Version 0.18.2 adds original music and sound effects produced on the console, a wider 16:9 view and a prepared initial game state for faster startup.

Game logic runs in an RV32 interpreter on the console GPU. Shaders render the world, sprites, weapons, HUD and transitions, and mix the audio. A Linux PC with IZ2S Platform is required for initial loading and audio setup. No PC audio stream or recurring host AudioOut calls are used after audio starts.

## Download and install

[**Download IZDOOM-v0.18.2-IZ2S-bundle.zip**](https://github.com/byizmysh/IZDOOM/releases/download/v0.18.2/IZDOOM-v0.18.2-IZ2S-bundle.zip)

The bundle includes the game, its AudioOut dependency and an installer. No compiler, separate sound download or separate game-data download is required. The installer also makes this module visible in the public IZ2S 0.21 app library, where its experimental identity was previously hidden.

1. End the current console session and close the IZ2S panel.
2. Extract the entire bundle.
3. In the extracted folder, run `node install.cjs "/path/to/IZ2S-Platform"` using the Node.js installation used by your platform.
4. Start the panel, refresh the app library and load **IZDOOM** onto the connected console.
5. Open **IZDOOM** in the console launcher.

See [INSTALL-IZ2S.md](INSTALL-IZ2S.md) for package paths, upgrades and manual installation. Download individual modules and complete source archives from the [release](https://github.com/byizmysh/IZDOOM/releases/tag/v0.18.2).

## What changed

- Original WAD sound effects with eight simultaneous positional voices.
- Thirteen original music entries, prepared with OPL synthesis during the build and decoded on the GPU during play.
- Console-owned 48 kHz stereo output and in-game sound/music volume controls.
- Audio prefill before startup, correcting the empty initial buffer behind the reported 20-25 second delay. Actual acoustic latency still needs a console check.
- Expanded horizontal field of view from 90 to 106.26 degrees, with correct classic proportions for weapons, HUD and menus.
- Prepared initial state skips 6,560,094 initialization instructions before the first scene; this is not a console loading-time or FPS measurement.
- Optimized map setup, object processing and fixed-point arithmetic.
- Integration with the launcher's double-Minus return gesture and experimental retained audio sessions.

## Current limits

This is an **experimental audio release**. The package retains its tested internal identity, `izdoom-prime18` / `0.18.2-experimental`, for the platform's exact-image compatibility checks.

- The current AudioOut queue lasts **699.05 seconds, about 11 minutes 39 seconds, per audio session**. Time in a retained launcher menu also consumes that queue. Indefinite autonomous AudioOut is not implemented.
- Exact-build audibility, acoustic latency and airplane-mode behavior still need physical Switch 2 verification. Desktop Vulkan tests do not replace that check.
- Retained menu transitions and offline operation require the platform's experimental resident graphics/audio mode. Copying the modules does not enable that mode; the normal public 0.21 panel keeps it disabled by default.
- Initial console sessions are Linux-only. Windows/macOS console operation is not claimed by this release.

## Source and licenses

The repository and source archives include the complete engine, shaders, build tools, AudioOut provider source and original **DOOM shareware v1.9 episode-one data**. Build instructions: [BUILD-FROM-SOURCE.md](BUILD-FROM-SOURCE.md). Validation and reproducibility: [docs/VALIDATION.md](docs/VALIDATION.md).

The DOOM-derived engine is distributed under GPL version 2, with additional component grants and notices in [LICENSE-SCOPE.md](LICENSE-SCOPE.md), [NOTICE.md](NOTICE.md) and [THIRD_PARTY.json](THIRD_PARTY.json). The shareware data retains its separate license in [LICENSES/DOOM1-SHAREWARE.txt](LICENSES/DOOM1-SHAREWARE.txt). Retail DOOM data is not included. The AudioOut provider retains its MIT license.

This unofficial project is not endorsed by id Software or Nintendo.
