# IZDOOM 0.2.0 validation

The NRO is built for AArch64 with devkitA64 and libounce 20261127-1. The target launchers are IZ2S 0.5.0 and KaiHEN 20261201.1.

## Host game check

Run the [native build](../BUILD-FROM-SOURCE.md) first. Then run the game core and mixer under AddressSanitizer on a Linux host.

```sh
cc -std=gnu11 -O1 -g -funsigned-char -fwrapv -fno-strict-aliasing -fsanitize=address \
  -I build/native/work tests/native-smoke.c native/music.c \
  -lm -o build/native/work/native-smoke
state=$(mktemp -d)
export ASAN_OPTIONS=detect_leaks=0
build/native/work/native-smoke build/native/work/romfs "$state"
build/native/work/native-smoke build/native/work/romfs "$state" reload
```

The check boots the bundled IWAD, renders and loads all nine shareware maps, exercises menu and gamepad events, fires the pistol, mixes 12 minutes of 48 kHz audio, saves and reloads a slot, and verifies that the save and music volume survive a fresh process. The movement regression checks a blocked second half-step beside a solid barrel in E1M1 in both directions and checks that the slide along a diagonal wall keeps only the tangential component of the movement. It also verifies that the impassable railing from E1M1 blocks sliding on a flat floor and that a collision discards blocked-axis momentum. The host test uses the same engine and mixer compiled into the NRO. Leak detection is disabled because PureDOOM keeps its engine allocations until process exit.

In a scripted host run against that railing, 0.19.1 held up to 7.54 map units per tick of momentum on the blocked axis for 50 consecutive collision ticks. The same 50 ticks in 0.19.2 had zero momentum on that axis.

An imp blocks a player while alive. In 0.19.3 the player keeps walking immediately after killing it and can still pass over the body after the death animation. The test checks position and momentum during the transition and verifies the original collision timing during demo playback.

Analog checks exercise the actual gamepad entry point with inputs inside the dead zone, partial deflection, full straight and diagonal deflection, the run modifier, and a D-pad input held together with stick deflection. Full analog walking issues 20 Doom movement units per tic, and a full diagonal stays within that same limit.

Run tests verify that holding ZL changes the forward command from 25 to 50 on the D-pad and from 20 to 40 at full stick deflection. They cover pressing ZL at rest, releasing it, a tap between tics, and the inverted modifier with Always Run enabled.

Movement tests use the same unsigned plain-char default as the Switch 2 cross-compiler. They exercise backward movement on both controls at eight player headings, a forward-to-backward reversal, and a slide against both angled walls of the E1M1 entrance. Version 0.19.4 fails under this compiler setting because a negative movement command becomes a large positive value.

A separate sweep tried 4,245 blocked approaches to angled one-sided walls across all nine maps. Every slide stayed on the playable side, remained in a valid position and kept its displacement within the attempted movement.

The aspect-ratio check switches both ways from Display in the main menu and confirms the wider horizontal field of view with the same focal length and weapon scale. It checks the wide view, border and crosshair at every screen size in both detail modes. It verifies that the automap resizes without changing the map scale, that closing the help screen restores the live view, that the level transition animates on both sides, and that the selected format survives a fresh process.

## Package checks

The stock IZ2S 0.5.0 tools verify the Switch 2 executable marker, NACP title and version. The desktop App library imports the IZA into a local SD fixture as `iz2s/modules/izdoom/launcher.nro`, replaces the previous test build, verifies the full NRO on readback and preserves the existing settings. Reimporting the standalone NRO verifies and reuses the installed executable. The two optional SD ZIPs also contain a byte-identical copy of that NRO at their respective launcher paths.

## Hardware checks pending

Launch and quit from each loader on a physical Switch 2. Verify Joy-Con input, handheld and docked rendering, sustained audible output, and resuming after returning from HOME. The host checks exercise PCM generation. Physical checks cover libounce's display, input and AudioOut services.
