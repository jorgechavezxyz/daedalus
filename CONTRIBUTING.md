# Contributing to PSP64

Copyright (C) 2026 jorgechavezxyz

PSP64 is a GPL-2.0-or-later derivative of DaedalusX64. Keep every upstream copyright and license notice, and include `copying.txt` with packages. Do not claim PSP64 created the original emulator.

## Build for PSP

```sh
export PSPDEV="$HOME/pspdev"
export PATH="$PSPDEV/bin:$PATH"
cmake -S . -B build-psp64-release \
  -DCMAKE_TOOLCHAIN_FILE="$PSPDEV/psp/share/pspdev.cmake" \
  -DCMAKE_BUILD_TYPE=Release
cmake --build build-psp64-release -j8
```

## Regression work

Build both EBOOTs with `DAEDALUS_AUTOLOAD=ON`, `DAEDALUS_PSP_USE_ME=OFF`, and the same test flags. Put all ROMs and outputs in local/private folders; never modify `ppsspp-run/` or overwrite stored baselines. The v12 A side is `../results/baselines/v12-shotlog-2026-12-03/EBOOT-test.PBP` (with its `daedalus.prx`).

Two tiers:

```sh
# Quick tier, on every change: 5 games (SM64, Mario Kart 64, Star Fox 64, Majora's Mask, GoldenEye), 30 s, about 2 minutes
Tools/regress.sh <eboot-a> <eboot-b> <new-empty-output-dir> --quick

# Full tier, before a change lands or a release: all 15 games, 45 s, about 8-10 minutes
Tools/regress.sh <eboot-a> <eboot-b> <new-empty-output-dir>
```

`--game <name>` (repeatable) runs chosen suite games while debugging. Neither the quick tier nor targeted runs substitute for the full suite before landing. The script reports the JPCSP, CPU and UI gates as NOT RUN and returns nonzero while those gates are missing.

How runs are isolated and parallelised:

- `--jobs N` (default 4) is the number of PPSSPP instances at once. A and B of each game start together, so both see the same host load; the B/A host-time ratio is measured under that shared load. `--jobs 1` runs A then B one at a time; use it to confirm a borderline speed result.
- Every instance gets its own staged folder and a private `HOME` with a copy of the user's PPSSPP settings, so instances never share or rewrite `~/.config/ppsspp`.
- The 15-second idle check (no PPSSPP or JPCSP running) runs once at the start. Before each later launch the harness does an instant check that ignores only the PIDs it started itself; if another session's emulator appears, remaining games are reported BLOCKED.
- Only the tested ROM is copied into a run folder and it is deleted after the run.

Save the complete report and screenshots under a new dated output directory. Never overwrite files in `results/`, `dist-*`, or existing archives.

Do not call a change fixed, faster, or release-ready unless the required matching A/B evidence supports that claim. Emulator results do not replace testing on a real PSP.
