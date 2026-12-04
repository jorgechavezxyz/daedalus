#!/bin/bash
# Copyright (C) 2026 jorgechavezxyz
# Timed PSP-display screenshots of one game in a private PPSSPP run (test builds with
# DAEDALUS_UI_SCRIPT). Never touches ppsspp-run/ or the user's PPSSPP settings.
#
#   Tools/capture.sh <eboot-dir> <rom-name-part> <seconds> <outdir> <shot-second>...
#
# Shots are taken at the given seconds after the script loads (about 15 s after launch).
# Writes <outdir>/shot_<s>.png, autoload.log and ui_script.log. Set INPUT=<file> to use
# an autoload_input.txt (N64 pad script by VI), RSPLOG=1 to log every RSP task, RAMDUMP=1 to
# write run/DaedalusX64/rdram_stall.bin (8MB, native-endian words) when graphics tasks stop,
# WATCH="<hex addr> <hex len>" to log every interpreter store into that range (pc, value, VI).
# DYNAREC=1 runs with the dynarec instead of the interpreter.
set -eu
EB=$(cd "$1" && pwd); ROMPART=$2; SECS=$3; OUT=$4; shift 4
ROOT=$HOME/Documents/daedalus-port
TEMPLATE=$ROOT/ppsspp-run/DaedalusX64
FONTS=$ROOT/jpcsp/Jpcsp.app/Contents/Resources/Java/flash0/font
[ -e "$OUT" ] && { echo "output exists: $OUT" >&2; exit 2; }
ROM=$(ls "$TEMPLATE"/Roms/*"$ROMPART"* "$TEMPLATE"/Lib/*"$ROMPART"* 2>/dev/null | head -1)
[ -n "$ROM" ] || { echo "no ROM matching $ROMPART" >&2; exit 2; }
mkdir -p "$OUT"; OUT=$(cd "$OUT" && pwd)
D=$OUT/run/DaedalusX64
rsync -a --exclude Roms --exclude Lib --exclude '*.prx' --exclude EBOOT.PBP --exclude ScreenShots \
  --exclude DisplayLists --exclude 'autoload*' --exclude '*.log' --exclude 'ui_*' --exclude fb.ppm "$TEMPLATE"/ "$D"/
cp "$EB"/EBOOT.PBP "$D"/; cp "$EB"/*.prx "$D"/ 2>/dev/null || true
cp "$FONTS"/ltn4.pgf "$FONTS"/ltn8.pgf "$D"/Resources/
mkdir -p "$D"/Roms; cp -L "$ROM" "$D"/Roms/
rm -rf "$D"/SaveGames/Cache
MODE=interp; [ -n "${DYNAREC:-}" ] && MODE=dynarec	# DYNAREC=1: run with the dynarec
printf "Roms/%s\n%s\naudio\n%s\n%s\n%s\n" "$(basename "$ROM")" "$MODE" "${RSPLOG:+rsplog}" "${RAMDUMP:+ramdump}" "${WATCH:+watch $WATCH}" > "$D"/autoload.txt
[ -n "${INPUT:-}" ] && cp "$INPUT" "$D"/autoload_input.txt
[ -n "${DYNMASK:-}" ] && echo "$DYNMASK" > "$D"/dynmask.txt	# test builds: hex mask of dynarec op groups to interpret
: > "$D"/ui_script.txt
for s in "$@"; do echo "$(( s * 60 )) SHOT s$s" >> "$D"/ui_script.txt; done
H=$OUT/home/.config/ppsspp/PSP/SYSTEM; mkdir -p "$H"
cp "$HOME"/.config/ppsspp/PSP/SYSTEM/ppsspp.ini "$HOME"/.config/ppsspp/PSP/SYSTEM/controls.ini "$H"/
# PPSSPP_CPUCORE=0|1|2 sets PPSSPP's own PSP CPU core (interpreter, JIT, IR) for this run only.
[ -n "${PPSSPP_CPUCORE:-}" ] && sed -i '' "s/^CPUCore = .*/CPUCore = $PPSSPP_CPUCORE/" "$H"/ppsspp.ini
# PPSSPP_STRICT=1: stop on invalid memory accesses like a real PSP (the default config ignores them).
[ -n "${PPSSPP_STRICT:-}" ] && sed -i '' "s/^IgnoreBadMemAccess = .*/IgnoreBadMemAccess = False/" "$H"/ppsspp.ini
# Only this tool's own emulator may run: refuse if any other is active.
if pgrep -f "[P]PSSPPSDL" >/dev/null || pgrep -f "[r]un-jpcsp" >/dev/null; then echo "another emulator is running" >&2; exit 3; fi
(cd "$D" && HOME=$OUT/home exec /Applications/PPSSPPSDL.app/Contents/MacOS/PPSSPPSDL "$D"/EBOOT.PBP > "$OUT"/ppsspp.log 2>&1) &
PID=$!
sleep "$SECS"; kill $PID 2>/dev/null || true; sleep 2; kill -9 $PID 2>/dev/null || true
for s in "$@"; do [ -f "$D/ui_s$s.ppm" ] && sips -s format png "$D/ui_s$s.ppm" --out "$OUT/shot_$s.png" >/dev/null; done
cp "$D"/autoload.log "$D"/ui_script.log "$OUT"/ 2>/dev/null || true
rm -rf "$D"/Roms "$D"/ui_*.ppm
ls "$OUT"/shot_*.png 2>/dev/null
