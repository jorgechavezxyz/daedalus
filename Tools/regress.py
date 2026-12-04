#!/usr/bin/env python3
# Copyright (C) 2026 jorgechavezxyz
"""Run a short paired PPSSPP interpreter regression pass for two EBOOTs.

This uses private staged run folders. It never changes the shared ppsspp-run
folder. The JPCSP backend and CPU test suites are tracked in the report as
separate gates because their current runners still target shared emulator
mounts and are not safe to launch from this harness yet.
"""
from __future__ import annotations

import argparse
import hashlib
from pathlib import Path
import re
import shutil
import os
import subprocess
import sys
import threading
import time
from concurrent.futures import ThreadPoolExecutor


ROOT = Path.home() / "Documents/daedalus-port"
TEMPLATE = ROOT / "ppsspp-run/DaedalusX64"
PPSSPP = Path("/Applications/PPSSPPSDL.app/Contents/MacOS/PPSSPPSDL")
PNG_DIFF = Path(__file__).with_name("png_diff.py")
USER_PPSSPP_SYSTEM = Path.home() / ".config/ppsspp/PSP/SYSTEM"
# Quick tier: one game per major graphics/audio path, used on every change.
QUICK_GAMES = ("SM64", "Mario Kart 64", "Star Fox 64", "Majora's Mask", "GoldenEye")
# PIDs of emulators this harness started; anything else running is foreign.
OUR_PIDS: set[int] = set()
OUR_PIDS_LOCK = threading.Lock()


def shot_vis(seconds: int) -> tuple[int, ...]:
    # Interpreter runs reach roughly VI 12-30 per second; keep every capture reachable.
    return tuple(round(seconds * 2.5 * k) for k in range(1, 6))
GAMES = [
    ("SM64", "Super Mario 64"),
    ("Mario Kart 64", "Mario Kart 64"),
    ("Star Fox 64", "Star Fox 64"),
    ("Majora's Mask", "Majora's Mask"),
    ("Ocarina of Time", "Ocarina of Time"),
    ("Banjo-Kazooie", "Banjo-Kazooie"),
    ("Donkey Kong 64", "Donkey Kong 64"),
    ("GoldenEye", "GoldenEye 007"),
    ("Paper Mario", "Paper Mario"),
    ("Conker", "Conker"),
    ("Perfect Dark", "Perfect Dark"),
    ("Yoshi's Story", "Yoshi's Story"),
    ("Resident Evil 2", "Resident Evil 2"),
    ("Gauntlet Legends", "Gauntlet Legends"),
    ("Indiana Jones", "Indiana Jones"),
]


def find_rom(name: str) -> Path | None:
    roots = [TEMPLATE / "Roms", TEMPLATE / "Lib"]
    matches = [p for root in roots if root.is_dir() for p in root.iterdir()
               if p.is_file() and name.casefold() in p.name.casefold()]
    return sorted(matches, key=lambda p: (p.parent.name != "Lib", p.name.casefold()))[0] if matches else None


