# IZDOOM 0.2.0

IZDOOM 0.2.0 brings DOOM's nine-map shareware episode to Nintendo Switch 2 as a native SD application for **IZ2S 0.5.0** and **KaiHEN 20261201.1**. The original game data, sound effects and OPL soundtrack are bundled.

## What changed since 0.18.2

- **Native Switch 2 build.** The experimental GPU/RV32 build has been replaced by an AArch64 build using libounce. The game launches directly from SD and runs entirely on the console after installation.
- **Continuous stereo audio.** The native AudioOut backend refills its 48 kHz queue during play, removing the 11 minute 39 second queue limit of 0.18.2. Music and sound effect volumes can be adjusted separately.
- **4:3 and 16:9 display modes.** Switch formats from **Display** in the main menu. The choice is applied and saved immediately. The widescreen view, frame, status bar, automap and level transitions span the full width while the HUD and menus retain their original proportions. The crosshair stays centered as the viewport size changes.
- **Analog movement and turning.** The left stick moves and strafes proportionally to its deflection, with a cap on diagonal speed. The right stick turns. The D-pad retains its digital controls and takes priority when the inputs overlap. Holding ZL keeps the original Doom run behavior. A short tap between game tics no longer produces a burst of speed.
- **Movement and collision fixes.** Backward and leftward movement keep the correct sign on Switch 2. Sliding against diagonal walls and solid objects respects the remaining travel and clears blocked-axis momentum. Impassable railings stay solid, and a live player can walk over a freshly killed monster.
- **Save, load and quit from the gamepad.** New save slots suggest a level name automatically. **Quit Game** saves settings and returns to the launcher. Settings and saved games live in `SD:/switch/izdoom/`.

## Release files

- **`izdoom.nro`** is the standalone Switch 2 executable for IZ2S and KaiHEN.
- **`izdoom.iza`** is the import package for the IZ2S desktop **App library**.
- **`SHA256SUMS`** contains the checksums for both files.

## Installation

### IZ2S 0.5.0

1. Connect the Switch SD card to your PC and select it in the IZ2S desktop **App library**.
2. Import `izdoom.iza`. The library installs it as `SD:/iz2s/modules/izdoom/launcher.nro`.
3. Return the SD card to the console and open **IZDOOM** in the IZ2S launcher.

For manual installation, copy `izdoom.nro` to `SD:/iz2s/modules/izdoom/launcher.nro`, creating the folder if needed. For a transfer through **PC Link**, enable FTP in the IZ2S launcher with **L + R3**, then import `izdoom.nro` from the PC.

### KaiHEN 20261201.1

1. Create the `SD:/switch/izdoom/` folder if needed.
2. Copy `izdoom.nro` to `SD:/switch/izdoom/izdoom.nro`.
3. Open **IZDOOM** in hbmenu.

When updating, keep the existing settings and saved games in `SD:/switch/izdoom/`.

[Installation and controls](INSTALL-IZ2S.md) · [Build from source](BUILD-FROM-SOURCE.md) · [Russian translation](RELEASE_NOTES.ru.md)

The project is unofficial. The original DOOM shareware data retains its [separate license](LICENSES/DOOM1-SHAREWARE.txt).
