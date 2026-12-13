# Orchard recovery (Hinata / Stuffy Doll): handoff 2 (Claude, 2026-12-13 ~06:15 UTC)

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/orchard-recover-claude`, branch `wip/orchard-recover-claude`
(pushed; head **efd82c039**). Scratch `S=/workspaces/MagicDeckTester/build/scratch/claude-orchard`. Read
`CLAUDE.md`, the first handoff `logs/orchard-recover/handoff.md`, and `docs/design/orchard-deck-slowdown-recovery.md`.
The doc is NOT yet updated with anything in this file (see "Doc corrections owed").

## Commits on the branch
- 2f6686ff4: fix 1. Joint-prepay Orchard taps make their Spirit (`OrchardPaymentTriggerScope`).
- f2a3d38f4: fix 2, `MTG_ORCHARD_COST_PRETAP` (Act pre-tap), and fix 3, `MTG_HINATA_ORCHARD_READER_GATE`.
- **efd82c039 (new):**
  - `MTG_STUFFY_ORCHARD_READER_FOLD`. A sound fold, DEFAULT ON. Proof in the comment at
    `StuffyOrchardTapHasReader`, DecisionProviders.cpp.
  - `MTG_STUFFY_ORCHARD_CHAIN_CREDIT`. Greedy-only, DEFAULT ON.
  - Both are registered as per-job manifest levers in `HeuristicArm.h` (`"flags"`).
  - Binary built from exactly this tree: `$S/mtg-b5`. `$S/mtg-b4` is the same code without the lever registration.

## Key findings this session
1. **`$S/mtg-fix3` is NOT HEAD f2a3d38f4.** `$S/mtg-dbg` is HEAD plus an inert print. On g26, g45 and g516 the two
   binaries give different results and different digests. Therefore every fix3 number in handoff.md and in the
   doc is invalid for HEAD:
   - the rows;
   - the d8 table;
   - "Hinata tier byte-identical with the gate".

   HEAD must be re-measured (step 2 below).
2. **d8 b0 on HEAD (`$S/d8head/`)** recovers both games that "persisted" on fix3:

   | game | d8 b0 on HEAD | pre-Coin | time |
   |---|---|---|---|
   | g26 (seed 2028) | T6 | T6 | 49 s |
   | g45 2HG (seed 2047) | T5 | T5 | 196 s |

   g26 is also T6 at row settings on HEAD.
3. **g45 root cause (class b, budget).**
   - The old T5 line is legal on the new engine. A full claude-play replay won T5 with the choices
     `0,1,1,0,8,0,0,7,6,0,0,6,1,0,0,6,0,0,186,-1,137,1,1,1,1,1,1,1,1,1,0,0` + 0 (Crackle at both heads), env
     `MTG_START_LIFE=30 MTG_OPPONENT_HEADS=2`. The line: T1 Gamble -> Forbidden Orchard; tap the Orchard every
     turn (5 Spirits by T5 main 2); Soulfire RRR on 9 targets; Crackle X=3 at both heads.
   - Bisect at row settings: with T1 Gamble -> Orchard forced, `--budget-ms 30` then-auto wins T5. So the
     only decision the row budget misses is **T1's tutor target** (search picks Sol Ring). d8 b0 finds it.
4. **Stuffy census** (`$S/census/{old,head,b4}`; 13 slower searched games, 1 thread, `MTG_BF_CENSUS=1`):

   | census | units | decisions | candidates | mean width | max width | top action |
   |---|---:|---:|---:|---:|---:|---|
   | OLD | 215,430 | 11,317 | 55,282 | 4.88 | 126 | Loran's Escape 20,636 |
   | HEAD | 1,640,270 | 27,192 | 628,866 | 23.1 | 1,581 | Forbidden Orchard 702,430 |
   | b4 | 278,325 | 13,283 | 66,504 | 5.01 | 156 | Loran's Escape 23,282 (Orchard 3,337) |

   - Turns on b4: 12 of 13 equal OLD.
   - The exception is stuffy_regression_d3_s2002 g23: T5 against OLD T4. It needs a d8 b0 check.
   - Stuffy HEAD equals fix3 per game: fixes 1-3 do not touch Stuffy search.
5. **Hinata census** (`$S/census/{hold,hhead}`; 17 games in `$S/hin_slow.json`):

   | census | units | decisions | candidates | mean width | max width | Orchard candidates |
   |---|---:|---:|---:|---:|---:|---:|
   | OLD | 1.34M | 48,804 | 514,625 | 10.5 | 19,042 | none |
   | HEAD | 7.25M | 86,335 | 5,093,160 | 59.0 | 327,057 | 7,178,458 |

   - s3003 g24 is T9 on HEAD against T5 pre-Coin (2.9M units).
   - Per-game on HEAD: s2002 d5 g17 T5 (OLD 4), g45 T6 (5), g86 T6 (5); s3003 g70 T5 (4); smoke d5 g39 T6 (5);
     d3 g40 T6 (5); smoke d3 g39 T6 (5). The other listed games equal OLD.
   - **The Hinata reader gate admits per hand, not per plan, so the same explosion is there.**

## What remains, in order
1. **Hinata plan-level reader fold** (NOT started; src is clean at efd82c039).
   - Add `MTG_HINATA_ORCHARD_READER_FOLD` (DEFAULT ON). Register it in `HeuristicArm.h` after
     `STUFFY_ORCHARD_CHAIN_CREDIT`, in both the enum and the names list. Read it via
     `heurarm::Flag(..., EnvOn(.., true)) && !HumanPlayActive() && !DecisionUnpruned()`.
   - In `HinataProvider` (DecisionProviders.cpp ~7410-7440; the hooks already exist but are gated on
     `HinataPayoffOrchardPrepOn()`, default OFF):
     - `RestrictsSelectedPrefixActions()` returns `PayoffPrep || fold`.
     - `SelectedPrefixActionsAllowed`: if fold, return false when the selection has `IsOrchardPreCastTap` and no
       reader cast. Then keep the existing PayoffPrep logic.
     - `CollectedOrchardTailAllowed`: if fold, return false when the tail has no reader cast. Then keep the
       existing logic.
   - Reader cast: `CastFromHand` or `CastFromGraveyard` whose def satisfies the reader gate's predicate:
     `discount_max_targets > OpponentHeads() || discount_targets_scale_x || damage_equals_top_mv ||
     cost_less_per_creature_on_battlefield`. Factor that predicate out of `CollectedActionAllowed` and share it.
   - Soundness (write it in the code comment, mirroring the Stuffy proof). Plan A (pre-tap, no reader) is
     dominated by plan B (no pre-tap):
     - the payer can tap the same Orchard for the same mana and the same Spirit;
     - otherwise the untapped Orchard keeps any colour, and the same Spirit comes from a later-phase pre-tap
       before a reader or from the last-priority tap;
     - goldfish Spirits never block or attack;
     - a mid-phase draw re-solves with the Orchard still untapped.
   - Then build, census `hin_slow.json` against OLD and HEAD, and the whole tier (step 2).
2. **Whole tier, ONE pooled batch under `claude_box.lock`.**
   - Manifest `$S/hs_tier_ab.json`: 44 jobs, 10,490 games. Each row appears plain (fold ON) and as `__BASE`
     with both Stuffy levers false.
   - Add the Hinata lever to `__BASE` once it exists, and rebuild the manifest from `hs_tier.json` (see the
     generator snippet in this session's history: a dict copy plus a `flags` block).
   - Run `bash $S/run_tier.sh <bin> $S/<out> $(nproc) $S/hs_tier_ab.json`.
   - Compare with `python3 $S/rowcmp.py $S/<out> [-v]` for the fold arm and `--suf=__BASE` for the baseline.
     It compares against pre-Coin GT (`a92f296d1~1`) and landed GT (`a92f296d1`).
3. d8 b0 (`depth 8, budget_ms 0, ignore_play_profile`, one pooled batch, template `$S/d8head/m.json`) on every
   searched game still slower than pre-Coin after the folds.
4. Hinata d0.
   - The g516-style greedy line: the greedy banks the Orchards in main 1 with nothing cast, attacks, Soulfires in
     main 2 and does not chain Spasm/Feat/Crackle. Pre-Coin cast all of it in main 1.
   - The claude-play d0 replay does NOT reproduce batch games (a different bottom card), so classify from batch
     logs (`--game-log-dir`) instead.
   - The allowed fix shape is a greedy-only provider rule: `GreedyPrefixValueAdjustment` (currently gated on
     `MTG_HINATA_ORCHARD_JOINT_EVAL`, OFF), or a beyond-horizon / d0 playout rule.
   - Check the CG sibling (`wip/cg-orchard-claude`) first.
5. Validation.
   - Build `mtg-test` via the lane (`./build.sh release -- --target mtg-test`; the lane is congested, the parent
     may build it under the big lock).
   - Run the unit suite and `bash test/scenarios.sh` (`SCEN_JOBS<=2`).
   - Deck-scoped smoke + regression for hinata*/stuffy* as ONE big process under the lock. Compare with pre-Coin
     and landed GT. Never accept GT.
6. Doc update (below). Push `wip/orchard-recover-claude` only.

## Doc corrections owed (docs/design/orchard-deck-slowdown-recovery.md)
- The "After fixes 1-3" section and the "byte-identical" claim in the fix 3 section describe `mtg-fix3`, which is
  not HEAD. Replace them with the HEAD / fold tier numbers.
- The persists table is wrong for HEAD: g26 and g45 recover at d8 b0 on HEAD.
- Add the g45 mechanism: the T1 tutor target is missed at row budget, class b.
- Add the census tables above, the Stuffy fold proof and commit efd82c039, and the Hinata fold once done.
- Note the CG sibling chain-step data when available.
- Hinata main-2 branch (`wip/hinata-main2-claude` d8649e70d: RockXCredits / subset credit under
  `MTG_HINATA_ALL_MAIN2`): not merged. It does not touch Orchard taps. Possible interaction: it adds main-2 plans
  in which an Orchard pre-tap + reader cast would also be collected. The Hinata fold keeps those, since they cast
  a reader.

## Running jobs / state
- Nothing of mine is running.
- The runner is stopped (`$S/q/STOP` exists). Relaunch it only when queueing work, and stop it when idle (an idle
  runner holds a lane slot):
  `rm $S/q/STOP; bash scripts/box_lane.sh --slots 1 --cap-gb 4 -- $S/runner.sh` (background). Queue jobs as
  `$S/q/NN_name.cmd`; each writes `.out` and `.done`.
- Lane wrapper PID 3231518 was killed on the parent's instruction. Its task reported a failure; ignore it.

## Tools added this session (in $S)
- `drive.py`: claude-play driver.
  - Pattern forms: `@`, an integer, a regex, `T<n>:<phase>:<regex>` (auto-pass), `AI:T<n>:<phase>` (AI choices
    until that turn and phase).
  - Options: `--2hg` (sets `MTG_START_LIFE` / `MTG_OPPONENT_HEADS`), `--then-auto`, `--env`, `--arg`.
  - A `-1` pass is the main-phase pass.
- `menu.py`: full plan list filtered by a regex.
- `showlog.py`: per-turn game-log summary.
- `hs_tier_ab.json`.
- `rowcmp.py --suf=`.

## USER rulings (verbatim)
- "We should not be accepting Hinata and Stuffy being slower..."
- "There is no logical reason for them to be slower. For creature giving we need to go through the results in detail as well as I don't want it to be slower except where it specifically required the creature generated before the upkeep in the original. (there was no way to get 3 creatures for the opponent before that)"
- "Maybe the better way for Creature Giving would be to do an incremental change to the original to make it the beginning of the main phase."
- "And then work from there to change it to the final result."
- "That way the change should show no slowdown when going from beginning of main -> on tap and we can isolate the justified losses."
- "I don't think we should see any changes like that from Stuffy or Hinata, though. Let me know if you see anything different and we can discuss further."
- "I think this is still fine because: If we need the mana in main 1 we create the token then. If we don't we create it at the beginning of main 2, since all of our sweepers (that care about opponent creatures) are cast there."
- "Yes, but if that is the case it is still a defect. It means we aren't properly ordering those things. The token should be created before we cast and pay for the costs."
- "If the spells were instants it would be possible to cast in response to the trigger, but magic doesn't allow sorceries to be cast before the trigger goes off and the creature is present. So it is actually an invalid line."
- "(to pay the higher cost for Blasphemous Act)"
- "Okay, nevermind, you are right that it can be tapped to pay and end up with the sorcery cast under the trigger. However, it is also correct that we wouldn't choose that as it simply wastes mana." (ruling 11)
- "+1 is not neutral. 0 is neutral."
- From the brief:
  - "There is no logical reason for them to be slower".
  - Budget-only recoveries are NOT acceptable as the end state.
  - Adoption bar: every slower game recovers at d8 b0 AND each deck's aggregate is net <= 0 vs pre-Coin.
  - Never accept GT; push wip/* only; never touch others' processes; no `timeout`; scratch under
    build/scratch/claude-orchard; never json.dumps cards.json; never touch references/.

## Open USER questions (surfaced, not blocking)
- `MTG_HINATA_ORCHARD_READER_GATE` (default ON) replaces a default-ON provider prune with a sound fold. Does the
  USER want to rule on that default?
- Same question for the new `MTG_STUFFY_ORCHARD_READER_FOLD` (sound, default ON per COLLAPSE WASTED SEARCH).
