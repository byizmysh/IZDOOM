# IZDOOM 0.18.2 - Build from source

The source archives include all engine, shader, port, OPL rendering, AudioOut provider, installer and packaging sources. The original shareware episode-one IWAD is included at `game-data/DOOM1.WAD` under its separate license. No retail game data is included.

## Requirements

On Linux, install Python 3, a host C compiler, Clang with RV32 support, LLD, `llvm-objcopy`, `glslangValidator` and `spirv-val`. The build does not download dependencies or contact a console. Node.js is needed for the installer tests; Vulkan headers and a Vulkan implementation are needed only for optional desktop GPU tests.

## Build the game and complete release

In the extracted `IZDOOM` source directory:

```sh
python3 build.py --output build
python3 tools/release.py
```

The game is `build/izdoom-prime18.izm`. The release builder packages the unchanged AudioOut backend from `dependencies/ims-gpu-pcm-cityfast/`, produces the complete installation bundle and creates source ZIP/tar.gz archives with SHA-256 checksums in `dist/`.

Original MUS scores and GENMIDI instruments are rendered to OPL audio at build time, then encoded into independent IMA blocks. The console performs current-window decoding and mixing during play; no host music renderer runs during gameplay. Reusing the generated `build/music-cache/` avoids repeating offline music preparation.

## Exact-image compatibility

The pinned internal module ID is `izdoom-prime18`, and its version is `0.18.2-experimental`. The release tag is `v0.18.2`. They intentionally differ because the public platform checks this exact experimental runtime identity.

The qualified application fingerprint is:

```text
32fe9ee18df9e860cf13fb58e0d7b9674a447b48b233dc58f1b03600cddd4987
```

The initial decompressed image SHA-256 is:

```text
a61d3ac8d05021acdcdce5f31bd60ea493c16bc002da512ea9d35ce20c8678af
```

The AudioOut backend SHA-256 is:

```text
04452e3dd09eaa792ff3602bda0746d71375b693ac2d10fe792685e013cc12c2
```

The release tool rejects a game whose application fingerprint or initial image differs. A different compiler or shader toolchain can change the bytes and therefore requires separate platform qualification; do not replace the pinned image silently. The local release was rebuilt with Clang 22.1.8 and retained byte-identical Switch assets.

`build.py --wad /path/to/DOOM1.WAD` accepts an explicit local IWAD for development. Other data has its own redistribution terms and is not covered by this release's exact-image qualification.

See [docs/VALIDATION.md](docs/VALIDATION.md) for checks and [INSTALL-IZ2S.md](INSTALL-IZ2S.md) for installation.
