# Step 2.0 (LinePays walks) -- handoff

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/step2-walks`, branch `wip/step2-walks-20261227`
(from `wip/step2-scope-20261227`, base = origin tip 2c4e0f781 + a5e2ef9ce + dfe7c09d6). Report so far:
`logs/step2/step2-walks-report.md` (same dir as this file). Scratch: `/workspaces/MagicDeckTester/build/scratch/step2-walks/` (= $S).

## Done (commits on the wip branch, NOT pushed yet)

- fb3ccaebe  MTG_LINEPAYS_WALKS (default OFF): the three enumerator walks (SPS, SPWF, AsExecuted) answer from a
  trial of the one applier (`LinePaysWalkRoute` -> `ApplyPlanDirectLinePay` on a scratch board; yes = no cast/act
  drop in the oracle's sinks), only inside `EnumeratePlansCoreOnBoard`; native fallback for Karoo-deferred branch,
  human play, NC hidden info, nested apply/Solve. Modes 1 (full) / 2 (native first). Fail-fast, pricing knob.
- ae57680d7  sound supply pre-test before a trial; warm scratch board + rewind entry = enumerated board; mode 3
  SHADOW, mode 4 CONFIRM (trial only where native admitted); KINDS diagnostic mask; CompanionToHand silent drops
  pushed to `g_act_drop_sink` (reporting only).
- 9f34b3c64  Equip silent drops pushed to `g_act_drop_sink`; mode 4 skips the duplicate pre-test.
- Binary for all of it: `$S/mtg.v8` (and `$S/mtg-test.v8`).

## Measurements so far (details in the report)

- Flag-off byte-identical (ident.json 25 decks x 12: digests + units equal census1227 binary; mtg.v1).
- SHADOW (v6): every digest identical, CPU excess = trial time (~150 us/trial).
- FULL mode CPU: +35.7% on cmp5 at 1 thread (EDF +62%); earlier 32-thread +25..+40% total, EDF up to +189%.
- CONFIRM mode CPU: +14.7% total on cmp5 (EDF +31.1%, others +8..+14%). EDF is over the +25% kill line.
- Unit tests (mtg-test.v8): off 5489/5489 pass; mode 4: 1 fail (test_accomplished_alchemist.cpp:3678 -- expects the
  phantom plan {Wild Growth, Living Wish} with the land-aura order domain OFF to be enumerated and unrealised (0);
  CONFIRM removes it (-1): the expected semantic change, not a regression); mode 1: 14 fails (equip host fold,
  Thefts, AA cast order, Elves tap order, EDF pay rescue, Beasts payability, Bruna bp cache) -- untriaged; most look
  like rescued lines the applier cannot really pay (silent drops it does not report, see below).
- Scenarios (856 fixtures, mtg.v8): PASS in mode 0, 4 and 1.
- Census v2 (old, mode 1, before fixes): ENUM-GAP 145->144; PHANTOM 60 fixed at common decisions (beasts 50).

## Structural finding (report to the USER)

The applier's trailing activation pass reports a drop for only ~8 of ~30 activation kinds (CompanionToHand and
Equip were silent until this branch; SacCreatureOutlet, Channel, Pod, Unearth, Eternalize, AnimateLand,
AttachAll*, PutFromHand, AuraSwap, Jitte, Loyalty, Garth, BankManaTap, ... still `continue` without a note).
So the trial's (and the mana oracle's) "no drop" is blind to those: FULL mode (the trial as payability authority)
admits phantom lines through that blindness; CONFIRM is safe (a blind trial says yes = the walk's yes stands, as
today). Making LinePays the authority needs uniform drop reporting first.

## Running (at handoff time)

At handoff (2026-12-27 19:01 UTC) chain8 had waited 2h11m on the big-run lock: another session's `chain2.sh`
(PID 1971370) has held it ~3 h, and payer-life `run6.sh` waiters are queued too (flock is not FIFO). Nothing of
chain8 has run yet; its status file does not exist until it takes the lock.


- `$S/chain8.sh` (PID 1977493; waiting on the big-run lock, held by other agents' runs): play A/B on `$S/ab.json`
  (25 decks, 8000 games, seed 8910001) arms off / m4 / m1 -> `$S/ab8.{off,m4,m1}.{out,err}`, compares
  `$S/ab8.m4.cmp.txt`, `$S/ab8.m1.cmp.txt` (+ `.moved.tsv`); then census light+heavy for off/m4/m1 ->
  `logs/mana_oracle/c8-{off,m4,m1}-{light,heavy}/flags.jsonl` in the worktree. Progress: `$S/chain8.status`;
  DONE marker `$S/chain8.DONE`. Compare census with
  `python3 $S/census_cmp.py <off flags.jsonl> <arm flags.jsonl>` (use the v8 OFF census as the baseline: the
  companion/equip reports change what the oracle sees, so census1227 is no longer a like-for-like baseline).
- ab8.off digests should equal ab1.off's (`$S/ab1.off.out`, same manifest): a free flag-off identity check.

## A/B RESULT (landed 19:53 UTC after the first handoff)

CONFIRM: CPU +5.6% total but EDF +56.9%, Jumbo +29.1% (kill line); play net +14 (2 faster, 16 slower; Maze's End
+13). FULL: CPU +54.9%, net +3. Flag-off identity 25/25 vs ab1.off. chain8 then moved on to the census (off/m4/m1);
watch `$S/chain8.status`. Item 1 below is done except the d8 b0 checks of the slower games (`$S/ab8.m4.moved.tsv`,
`$S/ab8.m1.moved.tsv`) -- Maze's End's 14 first.

## What remains, in order

1. When chain8's A/B lands: per-deck faster/slower/net and CPU for m4 and m1 (cmp.py output). Kill criterion: any
   deck > +25% CPU at play settings. Every slower game: re-run at `--depth 8 --budget-ms 0` (single game repro from
   the moved.tsv; job name -> deck/profile from ab.json, seed 8910001 + gi... check how ab.json sets seed/game_index).
2. Census movement per deck (off8 vs m4, off8 vs m1): ENUM-GAP / APPLY-DROP / APPLY-DROP-ORDER / PHANTOM.
3. If CONFIRM's EDF stays > +25%: candidate cuts not yet tried -- share the trial's result board with the search's
   later apply of the same plan (the search applies each emitted plan anyway; the trial would then be nearly free),
   a mana-relevant memo key, or EDF-specific profiling. Report the kill criterion hit rather than adopting.
4. Step 2.1 (`MTG_EF_ADMIT_ANY=1` with LinePays) is not started. It needs FULL mode (rescues) -- blocked by the
   drop-reporting gap above for an honest verdict.
5. Push `wip/step2-walks-20261227` (never `phase-1-2-deck-analyzer`); `git add -f` the report and this file.
   Default stays OFF; nothing meets the adoption bar yet, so no default flip and no walk deletion.

## Rulings given (verbatim from the brief)

- "A `LinePays` trial as the payability verdict is the plan's direction (one applier, one payer; the payer is the only payability authority). It adds no search branches — it's a yes/no verdict on a plan the enumerator already produced. CPU cost is expected; measure it and cut it (memo on the mana-relevant board, trials only where the cheap check refused, `TapFlowInfeasible` / rest bound before backtracking, the line-payer verdict memo). Kill criterion to report against: any deck > +25% CPU at play settings -> look for an alternative immediately."
- "The order decider (`PayableCastOrderCoreImpl`) and its permutation search stay UNTOUCHED in this step (whether its searches are USER-agreed fallbacks is an open USER question)."
- "Odometer: not in this step. (Later: a sound per-selection payer bound, since a bound that refuses a payable line is a completeness defect.)"
- "The trial must respect the engine's order and the USER-agreed ordering rules; no cast-order enumeration. 'The mana system NEVER adds branches.'"
- "NC: no re-choice after hidden information (the line payer's NC guard). The trial is on known cards of the plan only."
- "Engine is heuristic-free inside the search window: no greedy pick with depth remaining."
- Box: builds/engine runs via `scripts/box_lane.sh --slots 2` unless holding `flock build/scratch/line-payer/bigrun.lock`
  (big A/B with nproc threads); MTG_PGO=0 both arms; never `timeout`, never `pkill -f`; wait ~200 s after edits
  before building; never touch `references/`; subagents never push the shared branch; no merge commits.
