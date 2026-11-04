# IZDOOM 0.18.2 - Console audio and widescreen

**Original DOOM music and sound effects now run on the Switch 2 GPU.** This experimental release also adds a proper 16:9 view, prepares the initial game state ahead of time and bundles the required AudioOut provider.

## Download and install

[**Download the complete IZ2S bundle**](https://github.com/byizmysh/IZDOOM/releases/download/v0.18.2/IZDOOM-v0.18.2-IZ2S-bundle.zip)

1. End your console session and close the IZ2S panel.
2. Extract the entire archive.
3. Run `node install.cjs "/path/to/IZ2S-Platform"` in the extracted folder.
4. Restart the panel, refresh the library, load **IZDOOM** and open it on the console.

The bundle includes both modules and shareware episode-one game data. Its installer verifies checksums, integrates app visibility with public IZ2S 0.21.0 and backs up changed files. No compiler, separate AudioOut download or separate IWAD download is needed.

[Installation guide](https://github.com/byizmysh/IZDOOM/blob/v0.18.2/INSTALL-IZ2S.md) · [Build from source](https://github.com/byizmysh/IZDOOM/blob/v0.18.2/BUILD-FROM-SOURCE.md)

## Added

- Original sound effects with eight simultaneous positional voices.
- Thirteen original OPL music entries, decoded on the console GPU.
- Console-owned 48 kHz stereo output and in-game music/effects volume controls.
- A complete installation bundle containing IZDOOM and its pinned AudioOut dependency; source for both is included.
- Expanded 16:9 field of view, preserving classic weapon, HUD and menu proportions.
- Prepared first-scene initialization and optimizations to map setup, object processing and fixed-point arithmetic.
- Integration with double-Minus launcher return and experimental retained audio sessions.

## Fixed

- Fill the initial PCM buffer before AudioOut starts, correcting the empty-buffer condition behind the reported 20-25 second sound delay. Exact acoustic latency still needs a console test.
- Keep startup prefill intact through clock warmup and begin live decoding at the correct position, without skipping or repeating the prepared audio.
- Reject unprimed audio startup and retain resources when device ownership is uncertain.
- Fit classic 2D screens and transition endpoints consistently into the wide canvas.

## Experimental limits

- **The current audio queue lasts about 11 minutes 39 seconds per audio session.** Retained menu time also consumes this queue. Indefinite autonomous AudioOut is not implemented.
- A Linux PC and IZ2S Platform are required for initial loading and audio setup. No PC PCM stream or recurring host AudioOut calls are used after audio starts.
- Exact-build audibility, acoustic latency and airplane-mode operation still require physical Switch 2 verification. Desktop Vulkan audio/widescreen checks and mocked ownership tests are not console verification.
- The public IZ2S 0.21 panel disables experimental resident graphics/audio by default. The installer does not enable those modes; retained/offline transitions need separate compatible configuration.
- Internal identity remains `izdoom-prime18` / `0.18.2-experimental` for the platform's exact-image checks. This GitHub release is marked as a prerelease.

## Files

- `IZDOOM-v0.18.2-IZ2S-bundle.zip`: recommended, both modules and the installer.
- `IZDOOM-v0.18.2-IZ2S.izm`: game module only.
- `IZDOOM-v0.18.2-AudioOut.izm`: required service module only.
- `IZDOOM-v0.18.2-source.zip` / `.tar.gz`: complete corresponding sources, provider sources and shareware data.
- `SHA256SUMS`: download checksums.

The original shareware data retains its separate license. This unofficial project is not endorsed by id Software or Nintendo.
