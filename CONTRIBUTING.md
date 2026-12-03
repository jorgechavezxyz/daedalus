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

Build both EBOOTs with `DAEDALUS_AUTOLOAD=ON`, `DAEDALUS_PSP_USE_ME=OFF`, and the same test flags. Put all ROMs and outputs in local/private folders; never modify `ppsspp-run/` or overwrite stored baselines. The fixed PPSSPP interpreter suite is run with:

```sh
Tools/regress.sh <eboot-a> <eboot-b> <new-empty-output-dir> --seconds 45
```

Use repeated `--game <name>` arguments for a short targeted run while debugging. Targeted results do not substitute for the full 15-game suite. The script currently reports the JPCSP, CPU and UI gates as NOT RUN and returns nonzero while those gates are missing.

Before launching an emulator, confirm both PPSSPP and JPCSP have been idle for 15 seconds. Run only one emulator at a time. Save the complete report and screenshots under a new dated output directory. Never overwrite files in `results/`, `dist-*`, or existing archives.

Do not call a change fixed, faster, or release-ready unless the required matching A/B evidence supports that claim. Emulator results do not replace testing on a real PSP.
