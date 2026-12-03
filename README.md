# PSP64 1.0.0

PSP64 is a Nintendo 64 emulator for PSP, based on DaedalusX64 and maintained by jorgechavezxyz. This is the first release line under the PSP64 name. The rebrand candidate is still undergoing emulator regression checks; the published v12 build remains the latest released package until those checks and the PSP 3000 review are complete.

Copyright (C) 2026 jorgechavezxyz

## Credits and license

PSP64 by jorgechavezxyz — based on DaedalusX64 (DaedalusX64 Team, StrmnNrmn), with fixes from mupen64plus; audio HLE by Azimer.

The original project and its notices remain intact. This derivative is released under GPL-2.0-or-later. See [copying.txt](Data/copying.txt) for the full license text. GBAdhoc was used as a design reference for the menu redesign; no GBAdhoc code was copied.

Upstream acknowledgements retained from the DaedalusX64 project:

- StrmnNrmn, DaedalusX64 Team, 71M, Azimer, Exophase, hlide, laxer3A, Lemmy, Lkb, Raphael, Schibo, Zilmar, Kreationz, Howard0Su, Salvy, Corn, Chilly Willy, Maxi_Jack, Wally, z2442, MasterFeizz, Xerpi, Rinnegatamante, TheOfficialFloW, TheMrIron2, mrneo240, re4thewin, motolegacy and fjtrujy.
- mupen64plus developers for the upstream fixes incorporated here.

Original project: [DaedalusX64](https://github.com/DaedalusX64/daedalus). PSP64 project: [github.com/jorgechavezxyz/daedalus](https://github.com/jorgechavezxyz/daedalus).

## Install on PSP

Copy `PSP/GAME/PSP64` from the package to the Memory Stick or PSP Go storage. Put your own `.z64`, `.n64` or `.v64` files in `PSP/GAME/PSP64/Roms`. PSP64 includes no ROM images. ARK users need homebrew high memory enabled to use the full memory available on PSP-2000/3000/Go.

When upgrading from DaedalusX64, copy `Roms/`, `SaveGames/`, `SaveStates/`, `ControllerConfigs/` and `Preferences` from the old `PSP/GAME/DaedalusX64` folder into `PSP/GAME/PSP64`. Keep a backup of saves before upgrading.

## Build

Use the PSPDEV toolchain and run:

```sh
export PSPDEV=$HOME/pspdev
export PATH=$PSPDEV/bin:$PATH
cmake -S . -B build-psp64 -DCMAKE_TOOLCHAIN_FILE=$PSPDEV/psp/share/pspdev.cmake -DCMAKE_BUILD_TYPE=Release
cmake --build build-psp64 -j8
cmake --install build-psp64 --prefix install-psp64
```

The PSP install tree is `install-psp64/PSP64`. Internal CPU, graphics and emulator identifiers retain their upstream names where changing them would create unnecessary churn.

## Regression workflow

`Tools/regress.sh <eboot-a> <eboot-b> <outdir> --seconds 45` runs paired PPSSPP interpreter checks with private run folders and writes `report.md`. By default it checks all 15 fixed-suite games from local `ppsspp-run/DaedalusX64/{Roms,Lib}` files. Repeat `--game <suite-name>` for a targeted run, for example `--game GoldenEye --game SM64`. Use matching autoload-enabled test builds for both sides. The regenerated v12 test control with capture logging is in `../results/baselines/v12-autoload-capture-2026-12-03/`; the v12 release EBOOT and original v12 test EBOOT remain unchanged. **The full Phase 0 gate is incomplete:** the script reports JPCSP recompiler, CPU-test and scripted UI reference checks as NOT RUN, and exits nonzero until those gates are integrated and pass.

PPSSPP cannot run Daedalus's dynarec, so recompiler changes require JPCSP or PSP hardware. No emulator results should be treated as real PSP verification.

## Current hardware status

The PSP64 rebrand and its new artwork have not yet been tested on hardware. Before a release, verify startup, menus, five minutes of play in three games, save-state save/load, synchronous and asynchronous audio, and the battery/clock header on a PSP 3000.
