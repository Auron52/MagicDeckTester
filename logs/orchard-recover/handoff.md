# Handoff: Orchard-deck slowdown recovery (Hinata + Stuffy Doll) -- 2026-12-13 ~04:00 UTC

Owner of the next agent: continue on branch `wip/orchard-recover-claude`, worktree
`.claude/worktrees/orchard-recover-claude`. Full write-up: `docs/design/orchard-deck-slowdown-recovery.md`.
Scratch (binaries, per-game logs, tools): `/workspaces/MagicDeckTester/build/scratch/claude-orchard/`.

## The task (from the brief)
Coin Flip landed on `phase-1-2-deck-analyzer` at 511b8c344; its GT accept a92f296d1 made the Hinata and Stuffy
Doll rows slower. Root-cause every slower game, fix the engine/provider soundly, and bring both decks back to at
least pre-Coin GT. Classify each searched slower game: (a) needed an illegal free Spirit (prove it); (b) budget
churn (recovers at 4x/16x or d8 b0); (c) a search hole (name the mechanism, fix it soundly). Validation: unit
tests (mtg-test via the lane), scenarios, deck-scoped smoke/regression; every slower game must recover at d8 b0.
Deliver per-row counts, mechanisms, fix hashes, before/after numbers vs pre-Coin and landed GT, d8 b0 results,
and proof for anything still slower that it is rules-forced.

## USER rulings (VERBATIM, as relayed by the coordinator)
- "We should not be accepting Hinata and Stuffy being slower..."
- "There is no logical reason for them to be slower. For creature giving we need to go through the results in detail as well as I don't want it to be slower except where it specifically required the creature generated before the upkeep in the original. (there was no way to get 3 creatures for the opponent before that)"
- "Maybe the better way for Creature Giving would be to do an incremental change to the original to make it the beginning of the main phase."
- "And then work from there to change it to the final result."
- "I don't think we should see any changes like that from Stuffy or Hinata, though. Let me know if you see anything different and we can discuss further."
- "I think this is still fine because: If we need the mana in main 1 we create the token then. If we don't we create it at the beginning of main 2, since all of our sweepers (that care about opponent creatures) are cast there."
- "Yes, but if that is the case it is still a defect. It means we aren't properly ordering those things. The token should be created before we cast and pay for the costs."
- "If the spells were instants it would be possible to cast in response to the trigger, but magic doesn't allow sorceries to be cast before the trigger goes off and the creature is present. So it is actually an invalid line."
- "(to pay the higher cost for Blasphemous Act)"
Coordinator instructions that ride with them: zero slower games is the bar for Hinata/Stuffy at every chain step;
any OLD->MAIN slowdown goes in a "for USER discussion" section; any slower Stuffy game at any step is a defect;
pruning the during-payment Orchard tap for a creature-count-cost spell is a sound fold, default ON, documented,
in payment ordering; show a trace of an Act cast with the Spirit present before it and the discounted cost paid.
Coordinate with the Creature Giving sibling (`wip/cg-orchard-claude`): general fixes as their own commits, check
`origin/wip/cg-orchard-claude` before writing one, push my wip branch on every general fix; ONE big process
machine-wide (`build/scratch/claude_box.lock`). Never push the shared branch / use push_queue; never accept GT;
never touch references/ or processes I did not start; no `timeout`; waiters on PID/DONE markers.

## Fixes
1. **2f6686ff4** (pushed earlier) -- "Forbidden Orchard: resolve the Spirit trigger for taps made by the joint
   line prepay". `BatchPrepayMainCasts` / `OwedActsJointPrepay` (executor AND rollout) paid via
   `TapForCostBacktrack` and never resolved an Orchard's Spirit trigger. New `OrchardPaymentTriggerScope`
   (ManaPayment.h/.cpp) + `OrchardTapTrigger` registry (SpellEffects.h). Detector `spiritcheck.py`: 94 -> 0
   non-sweeper flagged phases (remaining flags are sweeper/kill phases where the Spirit died in the same phase).
   General fix; the sibling was told to cherry-pick it.
