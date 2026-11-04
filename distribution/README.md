# IZDOOM 0.18.2 - Complete IZ2S bundle

Original DOOM music and sound effects are generated on the Switch 2 GPU. This
bundle includes the game and its AudioOut provider, with shareware episode-one
game data. No separate sound or game-data download is required.

## Install on IZ2S Platform 0.21.0

1. End the console session and close the IZ2S panel.
2. Extract this entire archive.
3. In this folder, run `node install.cjs "/path/to/IZ2S-Platform"`.
4. Restart the panel, refresh the app library, load IZDOOM and open it on Switch 2.

Use the Node.js executable used by your existing platform installation. The
installer verifies both modules, backs up changed files and makes IZDOOM
visible in the public 0.21.0 app library. It performs no console operations.
Use `--check` to inspect changes without installing. Read INSTALL-IZ2S.md for
manual installation and upgrades.

## Experimental audio limits

The current queue lasts about **11 minutes 39 seconds per audio session**,
including retained menu time. Initial loading/audio setup requires a Linux PC
with IZ2S Platform. There is no post-start PC PCM stream. Exact-build sound
latency, audibility and airplane-mode behavior still need a physical console
check. Experimental resident modes are not enabled by this installer.

[Release, complete sources and licenses](https://github.com/byizmysh/IZDOOM/releases/tag/v0.18.2)
