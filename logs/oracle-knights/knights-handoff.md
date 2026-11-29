# Knights oracle agent 1 handoff (2026-11-29 01:1x UTC)

I've stopped for the handoff as you asked. The Knights mechanism and the commit that introduced it are confirmed. The fix is committed as WIP 4d541e39c on wip/oracle-knights, but it is **not built or tested**. The lane was jammed for about 2 hours, so nothing past step 1 has run. That WIP commit is pushed to wip/oracle-knights only, not phase-1-2-deck-analyzer.

## Done
- **Mechanism (Knights, confirmed on s30320293 T4):**
  - In the engine's own replay, the payer taps all four lands (Unclaimed Territory #50, Plains #37, #33, #35) at Acclaimed Contender's payment. Seen with `MTG_TAPDBG`: `TFCD cost g2 W1 fl=3/0/0/0/0/0 w1` then `-> tapped: #50 #37 #33 #35`. So no land is untapped when the dig trigger resolves.
  - The oracle's script pays Contender with three Plains and taps the Territory only for the Bodyguard, so one land is still untapped at the dig.
  - `KnightsProvider::EtbDigCandidates` (src/ai/DecisionProviders.cpp ~16460) ranks matches by `mv <= untapped` lands first. The plan's dig pin is an index into that ranking, so the same pin takes the lord (Marshal of Zhalfir) in the engine's line and a one-drop in the oracle's.
  - The mana is identical; only the hand and the library bottom differ. This is a tap-timing artefact, not a HIDDEN-INFO misclassification and not a change to how the dig works.
- **Introducing commit:** a6dcaafa8 (2026-11-21, `MTG_KN_ETBDIG_RANK` default ON; rank code from adb9a29cb). With `MTG_KN_ETBDIG_RANK=0` on the same game, ORACLE-GAP goes 9 to 0. Knights was clean at src f7cce0693b6a, which is commit 5e9c477e9 (11-17).
- **All 543 Knights flags have the same shape:** "hand cards differ; library order differs", with Contender in every plan.
- **Breaching Dragonstorm does not share the cause.** All 7 flags are one decision: s30233957 gi233957 T6, `{land=Ferrous Lake + cast:Sakashima's Protege@100024 + sac:Dwarven Ruins}`. That is a real difference in which lands were tapped:
  - The engine pays with the Ruins' floating {R}{R}, Mountains #36 and #39 (one feeding Ferrous Lake), and Svyelunite Temple.
  - All five oracle outcomes tap Remote Farm #50 instead, using one of its depletion counters. The oracle never lists the Mountains-only payment, so this may be a real gap in the oracle's payment enumeration (a Pareto prune, or the Ferrous Lake feeder choice).
  - Not investigated further; the trace is in `ds_tap.err` and `ds.err` (`MTG_ORACLE_GAP_ALL`).

## The WIP change (4d541e39c)
- **`src/ai/ManaOracle.cpp`:** new `DigPinCovers()` just before `AuditPlan`, behind `MTG_ORACLE_DIG_PIN_COVER` (default ON, `EnvOn` read per call).
  - It runs only for a would-be ORACLE-GAP where a same-line outcome's hand differs from the engine's.
  - It replays that outcome's exact script with dig pins 0..7 and counts it covered only if line, `CoreKey` and resources match the engine's exactly. A real mana difference therefore still flags.
  - Called in `AuditPlan` just before the `if (!covered)` report, and as a fallback in `CoversEngineOutcome` (not when `scripted_only`).
- **`test/unit/test_mana_oracle.cpp`:** new test "Acclaimed Contender's ranked dig pick read off a tap-ahead board is no ORACLE-GAP (Knights)", plus an include of `core/SubtypeRegistry.h`.
  - Board: Territory (chosen type Knight), Venerable Knight, two Plains, Inspiring Veteran. Hand: Contender, Bodyguard, Plains. Library top: Venerable Knight, Marshal of Zhalfir, then Plains.
  - It loops pins -1..1 and prints the premise (cover off via `OracleEnvPin`). It has not been run, so it is not yet known whether this board reproduces the engine's tap-ahead.
  - If the premise shows covered=1 even with the cover off, change the board (for example, mirror the repro board: Territory, Venerable Knight, Plains, Marshal of Zhalfir, Plains, Inspiring Veteran, Bodyguard) and then assert the premise.

## Remaining, in order
1. Build in the worktree (`.claude/worktrees/oracle-knights`; its build dir is `build/wt/oracle-knights`, never built yet, so a full compile): `flock /workspaces/MagicDeckTester/build/scratch/claude_build.lock bash scripts/box_lane.sh --slots 2 --cap-gb 6 -- env MTG_BUILD_JOBS=2 ./build.sh`. Then copy `build/Release/mtg` to `build/scratch/oracle-knights/mtg.v1`.
2. Run units: `UNIT_PAR_DIR=<scratch> bash scripts/box_lane.sh --slots 2 --cap-gb 8 -- bash scripts/unit_par.sh build/Release/mtg-test 2`. Check the new test's premise messages, make the premise a CHECK, and drop the MESSAGE lines.
3. Validate: `bash scripts/box_lane.sh --slots 2 --cap-gb 6 -- bash build/scratch/oracle-knights/check.sh v1`.
   - `check.json` (57 jobs) holds the 50 flagged Knights games (seeds in `kn_flag_seeds.txt`), a 300-game Knights sample (gi 325000-325299, 6 jobs of 50) and the Dragonstorm game.
   - It runs base (`gate-1128/build/Release/mtg`, src a45c79657903, the same as origin/phase-1-2-deck-analyzer) against new, each with the oracle at level 2 and off. Marker: `check.v1.DONE`.
   - Count ORACLE-GAP and every other class in `chk.{base,new}.on.err.v1`.
   - Compare the `digest=` lines of `chk.base.off.out.v1`, `chk.new.off.out.v1` and `chk.new.on.out.v1`.
   - Expect Knights ORACLE-GAP to fall to 0 with no other class growing, and Dragonstorm to stay at 7.
   - The script's skip-base line checks a misnamed file (`chk.base.on.out` with no tag), so base always reruns. That is harmless.
4. Squash the WIP into a final commit (update the "UNBUILT" message, optionally add a short note in `docs/design/mana-completeness-oracle.md`) and push wip/oracle-knights only. The parent lands phase-1-2-deck-analyzer.
5. Optional: Dragonstorm s30233957 T6, the oracle not listing the Mountains-only payment, as described above.

## Running jobs and files
- None of mine are running; I cancelled my queued build before it started. Scratch is `/workspaces/MagicDeckTester/build/scratch/oracle-knights/`.
- Finished outputs there: `repro1.*` (9 ORACLE-GAP), `diag_rank0.*` (0 with the rank policy off), `diag_tap.*`, `ds.*`, `ds_tap.*`.

## Rulings from your messages (none from the USER)
- "Build only through the small-job lane, with 2 jobs: `flock /workspaces/MagicDeckTester/build/scratch/claude_build.lock bash scripts/box_lane.sh --slots 2 --cap-gb 6 -- env MTG_BUILD_JOBS=2 ./build.sh` (append `-- --target mtg` or `-- --target mtg-test` to build just one binary)."
- From the brief: every run goes through `box_lane.sh` with N <= 2 and `--threads` <= N; never take `claude_box.lock`; push wip/oracle-knights only, never phase-1-2-deck-analyzer.
