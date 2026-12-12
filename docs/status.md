# Status

Last updated 2026-12-13. Game version: Bike Race 8.33.0 (Android).

## Physics

- Checked against the real game: a modified copy of the game, run on an Android emulator, rides
  inputs and writes the bike's state to a trace; the same inputs are ridden here and the states
  compared. 33 runs on 27 bikes: all bit-exact.
- The game's trace is written every 60 frames, so the frames between samples (and the last few frames
  before a crash) are compared through the state that follows them, not directly.
- Determinism: a run repeated from the same state gives the same bytes (`br_run`, `tests/smoke.c`).

## Model

Three point masses (rider, front wheel, rear wheel) joined by damped springs, 60 frames per second.
Each frame is split into substeps of at most 3 ms (6 of 1/360 s at upgrade level 0). In each substep:

1. the springs between the masses
2. the input: throttle, brake (wins over throttle) or coast
3. wheel contact with the track: a spring pushing the wheel out of the line, plus drive or braking
   along it
4. integration
5. the ghost hanging fix (when switched on)
6. the lean towards the tilt

After the substeps: the crash check (a line through the rider's frame, or too close to the rider),
then the finish (rider past the finish point) and out-of-level checks.

Throttle and brake only act through a wheel touching a line. In the air they change nothing but the
drawn wheel spin.

## Import

- All 208 tracks of 8.32.0 are byte-identical to tracks dumped from the running game; 8.33.0 gives the
  same 208 tracks. About 3.5 s.
- The bike list is built by the game's own bike code, so it follows the game (and mods) without a
  table to maintain.
- The importer finds the world loader by its obfuscated name, one row per game version (`kEntries` in
  `src/br_import.c`: 8.33.0 and 8.32.0). A version that renames it needs a row added.
  `BR_IMPORT_TRACE=1` logs where an import fails.
- The remote setting `start_ramp_enabled` (a ramp on World 1 Level 1) cannot be known offline:
  `br_import --ramp` turns it on; the game's fallback is off.

## Not simulated

- Level items (objects stored with some levels).
- Extra chance (a festival power): read from the game, not simulated.
- Upgrade levels (extra substeps per frame): in the bike table (`level_mult`), not otherwise used.
- A live festival's bikes come from the event the game downloads; the import uses the powers the game
  keeps for each festival bike type, which is what the game falls back to.
