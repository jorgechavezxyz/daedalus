# Known issues and findings (PSP64 worktree, 2026-12-03)

All testing is in emulators (PPSSPP interpreter, JPCSP recompiler). Nothing since 2026-11-21 has run on a real PSP.

## Open bugs
- **Real PSP crash (2026-12-03, PSP-3000, ARK 5, extra RAM on): Super Mario 64 and Mario Kart 64 boot briefly, then
  the PSP powers off.** With the dynarec disabled it crashes immediately on launch. The release build from before
  2026-12-03 (df7332e8) crashes the same way, so the cause is older than this week's changes; last known hardware
  test was 2026-11-21. Never reproduced in PPSSPP (also not with IgnoreBadMemAccess off: capture.sh PPSSPP_STRICT=1).
  Release builds now install the crash screen and write exception.txt automatically; the first report was lost
  because the dump itself faulted (kuKernelGetModel returned a model past the table), fixed. Next: run SM64 in the
  "PSP64 diag" app on the card (b/w crash photo + exception.txt). Suspects: Media Engine code (not emulated by
  PPSSPP), the ROM-browser launch path of release builds (tests use autoload), cache coherency.
- n64-systemtest aborts with an exception storm after "64 bit with odd indices conversions (half mode)" (interpreter).
  Regression since v10 (8f09172e, Status.FR=1); v9 finishes. Trace: with FR=1 still set, execution reaches an unrelated
  test routine that faults on purpose. Source of the corrupted state not found.
- Recompiler BEQ/BNE/SLT/SLTU/SLTI/SLTIU currently use low-word comparisons in their active code paths; a
  proposed 64-bit patch is saved outside the tree (`night-cmp64.patch`) and remains unvalidated. JPCSP testing
  previously matched six games; GoldenEye differed (one shot 11.9%, 5952 vs 3904 VIs), with cause unexamined.
  Do not treat the proposed patch as a fix until it is tested against regressions.
