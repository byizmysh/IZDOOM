# Attribution and provenance

- **DOOM**: original engine by id Software; original copyright notices remain
  in both engine headers. Official upstream distributes the source under GNU
  GPL 2.0: https://github.com/id-Software/DOOM/blob/master/LICENSE.TXT
- **PureDOOM**: single-header DOOM source port by Daivuk and contributors,
  https://github.com/Daivuk/PureDOOM, commit
  `355cfbd16fac119718879239336ee2ea408886bd`. The exact upstream header is
  `vendor/PureDOOM.h`; its SHA-256 is recorded in `vendor/upstream.json`.
  The GPL license from that exact commit is retained in `LICENSES`.
- **IZDOOM**: GPU RV32 integration, parallel world renderer, typed raster
  command path, fixed-rate scheduler, movement fixes,
  asset preparation, packaging and artwork by IZMYSH contributors, 2026.
  These modifications are visibly identified as modifications; they are not
  represented as original id Software/PureDOOM behavior.
- **IZ2W SDK interface headers**: copyright 2026 IZMYSH contributors; MIT
  permission and disclaimer are retained in `LICENSES/IZ2W-SDK-MIT.txt`.
- **Game data**: IWAD resources are owned/licensed separately by their owners.
  Only the original DOOM shareware v1.9 episode-one IWAD is included, under
  its separate license in LICENSES/DOOM1-SHAREWARE.txt. No retail IWAD is included. New icon artwork is
  original vector work and does not contain official DOOM artwork.

The historical DOOM Source Code License notice still appears in the upstream
header. It is preserved verbatim, alongside the GPL license file carried by
the pinned PureDOOM repository and the official id Software GPL release.
No proprietary game-data permission is inferred from either source license.

IZ2S Platform is a separately installed platform dependency. Its existing
AudioOut component performs initial setup and final close; the live PCM producer
and source data reside on the console. See README.md for the current finite
output-queue limitation. This source distribution does not include a launcher,
bootstrap or console firmware/SDK binary.

The offline OPL bank builder uses Chocolate Doom's DMX voice/register mapping
(id Software and Simon Howard) and Nuked OPL3 (Alexey Khokholov), both under
GPL-2.0-or-later. Their original notices remain in vendor/opl. The source snapshot
comes from Chocolate Doom commit 410d96855b5df5410ff591a90efeafa889119224.
The OPL renderer is a build tool; it is not a runtime PC sound service.

The pinned AudioOut backend is bundled with its complete MIT-licensed source
in dependencies/ims-gpu-pcm-cityfast/. It contains no demo music or game data.
