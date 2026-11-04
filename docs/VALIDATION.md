# IZDOOM 0.18.2 validation

This release is built from the local 0.18.2 experimental candidate. Its Switch assets retain the exact application fingerprint accepted by IZ2S Platform 0.21.0. Packaging and English documentation changes do not alter the GPU application image or AudioOut backend.

## Local checks

```sh
python3 build.py --output build
node tests/finite-owner.test.cjs
node --test tests/install.test.cjs
python3 tests/check-gpu.py
python3 tools/release.py
```

The ownership test uses a mocked named AudioOut provider. It checks startup, priming, descriptor ownership, rejection, ambiguous results, cleanup and zero post-start host audio calls. It does not access a console.

The optional GPU test compiles `tests/gpu-stage.c` against Vulkan, then executes the real after-compute shader. An independent PCM oracle checks all 13 original music entries, original sound effects, initial prefill, stable READY, first-live continuation and a classic 2D canvas fit. It uses the local Vulkan implementation; `VK_ICD_FILENAMES` may select a software Vulkan driver. It does not measure console FPS or acoustic latency.

The release tool verifies per-file checksums, source completeness, English text, the pinned application fingerprint, the exact initial image, the original shareware IWAD and the provider source hash. It produces a checksummed installation manifest and reproducible archive metadata.

## Results for this release

- Fresh source build: Switch assets byte-identical to the pinned candidate.
- Desktop Vulkan: 17 checks, including all 13 music entries, passed.
- Mocked audio ownership: 18 lifecycle/failure checks passed.
- Installer unit checks: 4 tests passed.
- Installation fixture from public platform commit `4340a44836b94dc6497dd12b0a9d5e91216e590d`: checksums, both visibility policies, backups, repeat installation, existing-provider retention and corrupted-package rejection passed.

Reports are included in `docs/validation/`. These checks did not access a console.

## Remaining physical checks

- Audibility and exact startup latency on Switch 2 for this image.
- Sound and graphics behavior through a complete session and the finite output limit.
- Retained return/re-entry and airplane-mode behavior with compatible experimental platform configuration.

The AudioOut queue remains finite at 699.0507 seconds. Desktop tests do not establish indefinite output, console sleep support or unrestricted offline operation.
