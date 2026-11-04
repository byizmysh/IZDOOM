# IZDOOM 0.18.2 - IZ2S installation

Use a configured Linux installation of [IZ2S Platform 0.21.0](https://github.com/byizmysh/IZ2S-Platform). Initial loading and AudioOut setup require the PC and a connected console.

## Recommended: complete bundle

1. End the console session using the platform, then close the panel. Do not replace modules while they are running.
2. Download and extract **IZDOOM-v0.18.2-IZ2S-bundle.zip** from the [release](https://github.com/byizmysh/IZDOOM/releases/tag/v0.18.2).
3. In the extracted folder, run:

```sh
node install.cjs "/path/to/IZ2S-Platform"
```

Use the Node.js executable used by your existing platform installation. A writable platform folder is required. The installer verifies both package checksums before making changes, installs the two modules and updates the matching app-visibility rules in the 0.21 panel. Changed files are backed up under `data/backups/izdoom-0.18.2/`.

To inspect the planned changes without installing:

```sh
node install.cjs "/path/to/IZ2S-Platform" --check
```

4. Restart the panel and refresh the app library.
5. Select **IZDOOM**, load it onto the connected console and open it in the console launcher. The AudioOut provider does not need to be launched separately.

The bundle includes original shareware episode-one game data. No compiler, separate IWAD download or separate sound download is needed.

## Installed paths

```text
<IZ2S folder>/modules/izdoom-prime18/izdoom-prime18.izm
<IZ2S folder>/modules/ims-gpu-pcm-cityfast/ims-gpu-pcm-cityfast.izm
```

An already installed provider with the exact required backend is retained. The installer does not remove older IZDOOM identities, save files or other applications. Remove the old 0.17.1 module through the platform if you do not want two IZDOOM entries.

## Manual installation

Copy both module folders from the bundle into the platform's `modules/` directory. On the original public 0.21.0 release, also remove only `'izdoom-prime18',` from the `hidden` set in **both** `core/packages/store-catalog.cjs` and its embedded copy in `panel/ui/app.js`. The included installer performs this integration consistently and backs up the affected files. Its compatibility adjustment is limited to IZ2S Platform 0.21.0; an unfamiliar version is rejected before writing.

The individual game download is **IZDOOM-v0.18.2-IZ2S.izm**. Place it at the game path above, renaming it to `izdoom-prime18.izm`. Install **IZDOOM-v0.18.2-AudioOut.izm** at the provider path, renaming it to `ims-gpu-pcm-cityfast.izm`. The game alone is insufficient when the provider is missing.

## Sound, controls and resident sessions

Sound and music volume are available in the game's sound menu. Movement, analog sensitivity, shooting and use controls are preserved. Press Minus twice within 300 ms to use the platform's return gesture.

Audio is generated on the GPU and uses console-owned PCM storage after initial setup. The current output queue is finite: about **11 minutes 39 seconds per audio session**. A fresh audio session is required after it expires. In experimental retained mode, menu time also counts toward this limit and only one qualified audio game can own the output.

The ordinary 0.21 panel disables resident graphics/audio by default. This installer does not change those settings, bootstraps, engine selection or native function definitions. Offline gameplay and retained return/re-entry are separate experimental paths requiring a compatible platform configuration and physical verification. They are not guaranteed by the standard installation steps above.
