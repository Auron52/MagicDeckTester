# Orchard recovery (Hinata / Stuffy Doll): handoff 3 (Claude, 2026-12-13 ~07:15 UTC)

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/orchard-recover-claude`, branch `wip/orchard-recover-claude`.
Scratch `S=/workspaces/MagicDeckTester/build/scratch/claude-orchard`. Read `CLAUDE.md`, `logs/orchard-recover/handoff2.md` (still valid for background, tools and
history) and `docs/design/orchard-deck-slowdown-recovery.md` (corrected in 78a6eb890; tier numbers still owed).

## Commits on the branch
- 2f6686ff4: fix 1 (joint-prepay Orchard taps make their Spirit).
- f2a3d38f4: fix 2 `MTG_ORCHARD_COST_PRETAP`, fix 3 `MTG_HINATA_ORCHARD_READER_GATE`.
- efd82c039: `MTG_STUFFY_ORCHARD_READER_FOLD` (sound, ON) + `MTG_STUFFY_ORCHARD_CHAIN_CREDIT` (greedy, ON).
- 2107e17a9: handoff2.
- **78a6eb890 (new): `MTG_HINATA_ORCHARD_READER_FOLD`** (sound, DEFAULT ON). Plan-level: an Orchard pre-cast tap is kept only
  in a plan that casts a reader (`HinataOrchardReaderDef`, now shared with the reader gate). Hooks:
  `RestrictsSelectedPrefixActions` (PayoffPrep || fold), `SelectedPrefixActionsAllowed`, `CollectedOrchardTailAllowed`
  (fold test first, then the existing PayoffPrep logic). Proof in the comment at `HinataOrchardReaderFoldOn`
  (DecisionProviders.cpp). Lever registered in `HeuristicArm.h` (enum + names). Same commit: doc corrections (mtg-fix3
  numbers withdrawn, g26/g45 HEAD d8 b0, g45 mechanism, both censuses, Stuffy fold, Hinata fold, main-2 interaction).
- Binary: `$S/mtg-b6` = 78a6eb890 (src tree e2854a5e8; built from identical src, `$S/mtg-b6.txt`).

## Interaction with wip/hinata-main2-claude (ALL_MAIN2)
None in code (that branch touches no Orchard tap). Its main-2 plans that pre-tap an Orchard and cast a reader (Soulfire,
Crackle, Spasm, Magma Opus) are kept; a main-2 plan that pre-taps and casts no reader is dropped exactly as in main 1.
With `MTG_HINATA_PAYOFF_ORCHARD_PREP` ON and Hinata in play, explicit Orchard banks are refused anyway (automatic
preparations, untouched by the fold). Recorded in the doc.

## UPDATE 07:17 UTC: THE TIER ABORTED -- it must be rerun (step 0 below)
`$S/tier_b6/STATUS` = `rc=137 secs=406`: the engine hit the RSS cap (12.13G > `MTG_RSS_CAP_GB=12`) after 6.8 min and
aborted; **no job finished** (out.txt has 0 `played=` lines). In flight were the Hinata d5 smoke/regression games, both
arms, many past 300 s (the `__BASE` arm carries HEAD's branching explosion, e.g. hinata_smoke_d5 BASE gi2 at 376 s).
The box had ~3 GB free (Codex PID 2688203 plus other sessions' compiles beside it). The chained `mtg-test` build
(`$S/val/build_test.sh`, PID 3267013) therefore goes next: it takes the lock now and builds.
**The chained mtg-test build did NOT run either:** `$S/val/build_test.sh` (PID 3267013) exited with code 1 before taking the
lock and wrote no `$S/val/build_test.log` (cause not found). Nothing of mine is running now; the lock is held by the
Creature Giving chain (`claude-cg-orchard/tools/next_chain.sh`). Rerun the build under the lock when it is free
(`bash $S/val/build_test.sh` after removing its `while kill -0 3258683` line, or run its last lines by hand).
**Step 0 for the next agent:** rerun the tier under the lock with a smaller worker count, recording the reason (rss cap)
and the count, e.g. `bash $S/run_tier.sh $S/mtg-b6 $S/tier_b6r 16 $S/hs_tier_ab.json` (it reads `MTG_RSS_CAP_GB` /
`MTG_MEM_BUDGET_MB` from the env; defaults 12 / 8000). Check `free -g` first. Optionally split the BASE arm off only if
memory forces it (a split is a second barrier; prefer fewer threads in ONE batch). Use a PID waiter on the new runner.

## Running jobs (mine) -- as written before the abort
1. **Tier A/B batch** (one pooled `mtg --batch`, 32 threads, under `claude_box.lock`):
   - runner PID **3258683** (`$S/run_tier.sh`), engine PID **3279558**, started 07:10 UTC.
   - binary `$S/mtg-b6`; manifest `$S/hs_tier_ab.json` (44 jobs, 10,490 games: each `hs_tier.json` row plain = all folds
     ON, and `__BASE` with `MTG_STUFFY_ORCHARD_READER_FOLD`, `MTG_STUFFY_ORCHARD_CHAIN_CREDIT`,
     `MTG_HINATA_ORCHARD_READER_FOLD` all false = f2a3d38f4 behaviour).
   - output `$S/tier_b6/` (`out.txt`, `err.txt`, `w/<job>.wins`); DONE marker `$S/tier_b6/STATUS` (`rc=.. secs=..` then
     `DONE`). Waiter: `while kill -0 3258683; do sleep 60; done`.
   - First minutes: rss 9.1G of the 12G cap (the BASE arm carries HEAD's branching explosion); box load ~40 (Codex PID
     2688203 + other sessions' compiles). Check the heartbeat line in err.txt. If it aborts on the rss cap, rerun with
     fewer threads under the lock (state the reason and count).
   - Analyse: `python3 $S/rowcmp.py $S/tier_b6 [-v]` (fold arm) and `python3 $S/rowcmp.py $S/tier_b6 --suf=__BASE` (baseline);
     both compare against pre-Coin GT (a92f296d1~1) and landed GT (a92f296d1). Per-deck aggregate (searched / d0 / ALL,
     slower, faster, net games, turn sum vs pre-Coin; a non-win counts 21): `python3 $S/deckagg.py $S/tier_b6` and
     `... --suf=__BASE`. (For reference, the invalid mtg-fix3 tier read: hinata ALL net +44 games / +108 turns, stuffy ALL
     net +7 / -48.)
2. **mtg-test build** chained after the tier: `$S/val/build_test.sh` (PID **3267013**) waits for PID 3258683 to exit, takes
   `claude_box.lock`, runs `./build.sh release -- --target mtg-test` in the worktree; log `$S/val/build_test.log` (head
   line records HEAD/src/dirty; ends `rc=`). Then run the unit suite from
   `/workspaces/MagicDeckTester/build/wt/orchard-recover-claude/Release/` (check how `test/` runs mtg-test).
- Scenarios: DONE on mtg-b6: **726 passed, 0 failed** (`$S/val/scen_b6.log`).
- Nothing in the lane; the old `$S/q` runner is stopped (`$S/q/STOP`).

## Measurements this session
- **Hinata census, 17 games of `$S/hin_slow.json`, 1 thread, `MTG_BF_CENSUS=1`** (`python3 $S/census/ccmp.py hold hhead hb6`):

  | census | units | decisions | candidates | mean width | max width |
  |---|---:|---:|---:|---:|---:|
  | OLD (hold) | 1,340,828 | 48,804 | 514,625 | 10.5 | 19,042 |
  | HEAD f2a3d38f4 (hhead) | 7,246,960 | 86,335 | 5,093,160 | 59.0 | 327,057 |
  | fold 78a6eb890 (hb6) | 1,469,024 | 45,191 | 449,877 | 9.96 | 5,605 |

  16 of 17 games equal OLD's turn (s3003 g24 T5 again, was T9 on HEAD; g17 2HG T4; g45 2HG T5; g86 T5; g40, g39s ...).
  The exception: **hinata_regression_d5_s2002 g29 = T7** (OLD T6, HEAD T6; landed GT also T7).
- **g29 analysis.** T1 hand Icy Blast, Hinata, Orchard, Gamble, Reality Spasm, Irencrag Feat, Remand. OLD: T1 Orchard, nothing
  else. HEAD (no fold): T1 Orchard + bare Orchard tap (no cast; the fold's dominated kind), T2 Gamble -> Boilerworks, wins
  T6. Fold: T1 Orchard + Gamble -> Sol Ring, the random discard takes Sol Ring, T7. The "Orchard, nothing" plan (B) IS on
  the fold's menu; `MTG_FS_ROOT_DUMP=1` shows its FS tail projects T5 (first solve) / T7 (second) against Gamble's
  breakpoint children T6-T9, yet Gamble was committed, so the commit comes from another layer (value-play hybrid; the
  `MTG_TRACE_SOLVE`/`--trace` prints do not reach it). Not root-caused. Hypothesis: a root tie on win turn broken by
  plan value (a bare Orchard tap evals +2 in `BankManaTapEval`, Gamble > 0 > nothing). **d8 b0 on mtg-b6: T6 (= pre-Coin,
  5.3 s) -> recovers.**
- **Stuffy s2002 d3 g23** (the Stuffy-fold census exception, T5 vs OLD T4): **d8 b0 on mtg-b6 = T4 (= pre-Coin) -> recovers.**
- From handoff2 (HEAD f2a3d38f4): g26 d8 b0 T6 (= pre-Coin, 49 s); g45 2HG d8 b0 T5 (= pre-Coin, 196 s); g45 mechanism =
  T1 Gamble tutor target missed at row budget (class b).
- Stuffy census (handoff2): OLD 215,430 units / HEAD 1,640,270 / Stuffy fold 278,325; 12 of 13 equal OLD (g23 above).

## Remaining work, in order
1. When the tier lands: run rowcmp (both arms) and deckagg (both arms); record per-row values and the per-deck aggregate vs
   pre-Coin in the doc's "Tier after the folds" section. Check the fold arm's digest set vs BASE on rows where the fold
   cannot act (sanity).
2. d8 b0 (`depth 8, budget_ms 0, ignore_play_profile`) on every SEARCHED game still slower than pre-Coin in the fold arm:
   `python3 $S/mklist.py $S/d8b6/m.json d8b0 <key:gi> ...` (or `@file` with "key gi" lines; keys = `hs_tier.json` row names),
   ONE pooled batch. Small: lane `--slots <=2`; large: under the lock at nproc. g29 and Stuffy g23 are already done (above).
3. Hinata d0 (greedy) slower games: classify from the tier's d0 rows. Get traces with `--game-trace-dir` for the slower d0
   games on `$S/mtg-old` (run from `.claude/worktrees/orchard-old-claude`, plain manifest, no `flags` -- OLD rejects the new
   lever names) and on mtg-b6, then `python3 $S/div.py <olddir> <newdir>`. The fold also applies to the greedy (selected
   prefix + tail), so the g516 "bank Orchards in main 1 with nothing cast" shape should be gone; check whether the d0
   deficit remains. Allowed fix shape: greedy-only provider rule (`GreedyPrefixValueAdjustment`, or a beyond-horizon/d0
   playout rule). The CG sibling (`origin/wip/cg-orchard-claude` a7ed33cea) has no Hinata/Stuffy d0 work.
4. Unit tests once `$S/val/build_test.log` ends rc=0 (rebuild if src changed since 78a6eb890). Then deck-scoped smoke +
   regression for hinata*/stuffy* as ONE big process under the lock; compare with pre-Coin and landed GT. NEVER --accept.
5. Doc: fill "Tier after the folds", the d8 b0 list, d0 classification, g29 note. Push `wip/orchard-recover-claude` only.

## Open USER questions (surfaced, not blocking)
- `MTG_HINATA_ORCHARD_READER_GATE` (ON) replaced a default-ON provider prune with a sound fold. USER may rule on the default.
- Same for `MTG_STUFFY_ORCHARD_READER_FOLD` and the new `MTG_HINATA_ORCHARD_READER_FOLD` (both sound, ON per COLLAPSE WASTED SEARCH).
- g29-type cases: a game slower at row budget that recovers at d8 b0 (class b). The USER said budget-only recovery is not an
  acceptable end state; these need discussion once the tier lists them all.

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

