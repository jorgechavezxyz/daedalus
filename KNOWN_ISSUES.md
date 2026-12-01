# Known issues and findings (as of v12 preparation, 2026-11-29)

All testing is in emulators (PPSSPP interpreter, JPCSP recompiler). Nothing since 2026-11-21 has run on a real PSP.

## Open bugs
### Status 2026-12-01 (newest; supersedes older entries below where they differ)
- FIXED (night-work, not published): n64-systemtest crash. In FR=0, a 64-bit write to an odd register spilled into the next one. Per
  test (v9's log has corrupted test names, compare by test): 0 tests worse than v9, 22 better, 121 failures fewer.
- FIXED (night-work, not published): ORI/XORI did not copy the upper word when rt != rs, so 64-bit branch tests could read stale data.
  No visible or speed change in 5 games.
- 64-bit BEQ/BNE/SLT still changes GoldenEye even with the ORI/XORI fix. Not included.
- Gauntlet Legends: stops at VI 448 (code at 0xE00027xx) on v9, v12, v13, with recompiler off or on. Core TLB area?
- Savestates: save/load works in the JPCSP recompiler (SM64, Conker); DK64 inconclusive (black shots).
- Resident Evil 2: repaired patch in results/v10-verify/night-re2-repaired.patch, not applied. Movie frame changes
  from noise to a garbled grey image; the whole game looks skewed with or without it.

- Conker's Bad Fur Day (JPCSP recompiler) stalls around its intro in some builds. Build with the HLE cache fix: 7 of
  7 runs stalled (pc 1000117c, VIs racing); v10: 5 of 5 fine; v11 code: 8 of 8 fine; v11 plus docs only: 1 odd run in
  7. The cache code does nothing on a first run (checked by logging), so this looks like a build/layout-sensitive
  latent bug, possibly the TLB-mapped code problem v9 worked around with DynarecSkipMappedCode (test inconclusive).
  Resolve before releasing anything built on the cache fix.
  Narrowed down (same binary, roms.ini only): still stalls with PatchesEnabled=no or MemoryAccessOptimisation=no;
  does not stall with DynarecSkipMappedCode=yes, so it needs compiled TLB-mapped code. The workaround roughly halves
  speed in JPCSP (2048 VIs in ~150 s against ~81 s for a healthy build). Proper fix: invalidate fragments when the
  TLB mapping changes. Note: an earlier attempt at exactly that (results/day2-tlb-*.patch) did NOT stop the
  stall then, and bisection blamed compiled FPU code, so staleness is probably not the whole story.
- Workaround restored in v12: roms.ini DynarecSkipMappedCode=yes for the Conker entries. Cache-fix build:
  5 of 5 four-minute JPCSP runs did not stall (to ~2700-2900 VIs, intro only). A runtime-filter bisection failed
  because the filtered build never stalled. Next idea: thread dump at the stall (day3 debug hooks).
- 64-bit compare change, retested with clean OS caches: 8 games matched, GoldenEye still differs (shot 2, 11.9%).
- n64-systemtest aborts with an exception storm after "64 bit with odd indices conversions (half mode)" (interpreter).
  Regression since v10 (8f09172e, Status.FR=1); v9 finishes. Trace: with FR=1 still set, execution reaches an unrelated
  test routine that faults on purpose. Source of the corrupted state not found.
- Recompiler BEQ/BNE/SLT/SLTU/SLTI/SLTIU compare only the low 32 bits. A 64-bit version is saved outside the
  tree (night-cmp64.patch), not included. Risk: some recompiled ops don't maintain the upper word, which also
  applies to the 64-bit BLTZ/BGEZ/BLEZ/BGTZ tests. The disabled ENABLE_64BIT SLT code compared low words signed.
  JPCSP test: six games matched; GoldenEye differed (one shot 11.9%, 5952 vs 3904 VIs). Cause not examined.
- Factor 5 graphics (Indiana Jones, Battle for Naboo): branch f5-ucode, uncommitted. Intros draw in PPSSPP; some
  frames washed out or white (not compared with a reference); gameplay untested; debug counters still in.
- Resident Evil 2 movie ucodes: patch not applied (detection must run before the graphics HLE).
- Gauntlet Legends crash (noted earlier at VI 448): not retested.

## Fixed in v12
- OS patch cache (SaveGames/Cache/<rom filename>.hle) was never checked against the ROM: a different ROM under the
  same filename got the old addresses (this was the Ocarina of Time "hang" in testing). The cache now stores the CRCs.
  Reproduced and fixed in JPCSP (Donkey Kong 64 then OoT under one filename).
- Testing note: before/after runs made for v11 shared one cache across games. They were redone with clean caches
  (9 games, v10 vs v11: shared screenshots identical).

## Not verified
- Savestate save/load with the FPR upper halves.
- Perfect Dark denormal fix (JPCSP has no flush-to-zero).
- Real hardware, and any speed effect there.

## Ideas for later
- Keep doubles compiled for games that switch Status.FR (today: interpreted after the first switch).
- Two prebuilt FPR pointer tables to make mode switches cheaper (Donkey Kong 64 switched ~86,000 times in one run).
- Save the VM package setup for JPCSP as a script.
