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
- Resident Evil 2 movie ucodes: patch not applied (detection must run before the graphics HLE).
- Gauntlet Legends hits a graphics-task self-branch at VI 448: GBI1 `G_DL` command `DE010000` jumps to its own address (`0x00211B58`), leaving the HLE task unable to return. The PIF trace shows the expected mempak ID/index reads, index-table writes, and zero-filled directory reads; the PIF hypothesis is ruled out. A GBI1 self-branch guard now pops the list so the emulator can continue. PPSSPP reached VI 576 afterward, but the captured framebuffer remained black. The game is not visually fixed; further rendering diagnosis is needed.
- A fresh PPSSPP interpreter run of the rebuilt v12 test control (with capture logging) reproduced the VI 448 stall at PC `0xE009F64C`; it captured one screenshot request at VI 300, triggered at VI 450, and did not advance afterward. The existing PSP64 test build previously reached VI 576 with the GBI1 guard but still rendered a black framebuffer. There is no passing visual result yet.
- The automated `Tools/regress.py` launch path is not usable in this Codex sandbox: direct `Popen` exits in about 0.4 seconds after PPSSPP's Vulkan probe and never writes `autoload.log`. Opening the same staged EBOOT through PPSSPP's UI starts it correctly. The sandbox also blocks `pgrep`/`ps` process inspection; Activity Monitor was used to verify idle state. No paired automated A/B result has been collected here.
- Ocarina of Time hung under the overnight test script, with and without the fixes; likely a shared save file in the
  script, not confirmed.

## Not verified
- Savestate save/load with the FPR upper halves.
- Perfect Dark denormal fix (JPCSP has no flush-to-zero).
- Real hardware, and any speed effect there.

## Ideas for later
- Keep doubles compiled for games that switch Status.FR (today: interpreted after the first switch).
- Two prebuilt FPR pointer tables to make mode switches cheaper (Donkey Kong 64 switched ~86,000 times in one run).
- Save the VM package setup for JPCSP as a script.