2. **(this handoff's commit)** `OrchardPreTapForCreatureCost` (ManaPayment.cpp; `MTG_ORCHARD_COST_PRETAP`,
   DEFAULT ON, sound fold): before CastSpellFromHand / rollout apply_one pay a printed-cost
   `cost_less_per_creature_on_battlefield` spell (Blasphemous Act), the Orchards the payment would tap are tapped
   BEFORE the cast (Spirit first, discounted bill). Fires almost never: on the Stuffy d0 rows it changed 1 of
   2,000 games (s2002 gi145, after the win), because the search and the d0 runner already choose the explicit
   pre-cast Orchard BankManaTap. Trace of the legal ordering: new scenario
   `test/scenarios/stuffy_act_orchard_spirit_before_cast.json` (PASS T4 on every binary): T4 MAIN_1 =
   `ABILITY Forbidden Orchard` (Spirit made) then `CAST Blasphemous Act {2}{R}` (discounted from {3}{R}; three
   lands only). Same trace at depth 0.
3. **(this handoff's commit)** Hinata reader gate (`MTG_HINATA_ORCHARD_READER_GATE`, DEFAULT ON) replaces the
   blanket `MTG_HINATA_ORCHARD_TAP_PRUNE` refusal of every Orchard pre-tap: admitted while the hand holds a
   reader (variable-target Hinata discount spells, Soulfire, creature-count cost). Measured: the whole Hinata
   tier is byte-identical to fix 1 (2,634 games). UNVERIFIED whether the gate ever admits -- a diagnostic build
   (`MTG_TMP_READER_GATE_DBG=1` prints `[reader-gate] admit/refuse`) was started; it is NOT committed (the
   working tree has the TEMP diagnostic in DecisionProviders.cpp; the commit holds the clean version). Binary
   lands at `$S/mtg-dbg` when the lane build finishes (`$S/dbgb/build.log` ends `rc=`). Run it on g26 / g45
   single-game manifests (`$S/g26.json`) with the env set to check.

## Numbers (fix3 = fix1 + fix2 + fix3; `logs/orchard-recover/fix3_rows.txt`, verbose per-game list beside it)
Searched rows vs pre-Coin GT / landed GT / fix3: Hinata d3 s2002 5.6000/5.6400/5.6267; d5 s2002
5.3933/5.4200/5.4200; d5 s3003 5.6733/5.6733/5.6667; smoke d3 5.4800/5.5000/5.5200; smoke d5 5.4000/5.3800/5.3900;
2hg d5 s2002 5.3333/5.3733/5.3467. Stuffy rows are unchanged from landed (fixes 1-3 move no Stuffy searched game
outcome). Total vs pre-Coin per game: 80 slower / 29 faster (d0 rows included; d0 = 51 of the slower).
OLD -> MAIN chain step (sibling arms OLD 25c36677a, MAIN b1fec9f78, over hs_tier.json): 0 slower / 0 faster,
ALL 22 row digests identical (`build/scratch/claude-cg-orchard/runs/hs-old-main/`). OLD reproduces pre-Coin GT.

## d8 b0 on fix3 (23 deduplicated slower searched games; `$S/d8fix3/`, manifest `$S/d8_fix3.json`)
RECOVER (d8 b0 <= pre-Coin): every Stuffy game (smoke g7 g27, 2hg g3 g23 g73, 2hg smoke g7, s2002 g23 g27
g101, s3003 g56 g94 g148); Hinata g13, g19, g29, g70, g86, s3003 g24, smoke g22 g30 g39.
PERSIST: Hinata s2002 **g26** (pre-Coin T6, d8 b0 T7) and Hinata2HG s2002 **g45** (pre-Coin T5, d8 b0 T6).
Landed before handoff: Hinata s2002 g13 d8 b0 T5 (RECOVERS, 1,405 s) and Stuffy2HG s2002 g3 d8 b0 T7 (RECOVERS, 1,121 s).
Per-game table: `logs/orchard-recover/d8_fix3_table.txt`.

## What is still slower, and the suspected mechanisms
- Stuffy searched slower games: all diverge at T1-T3 land/cast order (e.g. smoke gi7: T1 Inspiring Vantage instead
  of Forbidden Orchard + Nomads) and ALL recover at d8 b0 -> class (b), budget; the USER's zero-slower bar is not
  met by fixes 1-3. Likely mechanism: in the old engine the Orchard's Spirit was free at entry/turn start; now it
  costs a searched pre-tap action and branching, so at d5 b20 the search spends budget differently. Not yet
  shown which decision the budget misses; next step = per game, re-run at 4x/16x budget and find the first budget
  that recovers, then look at what the d5 b20 search's root ranking was (MTG_TRACE_SOLVE) at the divergence.
- Hinata g26: my first reading (provider prune is the hole; `MTG_HINATA_ORCHARD_TAP_PRUNE=0` wins T6 at row
  settings) was WRONG. The `=0` game differs by a dominated no-reader pre-tap at T3 which shifts Ponder from T3 to
  T4, changing the land sequence (Izzet Boilerworks T4) and the T5 mana for Soulfire. Ponder timing is open to the
  gated search. Yet d8 b0 still gives T7, so something at d8 b0 cannot find the old T6 line. Next: replay the old
  T6 line's decisions on the new engine (OLD trace `$S/old_tr/t/hinata_regression_d5_s2002__g26_gi26.json`)
  and find the first decision the new engine refuses or scores differently; check whether the old line used an
  entry Spirit (illegal -> class (a)). Old line: T1 Mountain/Sol Ring/Ornithopter, T2 Orchard/Ornithopter, T3
  Reflecting Pool, T4 Ponder + Boilerworks, T5 Mountain, T5 main 2 Soulfire with one target (opponent) and 5 opp
  creatures counted -- the old engine had 5 Spirits by T5 (one per turn start + entry); the new engine has fewer
  if the Orchard was tapped on our turn. Check whether old T6's Hinata/Spasm/Crackle line needed those Spirits as
  Crackle/Soulfire targets for Hinata's discount (then (a), entry Spirit illegal).
- Hinata2HG g45: the old prune comment (Codex) says "Hinata2HG gi45 needs that reveal to find Reality Spasm" (an
  extra Spirit as one more Soulfire exile target, R face, Soulfire in hand). With the reader gate those pre-taps
  should be admitted, yet d8 b0 is still T6 -> either the gate does not actually admit (verify with mtg-dbg),
  or the search scores it out. Same replay method as g26.
- d0 rows (51 slower games): the greedy d0 runner; mostly sweeper timing with one fewer opponent creature than
  the old engine (the old entry Spirit). Not yet classified game by game.

## Not yet done (in order)
1. d8 b0 with `MTG_HINATA_ORCHARD_TAP_PRUNE=0` on g26, g45
   to settle whether any provider prune is involved.
2. Verify the reader gate admits (mtg-dbg). If it never admits, find why (CollectBankManaActions orchard_only
   path / ForEachOrchardCollectionPrefix at TurnSolver.cpp ~70271 / AutomaticOrchardEntries).
3. g26 / g45 root cause by replaying the old line; class (a) proof or a (c) fix.
4. Stuffy (b) games: find the budget decision; the USER bar is zero slower.
5. Later chain arms (NOENTRY/TAPONLY/BANK/LASTPRI + Coin commits) when the sibling builds them; run with
   `MANIFEST=$S/hs_tier.json bash .claude/worktrees/cg-orchard-claude/logs/cg-orchard/tools/run_arms.sh hs-<set> 28 <arms...>`.
6. Validation: build mtg-test via lane (`./build.sh release -- --target mtg-test`), run it; `bash test/scenarios.sh`
   (SCEN_JOBS=2 via lane); deck-scoped smoke/regression for stuffy,hinata. Not run yet for fixes 2-3.
7. d0 slower classification; finish the doc tables; surface the USER questions below.

## Running / pending jobs at handoff
- d8 b0 batch: FINISHED (`$S/d8fix3/STATUS` = rc=0, DONE; traces in `$S/d8fix3/t/`).
- Diagnostic build (lane, 2 slots): output `$S/dbgb/build.log` (ends `rc=`), then copied to `$S/mtg-dbg`.
  Working tree src/ai/DecisionProviders.cpp has the TEMP `MTG_TMP_READER_GATE_DBG` lines (uncommitted): remove
  them (`git checkout src/ai/DecisionProviders.cpp` restores the committed clean version) once the probe is done.

## Tools (in $S)
mkman.py (single-game manifests), mktier.py -> hs_tier.json, rowcmp.py <run_dir> [-v], tr.py, div.py <dirA> <dirB>,
spiritcheck.py, run_tier.sh <bin> <out> <threads> [manifest] [ENV=..], run_fix3.sh, run_d8fix3.sh, g26var.sh,
pretap_ab.sh, actpair.sh. Binaries: mtg-old (8513f5506; run from .claude/worktrees/orchard-old-claude), mtg-new
(511b8c344), mtg-fix1 (2f6686ff4), mtg-fix3 (fix 1+2+3).

## Open USER questions (none settled by me)
- `MTG_HINATA_ORCHARD_READER_GATE` replaces a default-ON provider prune with a sound fold (default ON). It is a
  completeness fix, but the prune's default is a provider choice the USER may want to rule on.
- Stuffy/Hinata searched games that recover only at d8 b0 (class b): the USER bar is zero slower; whether a
  budget-only residual is acceptable is the USER's call.
