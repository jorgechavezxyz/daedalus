# PSP64 compatibility status

Copyright (C) 2026 jorgechavezxyz

Candidate: PSP64 1.0.0, based on v12 commit `2ee0f50f`. This table records evidence for the current candidate only. A title marked “not measured” is not known to work or fail.

| Game | Candidate status | Measured speed | Notes |
|---|---|---:|---|
| Super Mario 64 | Not measured | — | No candidate A/B result yet. |
| Mario Kart 64 | Not measured | — | No candidate A/B result yet. |
| Star Fox 64 | Not measured | — | No candidate A/B result yet. |
| Majora's Mask | Not measured | — | Scene-change stutter remains open; no candidate before/after timing. |
| Ocarina of Time | Not measured | — | No candidate A/B result yet. |
| Banjo-Kazooie | Not measured | — | No candidate A/B result yet. |
| Donkey Kong 64 | Not measured | — | No candidate A/B result yet. |
| GoldenEye 007 | Diagnostic stop observed | — | PPSSPP diagnostic run returned home at VI 192 / PC `0x70000574`; register dump absent. This does not establish a recompiler result. |
| Paper Mario | Not measured | — | No candidate A/B result yet. |
| Conker's Bad Fur Day | Not measured | — | TLB-mapped dynarec intro stall remains open; candidate not measured. |
| Perfect Dark | Not measured | — | No candidate A/B result yet. |
| Yoshi's Story | Not measured | — | No candidate A/B result yet. |
| Resident Evil 2 | Not measured | — | Movie, title smear and viewport/skew issues remain open. |
| Gauntlet Legends | Partial; not playable | — | The self-branch guard advanced from the prior VI 448 hang to VI 576; the captured framebuffer was black. |
| Indiana Jones and the Infernal Machine | Not measured | — | Factor 5 rendering and MusyX v2 voice issues remain open. |

## Test coverage

- PPSSPP interpreter: targeted runs exist, but the candidate's full paired suite has not passed.
- JPCSP recompiler: not run through the current private harness.
- `n64-systemtest`, krom CPU suite and scripted UI reference pass: not run through the current harness.
- PSP 3000 hardware: untested for the PSP64 candidate. Any previous PSP numbers in `results/` describe earlier builds and are not candidate performance claims.

See [KNOWN_ISSUES.md](../KNOWN_ISSUES.md) and [the project handoff](../../results/ui-redesign/HANDOFF-codex.md) for open causes and next steps.
