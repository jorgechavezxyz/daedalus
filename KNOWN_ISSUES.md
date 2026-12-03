# Known issues and findings (PSP64 worktree, 2026-12-03)

All testing is in emulators (PPSSPP interpreter, JPCSP recompiler). Nothing since 2026-11-21 has run on a real PSP.

## Open bugs
- n64-systemtest aborts with an exception storm after "64 bit with odd indices conversions (half mode)" (interpreter).
  Regression since v10 (8f09172e, Status.FR=1); v9 finishes. Trace: with FR=1 still set, execution reaches an unrelated
  test routine that faults on purpose. Source of the corrupted state not found.
- Recompiler BEQ/BNE/SLT/SLTU/SLTI/SLTIU currently use low-word comparisons in their active code paths; a
  proposed 64-bit patch is saved outside the tree (`night-cmp64.patch`) and remains unvalidated. JPCSP testing
  previously matched six games; GoldenEye differed (one shot 11.9%, 5952 vs 3904 VIs), with cause unexamined.
  A PPSSPP run using the PSP dynarec repeatedly reached PC `0x70000574` by VI 192 and returned to PPSSPP's
  home screen. The one-shot register dump did not appear, so this stop is not yet attributed to the compare
  paths. Do not treat the proposed patch as a fix until it is tested against this failure and regressions.
- Factor 5 graphics (Indiana Jones, Battle for Naboo): branch f5-ucode, uncommitted. Intros draw in PPSSPP; some
  frames washed out or white (not compared with a reference); gameplay untested; debug counters still in.
- Resident Evil 2 (2026-12-03, 3b9be6e5 + f995f13f): video ucodes are ported and routed by ucode checksum; the resize
  ucode (0x450f) produces a correct 436-wide screen in RDRAM, which the game copies with a 512-wide S2DEX BgCopy used as
  a linear memcpy. Drawing that copy at the VI width makes the legal screen readable in PPSSPP (was sheared noise).
  f18d13e7: the copy ignores the game's scissor, so the logo is no longer cut off. 416fb83a: the interpreter now skips
  RE2's counting idle loop (`b self; daddiu a0,a0,1`), so it runs at ~58 VI/s instead of 5.6. Still open: after the
  legal screen (~VI 960) the game stops submitting graphics tasks and never continues (audio keeps running; same with
  or without the idle skip and with or without pad input). The main loop waits for a message the game's scheduler only
  sends when its own task slot 1 reaches state 3; it sits at state 7, and the next scene's threads are created but never
  started. Cause not found yet (no pending RSP/RDP/PI work at the stall). The FMV ucodes (0x3b44/0x3d84), the intro and
  gameplay are therefore untested. The dynarec also lacks this idle-loop skip (SHACK_COPYREG is not handled).
- Gauntlet Legends streams its display list: a no-push `G_DL` to itself (`DE010000` at `0x00211B58`) parks the RSP until the CPU rewrites that command with a no-op. Fixed 2026-12-03 (6c8737ee): the list is suspended there and resumed on a later VI once the command changes. PPSSPP interpreter now shows the title/licence screen with the 3D cube at ~65 s (was black; v12 hung at VI 448). Still slow in the interpreter (~3 VI/s after VI 448), gameplay and audio (MusyX) untested, and no JPCSP or PSP run yet.
- A fresh PPSSPP interpreter run of the rebuilt v12 test control (with capture logging) reproduced the VI 448 stall at PC `0xE009F64C`; it captured one screenshot request at VI 300, triggered at VI 450, and did not advance afterward. The existing PSP64 test build previously reached VI 576 with the GBI1 guard but still rendered a black framebuffer. There is no passing visual result yet.
- The automated `Tools/regress.py` launch path is not usable in this Codex sandbox: direct `Popen` exits in about 0.4 seconds after PPSSPP's Vulkan probe and never writes `autoload.log`. Opening the same staged EBOOT through PPSSPP's UI starts it correctly. The sandbox also blocks `pgrep`/`ps` process inspection; Activity Monitor was used to verify idle state. No paired automated A/B result has been collected here.
- Ocarina of Time hung under the overnight test script, with and without the fixes; likely a shared save file in the
  script, not confirmed.

- First start without a `Roms` or `SaveStates` folder ended the program ~2 s after boot. Fixed 2026-12-03 (a9c29991).
- Savestate load list showed "Empty slot" / wrong previews and Triangle-delete did nothing. Fixed 2026-12-03 (a2c0d456), checked in PPSSPP with fixture slots.
- Paper Mario is not hung in the PPSSPP interpreter; it runs at ~6 VI/s there (fine on the JPCSP recompiler).

## Not verified
- Savestate save/load with the FPR upper halves.
- Perfect Dark denormal fix (JPCSP has no flush-to-zero).
- Real hardware, and any speed effect there.

## Ideas for later
- Keep doubles compiled for games that switch Status.FR (today: interpreted after the first switch).
- Two prebuilt FPR pointer tables to make mode switches cheaper (Donkey Kong 64 switched ~86,000 times in one run).
- Save the VM package setup for JPCSP as a script.
