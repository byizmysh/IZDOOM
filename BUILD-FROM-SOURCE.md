# Build IZDOOM from source

The build uses Linux, Python 3.11 or newer, a host C compiler, GNU patch and ImageMagick 7. Install devkitA64 and the Switch tools through [ounce-devkit](https://github.com/ouncebrew/ounce-devkit). Use [libounce 20261127-1](https://github.com/ouncebrew/libounce/releases/tag/20261127), the version used by KaiHEN 20261201.1. The script uses it from `$DEVKITPRO/libounce`.

```sh
python3 tools/build-native.py --devkitpro /opt/devkitpro
```

With `DEVKITPRO` set, the path argument is optional. The default destination is `build/native/`, with a standalone `izdoom.nro`, two SD ZIPs and `SHA256SUMS`. Run `sha256sum -c SHA256SUMS` from that directory to verify them. Use `--output` to choose another directory.

To also build `izdoom.iza`, install Node.js and point the builder at an IZ2S 0.5.0 desktop installation. This uses the platform's package encoder and checks that its importer recovers the exact NRO.

```sh
python3 tools/build-native.py --devkitpro /opt/devkitpro --iz2s-platform /path/to/IZ2S-Platform
```

Set `IZ2S_PLATFORM_ROOT` to supply the platform path through the environment.

The build embeds the bundled shareware IWAD and generates a compressed OPL music bank with the repository's existing build tools. It caches the encoded music under `work/music-cache/`. It patches a private copy of the pinned PureDOOM header and links libounce from the installed SDK. Game code and audio operate entirely on the console at runtime.

The older RV32/`.izm` build and its instructions are available at [v0.18.2](https://github.com/byizmysh/IZDOOM/tree/v0.18.2).
