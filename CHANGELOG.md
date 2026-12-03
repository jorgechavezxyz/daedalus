# Changelog

Copyright (C) 2026 jorgechavezxyz

This file records PSP64 work. PSP64 remains a GPL-2.0-or-later derivative; see [copying.txt](copying.txt) and keep all upstream notices.

## PSP64 1.0.0 candidate — not released

- Rebranded user-facing PSP build metadata, install folder, docs and package naming as PSP64; creator credit is `jorgechavezxyz`.
- Applied the logo supplied by the project owner to the application art and PSP icons.
- Added a GBI1 no-push self-branch guard after a Gauntlet Legends trace exposed a list that did not return. The test advanced past its prior hang point, but the framebuffer stayed black; this is a partial mitigation, not a game fix.
- Added private PPSSPP regression staging, per-shot VI logging, audio/save/watchdog evidence collection, and targeted game selection. The runner currently covers only the PPSSPP interpreter; the full Phase 0 gate is incomplete.
- GoldenEye still returns to PPSSPP's home screen around VI 192 at PC `0x70000574` in the recorded diagnostic run. Its cause is unknown.

No PSP64 release package has been published. The released v12 package remains the latest published build.