- The dynarec hung at boot under PPSSPP's JIT and IR cores (SM64 at pc 0x80000170 by VI 128; earlier runs saw
  0x70000574). Fixed 2026-12-03: jump patching read its own generated code back, and those emulators return a
  block marker opcode for the first word of each block they compile, so an exit jump was misread as a branch
  and corrupted. The code is now cache-invalidated before it is read, and the stuff-to-do stub tests the flag
  instead of being patched in place. SM64 now runs with the dynarec in PPSSPP (VI 2048 in 38 s, title screen;
  frames identical to PPSSPP's interpreter core). capture.sh: DYNAREC=1, PPSSPP_CPUCORE=0|1|2.
- A "corrupt spiky Mario head" seen once with the dynarec turned out to be SM64's own idle face animation
  (head turned, nose/cap stretched, sparkle stars): the interpreter shows the same poses over a longer run.
  Dynarec and interpreter reach a given animation frame at different VIs, so compare series, not one shot.
- Factor 5 graphics (Indiana Jones, Battle for Naboo): branch f5-ucode, uncommitted. Intros draw in PPSSPP; some
  frames washed out or white (not compared with a reference); gameplay untested; debug counters still in.
- Resident Evil 2 (2026-12-03, 3b9be6e5 + f995f13f): video ucodes are ported and routed by ucode checksum; the resize
  ucode (0x450f) produces a correct 436-wide screen in RDRAM, which the game copies with a 512-wide S2DEX BgCopy used as
  a linear memcpy. Drawing that copy at the VI width makes the legal screen readable in PPSSPP (was sheared noise).
  f18d13e7: the copy ignores the game's scissor, so the logo is no longer cut off. 416fb83a: the interpreter now skips
  RE2's counting idle loop (`b self; daddiu a0,a0,1`), so it runs at ~58 VI/s instead of 5.6. 8137029f: the DP
  interrupt of an HLE graphics task now arrives 4000 cycles after the task, after its SP interrupt (as in mupen64plus);
  RE2's scheduler lost the early DP and stopped after the legal screen. 9bcbeae3: the linear copy takes any VI width
  (320 title, 436 legal, 596 rooms), draws in 256x256 tiles and reconverts the source every time; the 596-wide rooms
  were skewed (the "whole game skewed" report) and the title/room backgrounds stayed garbled from the texture cache.
  PPSSPP interpreter, no input: legal screen, violence warning, intro FMV (decoded, see below), title menu and the
  attract demo (R.P.D. hall and statue room with 3D characters and dialogue) now render. Still open: the intro FMV is
  decoded (0x3b44/0x3d84 run ~260 frames) but never shown, since the frames go straight to RDRAM; during a room
  change a few tiles can show undecoded data for a frame; gameplay with input and audio (MusyX) untested; the
  reconversion costs ~2% in the interpreter; the dynarec skips it too since 2026-12-03 (`SHACK_COUNTLOOP`: RE2 in PPSSPP's JIT core VI 3200 -> 3648 and flips 1192 -> 1640 in 68 s, same title screen; SM64 unchanged).
- Gauntlet Legends streams its display list: a no-push `G_DL` to itself (`DE010000` at `0x00211B58`) parks the RSP until the CPU rewrites that command with a no-op. Fixed 2026-12-03 (6c8737ee): the list is suspended there and resumed on a later VI once the command changes. PPSSPP interpreter now shows the title/licence screen with the 3D cube at ~65 s (was black; v12 hung at VI 448). The interpreter slowness after VI 448 was an unskipped `j self; nop` idle loop (the interpreter's J speedhack was commented out); enabled 2026-12-03, now ~21 VI/s there (VI 1024 at 63 s, was VI 512 at 50 s). Still gameplay and audio (MusyX) untested, and no JPCSP or PSP run yet.
- A fresh PPSSPP interpreter run of the rebuilt v12 test control (with capture logging) reproduced the VI 448 stall at PC `0xE009F64C`; it captured one screenshot request at VI 300, triggered at VI 450, and did not advance afterward. The existing PSP64 test build previously reached VI 576 with the GBI1 guard but still rendered a black framebuffer. There is no passing visual result yet.
- The automated `Tools/regress.py` launch path is not usable in this Codex sandbox: direct `Popen` exits in about 0.4 seconds after PPSSPP's Vulkan probe and never writes `autoload.log`. Opening the same staged EBOOT through PPSSPP's UI starts it correctly. The sandbox also blocks `pgrep`/`ps` process inspection; Activity Monitor was used to verify idle state. No paired automated A/B result has been collected here.
- Ocarina of Time hung under the overnight test script, with and without the fixes; likely a shared save file in the
  script, not confirmed.

- First start without a `Roms` or `SaveStates` folder ended the program ~2 s after boot. Fixed 2026-12-03 (a9c29991).
- Savestate load list showed "Empty slot" / wrong previews and Triangle-delete did nothing. Fixed 2026-12-03 (a2c0d456), checked in PPSSPP with fixture slots.
- Paper Mario is not hung in the PPSSPP interpreter. With the J idle-loop skip (2026-12-03) it reaches VI 1152 in 45 s there (was 256, ~6 VI/s), Its black suite screenshots were a harness problem, not the game: see the screenshot entry below.

- In-emulator screenshots (`ScreenShots/<game>/sd*.png`, used by `Tools/regress.py`) were always black under PPSSPP: `SaveScreenshot` read VRAM directly, and PPSSPP keeps rendered frames on the host GPU until a GE block transfer. Fixed 2026-12-03: the frame is copied to RAM with `sceGuCopyImage` first. Earlier regress reports' "shot diffs 0.0%" compared black images, so those rows checked speed, audio and saves only (capture.sh UI shots were real). A same-build full-suite run now gives 15/15 PASS with 22 of 44 shots showing real frames; the rest are genuinely black moments (e.g. SM64 fades).

## Not verified
- Savestate save/load with the FPR upper halves.
- Perfect Dark denormal fix (JPCSP has no flush-to-zero).
- Real hardware, and any speed effect there.

## Ideas for later
- Keep doubles compiled for games that switch Status.FR (today: interpreted after the first switch).
- Two prebuilt FPR pointer tables to make mode switches cheaper (Donkey Kong 64 switched ~86,000 times in one run).
- Save the VM package setup for JPCSP as a script.
