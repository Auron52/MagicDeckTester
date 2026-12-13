# Orchard recovery -- handoff 7 (Claude, 2026-12-13 ~12:45 UTC)

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/orchard-recover-claude`, branch `wip/orchard-recover-claude`.
Scratch `S=/workspaces/MagicDeckTester/build/scratch/claude-orchard`, `C=$S/census`. Read this file, then
`docs/design/orchard-deck-slowdown-recovery.md` sections "Session 6" and "Session 7", then CLAUDE.md.

## Done this session (commit 8f88d300a "WIP b15", pushed to wip/orchard-recover-claude; binary `$S/mtg-b15`)

1. `MTG_FILTER_EXACT_FEED` (DEFAULT ON; heurarm slot FILTER_EXACT_FEED): the gi350 payer defect. ManaPayment.cpp, after
   the feed-aware reroute in the scarcity selection: a coloured pip whose payment owes 2+ of that colour (nd_left), paid
   by a one-mana direct source s of it, while the best kind-2 filter F makes it, nothing floats that could feed F, and
   the other untapped direct sources of the colour < remaining pips -> route s INTO F (`exact_feed_i` pins F's feeder).
   Reader `FilterExactFeedOn()` in SpellEffects.h. Unit test "Filter exact feed: {R}{R} feeds Cascade Bluffs from the
   Mountain and keeps both Islands" (test_mana_payment.cpp).
2. Greedy-only hold eval made GENERAL again (b13 form; b14's Hinata scoping reverted) per parent ruling 1, PENDING the
   held-out `ngo` arm (below). Unit tests: Stuffy "Orchard hold eval is greedy-only..." restored + Hinata twin "Hinata
   Orchard hold eval is greedy-only..." (test_rfx_pipeline.cpp).
3. `MTG_ORCHARD_PREFIX_SYMMETRY_FOLD` (DEFAULT ON, sound): ForEachOrchardCollectionPrefix offers each class of
   interchangeable untapped Orchards (Permanent== but id, no aura/equip/pair/islandize link) once per (face, level).
4. `MTG_SEARCH_ORCHARD_FLAT_FOLD` now a real lever, DEFAULT ON (was TEMP default off).
5. `MTG_ORCH_FOLD_VERIFY=1` (+ `_SHOW=1` prints each miss): canonical-signature check of (4) flat plans vs prefix plans
   and (3) unfolded vs folded prefix walk, at every searched EnumeratePlansCore; prints
   `[orch-fold-verify] ... flat_unmatched=N ... symmetry_unmatched=M` at exit. Both must be 0 for "sound".
6. TEMP diags REMOVED (orchdiag counters, MTG_ORCH_ENUM_DIAG*, MTG_GREEDY_CAND_DUMP). Remaining TEMP in tree are not ours.
7. heurarm slots: FILTER_EXACT_FEED, GREEDY_ORCHARD_FLAT_FOLD, GREEDY_ORCHARD_PROMOTE, ORCHARD_PREFIX_SYMMETRY_FOLD,
   SEARCH_ORCHARD_FLAT_FOLD, ORCHARD_HOLD_EVAL_GREEDY_ONLY (manifest `"flags"` blocks pool all arms in ONE batch).
8. b14 was NOT built: b14 differs from b13 only in Stuffy's greedy-only gate, so its Stuffy rows == b13 with
   MTG_ORCHARD_HOLD_EVAL_GREEDY_ONLY=0 and its Hinata rows == b13; and ruling 1 reverts that scoping. The b13 tier is
   superseded by the b15 tier inside chain_i (the coordinator asked for a b14 tier; tell it why b15 replaces it).

## Findings

* **b15 sanity (`$S/san15`)**: (i) gi350 d0 on b15 is still **T6** (pre-Coin T5): b15's greedy does not pre-tap the
  Orchard in that game (like b12), so the filter fix never fires there. Re-trace it (`MTG_FLOAT_TRACE=1`, d0, seed 1351
  gi350, `$S/g350/m.json`) and find why the legal pre-tap-R line is not chosen now. (ii) **VERIFY over two Hinata census
  games: symmetry_unmatched=0 of 1,934 (the symmetry fold is clean); flat_unmatched=310 of 1,493.** All shown misses
  are two Orchards that are NOT interchangeable (ids 11 and 13 stay distinct after canonicalisation) ahead of Crackle with
  Power whose X / targets were priced on the PRE-tap board (`grep "orch-fold-verify] flat" $S/san15/hv.err`). So the
  searched flat fold is NOT proven sound. **Owed: flip `MTG_SEARCH_ORCHARD_FLAT_FOLD` back to DEFAULT OFF in TurnSolver.cpp
  (s_search_flat_fold_env) and in the HeuristicArm.h slot comment before landing**, then root-cause the misses: is each one
  a line the prefix walk cannot produce (a real loss: keep it off), or the same line under a different encoding (fix
  the signature, e.g. compare the post-apply board instead of X/targets)? Ruling 4c needs that proof.

* **b13 tier killed by its own RSS cap** (18 GB, rc 137, 12:17 UTC), box 18 GB into swap; 6 Hinata games in flight 25-32
  min each: hinata_smoke_d3_s1001 gi24, hinata_smoke_d5_s1001 gi24, hinata2hg_regression_d5_s2002 gi52 + gi23,
  hinata_regression_d5_s3003 gi110 + gi63 (SLOW-GAME earlier: hinata_regression_d5_s2002 gi52 1774 s, 559K units).
  19/22 rows done: Hinata d0 +19 (36/17), Hinata searched +5 (10/5), Stuffy d0 -6, Stuffy searched +2 (2/0) vs pre-Coin.
* **Stuffy s3003 d5 g56 root cause** (traces `$S/g56/on/t`, `$S/g56/off/t`; `python3 $S/showlog.py <json>`): split at
  T1. Greedy-only (search sees tap +2): T1 Orchard + tap + Loran's Escape as a scry (finds Stuffy Doll), Escape gone,
  kill T5. -1 order: T1 Inspiring Vantage, hold; T4 Mind Stone + Guilty Conscience + Loran's Escape, kill T4. Census
  Stuffy units 346K (greedy-only) vs 297K; g56 59.6K vs 10.6K; all other Stuffy census games identical. Mechanism is
  deck-dependent (Hinata's strong lines contain Orchard pre-taps that feed readers; Stuffy's taps compete with main-2
  sweeper mana / the Escape), and Stuffy's hold eval was ADOPTED on a searched held-out measurement (9,635 games). So the
  parent's "valid only for Hinata?" test likely says: keep Hinata-only. Decide on the held-out `ngo` arm (Stuffy
  searched rows + g56 d8 b0 both ways). If Stuffy `ngo` (lever off) is better or equal: re-scope to Hinata (re-apply
  5f4918eb5's DecisionProviders.cpp hunk; keep the Hinata unit test; make the Stuffy test assert -1 outside the greedy).

## Running jobs (mine; launched from this session as background tasks)

* **chain_i** `bash $S/val/chain_i.sh` PID 3476983 (relaunched 12:47 UTC); STATUS `$S/val/chain_i.STATUS` (DONE line at the end). Waits for
  `build/scratch/claude_box.lock` (held at handoff by the CG agent's full-core mtg-test build), then:
  (a) ONE pooled batch `$S/ho/pool.json` (145 jobs, 61,542 games) on mtg-b15, MTG_RSS_CAP_GB=20, logs `$S/ho/run/w`:
      held-out A/B (seeds 7007 d0+searched, 9009 d0; job names `<key>_ho_d<D>_s<seed>__<arm>`, arms base / nf
      (GREEDY_ORCHARD_FLAT_FOLD off) / np (PROMOTE off) / nx (FILTER_EXACT_FEED off) / ngo (GREEDY_ONLY off); arm sets per
      deck in `$S/ho/spec.json`; builder `$S/ho/mkho.py`), the b15 Hinata+Stuffy tier (`<name>__tier`), and g56 at d8 b0
      (`g56d8b0__base`, `g56d8b0__ngo`).
  (b) census on mtg-b15: `$C/hb15` (timing), `$C/hb15nf` (both new folds off), `$C/hb15v` (VERIFY), `$C/sb15`, `$C/sb15v`.
  Waiter: `while kill -0 3476983 2>/dev/null; do sleep 30; done`.
  **The pool and every census run with MTG_SEARCH_ORCHARD_FLAT_FOLD=0** (env; see the sanity finding), except `$C/hb15sf`
  (flat fold ON) for the branching comparison.
* **unit tests**: lane build of mtg-test in this worktree (box_lane PID 3473029), then
  `UNIT_PAR_DIR=$S/unit15 scripts/unit_par.sh build/Release/mtg-test 2` -> `$S/val/unit15.log`
  (build log `$S/val/build_test15.log`). Wrapper shell PID 3468474. DO NOT EDIT src WHILE IT COMPILES.
* **b15 sanity** (queued in the lane behind it): `$S/san15/run.sh` -> gi350 d0 on b15 (`$S/san15/g350/*.wins`; pre-Coin
  `$S/g350/old/w/g350.wins` = T5) and two Hinata census games with VERIFY (`$S/san15/hv.err`). Wrapper PID 3473144.
If any of these died with the old session, relaunch it (scripts are self-contained).

## What remains, in order

1. When chain_i's pool lands: `python3 $S/ho/abcmp.py $S/ho/run/w` (per deck, d0 / srch, each lever-off arm vs base;
   net>0 = the lever helps). Rulings: FLAT_FOLD and PROMOTE are clean wins if held-out net <= 0 for the lever ON on every
   deck (i.e. abcmp net >= 0 for nf / np on Hinata, Stuffy, CG, Coin), then keep ON and report. FILTER_EXACT_FEED: report
   per filter deck (Hinata, Coin, Morph, Niv, Sea, TH, Cyclone); do NOT accept GT. ngo: decides the greedy-only scope
   (above). g56 d8 b0: `cat $S/ho/run/w/g56d8b0__*.wins`.
   b15 tier vs pre-Coin: `python3 $S/deckagg.py $S/ho/run --suf=__tier`.
2. Census: `python3 $C/ccmp.py hold hb12 hb13 hb15 hb15nf` and `ccmp.py old sb13 sb15` (units, searched / greedy subsets,
   CPU). VERIFY: `grep orch-fold-verify $C/hb15v/err.txt $C/sb15v/err.txt` -- if flat_unmatched or symmetry_unmatched > 0,
   re-run one game with MTG_ORCH_FOLD_VERIFY_SHOW=1 and root-cause before calling either fold sound (flip the default
   off if it is a real loss). Also run VERIFY on Coin Flip and Creature Giving slices (both run Orchards; not yet checked).
3. Unit tests: read `$S/val/unit15.log` (unit_par exit 3 with all cases passing = the known duration-line artifact in
   test_gods_dredge; anything else is real).
4. Per-colour Orchard fold (ruling 4b, NOT built): one choice per Orchard instead of one per face. Needs a deferred-
   colour float: the bank action carries a wild face, ApplyKruphixBankTap adds a wild unit to state.floating_mana, and
   every spend of the pre-tap float (SpendFloatingTowardCost, the greedy payer's ConsumeFloating, ManaOracle, the
   provider gates that read chosen_float_color == "R": Soulfire promotion, the Soulfire target credit) must assign it the
   colour the bill needs. Sound only if the spend assigns optimally (a wild unit paying a generic pip while a coloured
   pip then needs a land is the trap). Design it in the doc first, then build with a VERIFY (face-expanded vs folded
   canonical outcome) and a unit test.
5. d8 b0 on every remaining searched slower game from the b15 tier (+ 2HG s2002 g45, reg d5 s2002 g29, Stuffy reg d3
   s2002 g23): `python3 $S/mklist.py <out> d8b0 key:gi ...`, ONE pooled batch under the lock (d8 manifests need
   `"depth":8,"budget_ms":0,"ignore_play_profile":true` -- Stuffy refuses --depth without it).
6. Justified-loss list with proofs (a game is justified only if no legal line reaches the pre-Coin turn).
7. Final report per deck vs pre-Coin (slower/faster/net searched + d0; branching units / searched / greedy subsets / CPU;
   held-out A/B for flat fold, promotion, filter fix; d8 b0 status per slower game; justified losses; commits; USER Qs).

## Parent rulings this session (act on them; not USER questions)

1. MTG_ORCHARD_HOLD_EVAL_GREEDY_ONLY changes move order only: keep default ON. Scoping to Hinata because Stuffy g56 went
   T4->T5 is the "scope by what keeps GT still" shape CLAUDE.md forbids, unless the lever is only valid for Hinata.
   Root-cause g56; make it general if valid generally; if the hold eval exists only for Hinata, say so and keep the scope.
2. FLAT_FOLD / PROMOTE (Soulfire-only): confirm on HELD-OUT seeds, pooled in one batch; net <= 0 on every deck = clean
   win, keep ON and report.
3. Filter-land payer defect: fix in the per-cast payer's filter feed; A/B held-out on every suite deck with a filter land
   in one pooled batch; report per deck; do not accept GT.
4. BRANCHING is the USER's central test. Fold identical untapped Orchards by symmetry; fold the per-colour prefixes so
   each Orchard adds one choice; prove the flat-copy fold sound with a signature that treats identical Orchards as
   interchangeable. Each fold: default ON, VERIFY env check, unit test, census before/after vs pre-Coin.
5. Then d8 b0 on remaining slower games (2HG s2002 g45, reg d5 s2002 g29, Stuffy reg d3 g23, + new); justified-loss
   list with proofs; Hinata unit test for greedy-only (DONE, untested until unit15); full unit build+run; TEMP diags
   removed before wall-clock / landing (DONE).
   Creature Giving d0 vs pre-Coin (+69 on b13) belongs to the CG agent (wip/cg-orchard-claude): do not chase it; include
   CG and Coin rows in d0 flag A/Bs (done in the pool).

## Open USER questions (surface, do not block)

* Defaults of MTG_HINATA_ORCHARD_HOLD_EVAL, MTG_HINATA_ORCHARD_READER_GATE, MTG_HINATA_ORCHARD_READER_FOLD,
  MTG_STUFFY_ORCHARD_READER_FOLD, MTG_STUFFY_ORCHARD_CHAIN_CREDIT, MTG_ORCHARD_HOLD_EVAL_GREEDY_ONLY (+ its scope).
* MTG_FILTER_EXACT_FEED moves every filter-land deck's play (a payer change): per-deck held-out numbers pending.
* g29-type budget-only recoveries.
* The overnight-window rule: chain_i may run past 13:30 UTC (PST window 13:30-21:00 UTC); this agent has no CronCreate,
  so the PARENT must arm the 2-hourly status timer on `$S/val/chain_i.STATUS`.

## USER rulings (verbatim, carried from handoff5)

- "We should not be accepting Hinata and Stuffy being slower..."
- "There is no logical reason for them to be slower. For creature giving we need to go through the results in detail
  as well as I don't want it to be slower except where it specifically required the creature generated before the
  upkeep in the original. (there was no way to get 3 creatures for the opponent before that)"
- "Maybe the better way for Creature Giving would be to do an incremental change to the original to make it the
  beginning of the main phase."
- "And then work from there to change it to the final result."
- "That way the change should show no slowdown when going from beginning of main -> on tap and we can isolate the
  justified losses."
- "I don't think we should see any changes like that from Stuffy or Hinata, though. Let me know if you see anything
  different and we can discuss further."
- "I think this is still fine because: If we need the mana in main 1 we create the token then. If we don't we create it
  at the beginning of main 2, since all of our sweepers (that care about opponent creatures) are cast there."
- "Yes, but if that is the case it is still a defect. It means we aren't properly ordering those things. The token
  should be created before we cast and pay for the costs."
- "If the spells were instants it would be possible to cast in response to the trigger, but magic doesn't allow
  sorceries to be cast before the trigger goes off and the creature is present. So it is actually an invalid line."
- "(to pay the higher cost for Blasphemous Act)"
- "Okay, nevermind, you are right that it can be tapped to pay and end up with the sorcery cast under the trigger.
  However, it is also correct that we wouldn't choose that as it simply wastes mana."
- "+1 is not neutral. 0 is neutral."
- 2026-12-13: "Possibly, but we should still tap orchards before the end of turn when goldfishing with these decks."
- 2026-12-13: "That's a maybe from me. Ideally these changes don't require extra branches, so I'm a bit dubious. A
  small amount of extra CPU is likely expected, though."
- Brief: target NO extra branches vs pre-Coin; budget-only recoveries are not an acceptable end state; a d0 game is
  justified only if no legal ordering reaches the pre-Coin outcome (list with proof). Adoption bar: every slower game
  recovers at d8 b0 AND each deck's aggregate is net <= 0 vs pre-Coin.
- Parent brief (this session): mana floated from a pre-cast Orchard tap stays in the pool through the phase, and the
  Orchard makes any colour.


## Standing rules

No timeouts; one big process under `build/scratch/claude_box.lock`, small work via `scripts/box_lane.sh --slots <=2`;
MTG_RSS_CAP_GB <= 20; pooled batches; no greedy in the search window; "do nothing" always offered; sound folds default
ON, lossy OFF until A/B; never accept GT; never push phase-1-2-deck-analyzer, push only wip/orchard-recover-claude; never
json.dumps cards.json; never touch Codex PID 2688203 or Coin launchers 2760531 2761584 2775190 2805337; rebase only;
rebuild mtg-test before trusting unit results; never edit src while a lane build of this worktree compiles; hand off at
~250K context (never above 400K).