def sha256(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for block in iter(lambda: f.read(1024 * 1024), b""):
            h.update(block)
    return h.hexdigest()


def foreign_emulators() -> list[str]:
    """Emulators running that this harness did not start (instant check)."""
    found = []
    for pattern in ("[P]PSSPPSDL", "[r]un-jpcsp"):
        r = subprocess.run(["pgrep", "-f", pattern], capture_output=True, text=True)
        if r.returncode not in (0, 1):
            return [f"process check failed ({pattern}): {r.stderr.strip()}"]
        with OUR_PIDS_LOCK:
            found += [f"{pattern} pid {pid}" for pid in r.stdout.split() if int(pid) not in OUR_PIDS]
    return found


def private_home(base: Path) -> Path:
    """A HOME with a copy of the user's PPSSPP settings, so instances never share or rewrite the real config."""
    system = base / ".config/ppsspp/PSP/SYSTEM"
    system.mkdir(parents=True, exist_ok=True)
    for name in ("ppsspp.ini", "controls.ini"):
        if (USER_PPSSPP_SYSTEM / name).is_file():
            shutil.copy2(USER_PPSSPP_SYSTEM / name, system / name)
    return base


def idle_check() -> bool:
    # The bracketed patterns avoid matching this check's own command line.
    for pattern in ("[P]PSSPPSDL", "[r]un-jpcsp"):
        r = subprocess.run(["pgrep", "-f", pattern], capture_output=True, text=True)
        if r.returncode == 0:
            print(f"Emulator still running ({pattern}); refusing to start another.", file=sys.stderr)
            return False
        if r.returncode not in (1,):
            print(f"Cannot verify emulator state ({pattern}): {r.stderr.strip()}", file=sys.stderr)
            return False
    for _ in range(15):
        time.sleep(1)
        for pattern in ("[P]PSSPPSDL", "[r]un-jpcsp"):
            r = subprocess.run(["pgrep", "-f", pattern], capture_output=True, text=True)
            if r.returncode != 1:
                print(f"Emulator activity or process check error ({pattern}); refusing to start.", file=sys.stderr)
                return False
    return True


def stage(template: Path, target: Path, eboot: Path, rom: Path, shots: tuple[int, ...]) -> None:
    shutil.copytree(template, target, ignore=shutil.ignore_patterns(
        "EBOOT.PBP", "*.prx", "autoload*", "*.log", "fb.ppm", "frag.bin", "ScreenShots", "DisplayLists",
        "Roms", "Lib"))  # never copy the ROM library (Lib holds symlinks that copytree would expand)
    shutil.copy2(eboot, target / "EBOOT.PBP")
    for prx in eboot.parent.glob("*.prx"):
        shutil.copy2(prx, target / prx.name)
    # Keep a test-specific ROM directory so identical filenames can be used
    # without mutating the user's shared ROM folders.
    (target / "Roms").mkdir(exist_ok=True)
    dest_rom = target / "Roms" / rom.name
    if rom.resolve() != dest_rom.resolve():
        shutil.copy2(rom, dest_rom)
    (target / "SaveGames" / "Cache").mkdir(parents=True, exist_ok=True)
    # Separate A/B runs start with the same clean per-game HLE-cache state.
    cache = target / "SaveGames" / "Cache"
    if cache.exists():
        shutil.rmtree(cache)
    cache.mkdir(parents=True, exist_ok=True)
    (target / "autoload.txt").write_text(f"Roms/{rom.name}\ninterp\naudio\n", encoding="utf-8")
    (target / "autoload_input.txt").write_text(
        "".join(f"{vi} {vi} SHOT\n" for vi in shots),
        encoding="utf-8")


def run_case(eboot: Path, rom: Path, out: Path, seconds: int, shots_vi: tuple[int, ...]) -> dict[str, object]:
    out.mkdir(parents=True, exist_ok=True)
    run_dir = out / "run" / "DaedalusX64"
    stage(TEMPLATE, run_dir, eboot, rom, shots_vi)
    env = dict(os.environ, HOME=str(private_home(out / "home")))
    log_path = out / "ppsspp.log"
    start = time.monotonic()
    with log_path.open("wb") as log:
        proc = subprocess.Popen([str(PPSSPP), str(run_dir / "EBOOT.PBP")], cwd=run_dir, env=env,
                                stdout=log, stderr=subprocess.STDOUT)
        with OUR_PIDS_LOCK:
            OUR_PIDS.add(proc.pid)
        try:
            proc.wait(timeout=seconds)
            elapsed = time.monotonic() - start
            status = (f"early-exit-{proc.returncode}" if elapsed < 2.0 else
                      ("exit" if proc.returncode else "exit-0"))
        except subprocess.TimeoutExpired:
            proc.terminate()
            try:
                proc.wait(timeout=5)
            except subprocess.TimeoutExpired:
                proc.kill()
                proc.wait()
            status = "duration-complete"
        with OUR_PIDS_LOCK:
            OUR_PIDS.discard(proc.pid)
    elapsed = time.monotonic() - start
    # Drop the staged ROM copy so a full suite does not fill the disk.
    shutil.rmtree(run_dir / "Roms", ignore_errors=True)
    autolog = (run_dir / "autoload.log").read_text(errors="replace") if (run_dir / "autoload.log").exists() else ""
    vis = [(int(vi), int(ms)) for vi, ms in re.findall(r"^vi=(\d+).*?host_ms=(\d+)", autolog, flags=re.M)]
    shots_root = run_dir / "ScreenShots"
    shots = sorted(shots_root.rglob("sd*.png"), key=lambda p: int(re.search(r"sd(\d+)\.png$", p.name).group(1))) if shots_root.exists() else []
    shot_triggers = [(int(requested), int(triggered)) for requested, triggered in
                     re.findall(r"^shot requested_vi=(\d+) triggered_vi=(\d+)", autolog, flags=re.M)]
    audio = re.findall(r"^audio sig=([0-9a-fA-F]+)/([0-9a-fA-F]+)/([0-9a-fA-F]+) ops=([0-9a-fA-F]+)$", autolog, flags=re.M)
    audio_seen = any(int(ops, 16) != 0 for _, _, _, ops in audio)
    saves = run_dir / "SaveGames"
    save_hashes = {str(p.relative_to(saves)): sha256(p) for p in saves.rglob("*") if p.is_file() and "Cache" not in p.parts}
    watchdog = [(pc.lower(), int(vi)) for pc, vi in re.findall(r"^wd pc=([0-9a-fA-F]+).*?vis=(\d+)", autolog, flags=re.M)]
    # Stalled = no new VI for the last 8 watchdog samples (16 s). Slow games such as Paper
    # Mario in the interpreter take ~10 s per 64 VIs, so a shorter window gives false stalls.
    stalled = (len(watchdog) >= 8 and
               len({vi for _, vi in watchdog[-8:]}) == 1)
    return {"status": status, "seconds": round(elapsed, 2), "last_vi": vis[-1][0] if vis else None,
            "host_ms": vis[-1][1] if vis else None, "milestones": vis, "shots": shots,
            "shot_triggers": shot_triggers,
            "watchdog_pc": watchdog[-1][0] if watchdog else "unavailable",
            "watchdog_vi": watchdog[-1][1] if watchdog else None,
            "watchdog_samples": len(watchdog), "stalled": stalled,
            "audio_hash": hashlib.sha256("\n".join("/".join(row) for row in audio).encode()).hexdigest() if audio_seen else "unavailable",
            "audio_rows": ["/".join(row) for row in audio] if audio_seen else [],
            "save_hashes": save_hashes, "autoload": autolog, "run_dir": run_dir}


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("eboot_a", type=Path)
    ap.add_argument("eboot_b", type=Path)
    ap.add_argument("outdir", type=Path)
    ap.add_argument("--seconds", type=int, help="run length per build/game (default 45, or 30 with --quick)")
    ap.add_argument("--quick", action="store_true", help="quick tier: " + ", ".join(QUICK_GAMES) + " at 30 s")
    ap.add_argument("--jobs", type=int, default=4,
                    help="emulators at once (default 4). Each game runs A and B together; 1 = A then B, one at a time")
    ap.add_argument("--game", action="append", choices=[label for label, _ in GAMES],
                    help="run only this fixed-suite game (repeat to select several); default is all 15")
    ap.add_argument("--allow-missing", action="store_true", help="record unavailable suite ROMs as SKIP and run available games")
    ap.add_argument("--preflight", action="store_true", help="write a readiness report without starting an emulator")
    args = ap.parse_args()
    if args.quick and not args.game:
        args.game = list(QUICK_GAMES)
    if args.seconds is None:
        args.seconds = 30 if args.quick else 45
    if args.jobs < 1:
        ap.error("--jobs must be at least 1")
    shots_vi = shot_vis(args.seconds)
    a, b = args.eboot_a.expanduser().resolve(), args.eboot_b.expanduser().resolve()
    out = args.outdir.expanduser().resolve()
    errors = []
    for e in (a, b):
        if not e.is_file(): errors.append(f"Missing EBOOT: {e}")
    if a.is_file() and b.is_file() and sha256(a) == sha256(b):
        errors.append("Build A and Build B are byte-identical; refusing to report an A/B result.")
    if not TEMPLATE.is_dir(): errors.append(f"Missing private-run source template: {TEMPLATE}")
    if not args.preflight and not PPSSPP.is_file(): errors.append(f"Missing PPSSPP executable: {PPSSPP}")
    if out.exists() and any(out.iterdir()): errors.append(f"Output directory is not empty: {out}")
    found = [(label, find_rom(pattern)) for label, pattern in GAMES
             if not args.game or label in args.game]
    missing = [label for label, rom in found if rom is None]
    if missing and not args.allow_missing:
        errors.append("Missing suite ROMs: " + ", ".join(missing) + ". Add user-owned ROM files locally; this tool does not fetch ROMs.")
    if errors:
        print("\n".join(errors), file=sys.stderr)
        return 2
    out.mkdir(parents=True, exist_ok=True)
    scope = ("quick tier: " + ", ".join(label for label, _ in found)) if args.quick else ("targeted: " + ", ".join(label for label, _ in found)) if args.game else "full fixed suite (15 games)"
    if args.preflight:
        report = ["# PSP64 regression preflight", "", f"Suite scope: {scope}", f"Build A: `{a}`", f"Build B: `{b}`", "",
                  "| Game | Local ROM |", "|---|---|"]
        report += [f"| {label} | {'available: ' + str(rom) if rom else 'MISSING'} |" for label, rom in found]
        report += ["", f"PPSSPP executable: {'available' if PPSSPP.is_file() else 'missing'}",
                   "JPCSP backend: not yet isolated from the shared emulator mount.",
                   "CPU test and scripted UI gates: not yet wired into the paired runner.",
                   "No emulator was started by this preflight.", ""]
        (out / "preflight.md").write_text("\n".join(report), encoding="utf-8")
        print(out / "preflight.md")
        return 0 if not missing else 1
    if not args.preflight and not idle_check():
        return 3
    blocked = threading.Event()

    def compare(label: str, rom: Path | None) -> tuple:
        if rom is None:
            return (label, "SKIP", "ROM unavailable", "—", "—", "—", "—")
        # Instant check before each launch: refuse if another session's emulator appeared.
        foreign = foreign_emulators()
        if foreign:  # a sibling run may be between Popen and registering its PID
            time.sleep(1)
            foreign = foreign_emulators()
        if foreign or blocked.is_set():
            blocked.set()
            return (label, "BLOCKED", "foreign emulator running: " + (", ".join(foreign) or "earlier block"), "—", "—", "—", "—")
        game_dir = out / re.sub(r"[^A-Za-z0-9_-]+", "_", label)
        if args.jobs == 1:
            ares = run_case(a, rom, game_dir / "A", args.seconds, shots_vi)
            if foreign_emulators():
                blocked.set()
                return (label, "BLOCKED", "foreign emulator appeared between A and B", "—", "—", "—", "—")
            bres = run_case(b, rom, game_dir / "B", args.seconds, shots_vi)
        else:
            # A and B run at the same time so both see the same host load.
            with ThreadPoolExecutor(2) as pair:
                fa = pair.submit(run_case, a, rom, game_dir / "A", args.seconds, shots_vi)
                fb = pair.submit(run_case, b, rom, game_dir / "B", args.seconds, shots_vi)
                ares, bres = fa.result(), fb.result()
        shot_diffs = []
        # Shots fire on the game's next controller poll, so requests made before the game
        # polls collapse into one capture. Align on the captures that actually happened.
        trig_a = sorted({t for _, t in ares["shot_triggers"]})
        trig_b = sorted({t for _, t in bres["shot_triggers"]})
        # A capture requested while the previous one is still being written is dropped, so
        # the file count can be below the trigger count; it is the same on both sides when
        # the triggers match.
        shots_aligned = (len(trig_a) == len(trig_b) >= 1 and
                         all(abs(x - y) <= 16 for x, y in zip(trig_a, trig_b)) and
                         len(ares["shots"]) == len(bres["shots"]) >= 1)
        n_pairs = len(ares["shots"])
        if shots_aligned:
            for i, (x, y) in enumerate(zip(ares["shots"], bres["shots"])):
                # The last capture can be cut off when the run is stopped while PPSSPP writes it.
                if i == n_pairs - 1 and n_pairs > 1 and (x.stat().st_size == 0 or y.stat().st_size == 0):
                    shot_diffs.append(f"skipped {x.name}: empty file on one side (run ended while writing)")
                    n_pairs -= 1
                    continue
                cmp = subprocess.run([sys.executable, str(PNG_DIFF), str(x), str(y)], capture_output=True, text=True)
                shot_diffs.append(cmp.stdout.strip() if cmp.returncode == 0 else "diff-error")
        else:
            shot_diffs.append(f"unaligned captures: files {len(ares['shots'])}/{len(bres['shots'])}, triggers {ares['shot_triggers']}/{bres['shot_triggers']}")
        parsed = [re.search(r"mean_abs=([0-9.]+) changed=([0-9.]+)%", d) for d in shot_diffs if not d.startswith("skipped ")]
        screenshot_ok = shots_aligned and len(parsed) == n_pairs and all(m and float(m.group(1)) <= 1.0 and float(m.group(2)) <= 1.0 for m in parsed)
        common_vis = sorted(set(vi for vi, _ in ares["milestones"]) & set(vi for vi, _ in bres["milestones"]))
        common_vi = common_vis[-1] if common_vis else None
        host_a = next((ms for vi, ms in reversed(ares["milestones"]) if vi == common_vi), None)
        host_b = next((ms for vi, ms in reversed(bres["milestones"]) if vi == common_vi), None)
        host_ratio = (host_b / host_a) if host_a and host_b else None
        host_ok = host_ratio is not None and host_ratio <= 1.02
        # No audio task in the window on either side is "n/a", not a difference.
        # Compare only the samples both runs reached: a run that logs one more 64-VI sample is not
        # an audio difference.
        n_audio = min(len(ares["audio_rows"]), len(bres["audio_rows"]))
        audio_state = ("n/a (no audio on either side)" if ares["audio_hash"] == bres["audio_hash"] == "unavailable" else
                       "same" if ares["audio_hash"] == bres["audio_hash"] else
                       f"same over the {n_audio} common samples" if n_audio > 0 and ares["audio_rows"][:n_audio] == bres["audio_rows"][:n_audio] else
                       "diff")
        audio_ok = audio_state != "diff"
        saves_ok = ares["save_hashes"] == bres["save_hashes"]
        status = "PASS" if (ares["status"] == bres["status"] == "duration-complete" and
                           not ares["stalled"] and not bres["stalled"] and common_vi is not None and
                           ares["watchdog_samples"] >= 3 and bres["watchdog_samples"] >= 3 and
                           host_ok and screenshot_ok and audio_ok and saves_ok) else "REVIEW"
        shots_a = ", ".join(str(p.relative_to(out)) for p in ares["shots"]) or "none"
        shots_b = ", ".join(str(p.relative_to(out)) for p in bres["shots"]) or "none"
        detail = (f"shot diffs: {'; '.join(shot_diffs) or 'none'}; screenshots A: {shots_a}; screenshots B: {shots_b}; "
                  f"watchdog PC/VI A/B: {ares['watchdog_pc']}/{ares['watchdog_vi']} / {bres['watchdog_pc']}/{bres['watchdog_vi']}; "
                  f"watchdog samples A/B: {ares['watchdog_samples']} / {bres['watchdog_samples']}; "
                  f"stalled: {ares['stalled']}/{bres['stalled']}; "
                  f"capture triggers A/B: {ares['shot_triggers']} / {bres['shot_triggers']}; "
                  f"common VI: {common_vi}; host ms A/B there: {host_a} / {host_b}; B/A elapsed ratio: {host_ratio}; "
                  f"audio hash: {audio_state}; "
                  f"save files: {len(ares['save_hashes'])}/{len(bres['save_hashes'])}; saves: {'same' if saves_ok else 'diff'}")
        return (label, status, detail, f"{ares['last_vi']} / {bres['last_vi']}", f"{ares['host_ms']} / {bres['host_ms']} ms", f"{ares['seconds']} / {bres['seconds']} s", f"{ares['status']} / {bres['status']}")

    started = time.monotonic()
    with ThreadPoolExecutor(max(1, args.jobs // 2)) as pool:
        rows = list(pool.map(lambda item: compare(*item), found))
    total_minutes = (time.monotonic() - started) / 60

    report = ["# PSP64 paired regression report", "", f"Suite scope: {scope}  ", f"Build A: `{a}`  ", f"Build B: `{b}`  ",
              f"Backend: PPSSPP interpreter; run duration target: {args.seconds}s per build/game; screenshots at VI {', '.join(map(str, shots_vi))}.  ",
              f"Emulators at once: {args.jobs} ({'A then B' if args.jobs == 1 else 'A and B of each game run together'}); total time {total_minutes:.1f} min.", "",
              "| Game | Result | VI A/B | host_ms A/B | wall seconds A/B | run status A/B | Notes |",
              "|---|---|---:|---:|---:|---|---|"]
    report += [f"| {name} | {status} | {vi} | {host} | {wall} | {run} | {note.replace('|','/')} |" for name, status, note, vi, host, wall, run in rows]
    required_gates = {
        "JPCSP recompiler suite": False,
        "n64-systemtest and krom CPU suites": False,
        "scripted UI reference comparison": False,
    }
    overall = "PASS" if rows and all(row[1] == "PASS" for row in rows) and all(required_gates.values()) else "INCOMPLETE"
    report += ["", f"## Overall Phase 0 result: {overall}", "",
               "PPSSPP game rows report only that backend's paired observations. The full gate remains INCOMPLETE until every required gate below runs.",
               "", "## Additional required gates", "", "- JPCSP recompiler: NOT RUN (the checked-in runner is hard-wired to the shared emulator mount; a private adapter is required).",
               "- n64-systemtest and krom CPU tests: NOT RUN by this pass.", "- Scripted UI menu/pause references: NOT RUN by this pass.",
               "- This PPSSPP pass tests only ROMs present in the local template. `SKIP` is not a pass.",
               "- A `PASS` means the paired emulator observations met this script's thresholds; it does not replace real PSP testing.", ""]
    (out / "report.md").write_text("\n".join(report), encoding="utf-8")
    print(out / "report.md")
    return 0 if overall == "PASS" else 1


if __name__ == "__main__":
    raise SystemExit(main())
