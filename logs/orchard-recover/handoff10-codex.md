# Orchard recovery -- handoff 10, for Codex (written by Claude agent #11, 2026-12-14 ~01:45 UTC)

You are picking up a long-running investigation with no prior context. Read this file top to bottom, then
`docs/design/orchard-deck-slowdown-recovery.md` (the running write-up; sessions 1-8 are there, sessions 9/10 are NOT
yet written -- that is item 6 below). Earlier handoffs: `logs/orchard-recover/handoff8.md`, `handoff9.md` (same dir).

* Worktree: `/workspaces/MagicDeckTester/.claude/worktrees/orchard-recover-claude`, branch `wip/orchard-recover-claude`
  (pushed). Its `build/` is a symlink onto `/workspaces/MagicDeckTester/build/wt/orchard-recover-claude`.
* Scratch: `S=/workspaces/MagicDeckTester/build/scratch/claude-orchard` (binaries `$S/mtg-bNN`, batch outputs).
* Pre-Coin reference: GT at `a92f296d1~1` (`test/gt_logs/<case>.wins`); pre-Coin binary `$S/mtg-old`; pre-Coin per-game
  JSON traces of the Hinata d0 tier rows at `$S/d0old/t/`.

## The problem in one paragraph

The Coin Flip landing (511b8c344, GT accept a92f296d1) corrected Forbidden Orchard ("{T}: add one mana of any colour;
whenever you tap it for mana, target opponent creates a 1/1 Spirit"). Pre-Coin the engine created an ILLEGAL Spirit on
Orchard entry and at every turn start; now a Spirit appears only when an Orchard is tapped for mana (plus a legal
"last-priority" tap before our untap step, `MTG_ORCHARD_LAST_PRIORITY_TAP`). Hinata (Soulfire Eruption / Reality Spasm /
Crackle with Power combo, Hinata discounts {1} per target) and Stuffy Doll got slower. The USER does not accept that
(rulings below). Bar: every slower game recovers at `--depth 8 --budget-ms 0`, AND each deck's aggregate is net <= 0
vs pre-Coin; target NO extra search branches vs pre-Coin.

## (1) Done -- commits on wip/orchard-recover-claude (newest last), flags and status

| commit | what | flag (default) | status |
|---|---|---|---|
| da68c1225 | colour-PRESENCE gate rescue for subsets casting an untap ritual (`untap_x_mana_sources` param = Reality Spasm), in `Solve::consider` (greedy, permit-gated) and the `EnumeratePlans` twin: re-ask with every own source untapped | `MTG_UNTAP_RITUAL_COLOR` (ON), HeuristicArm slot `UNTAP_RITUAL_COLOR` | measured: d0 +4 games for it (s7007/s9009 held-out, 4 faster / 0 slower); searched widen-only was 3 slower; see exact below |
| e9421414e | handoff9 | | |
| 387937e63 | (a) **Soulfire own-target count keyed in the autonomous plan dedup** (`#OT<k>`, PlanSignatureFast + legacy builder, lockstep checker passes, `MTG_PLAN_SIG_FAST_VERIFY=1` 511,901 checks 0 mismatch). (b) ETB-untap twin (`etb_untap_lands`: Peregrine Drake, Cloud of Faeries) of the presence-gate rescue in `Solve::consider`, routed to the exact real payer `SubsetPayableWithFilters` | (a) `MTG_SOULFIRE_COUNT_SIG` (ON), slot `SOULFIRE_COUNT_SIG`; (b) same `MTG_UNTAP_RITUAL_COLOR` | (a) completeness fix (NO-GREEDY rule), measured below; (b) EDF byte-identical digests on 2,175 held-out games: never fires on the sample, kept as a sound completeness widening |
| f3fd0c213 | the Spasm rescue is EXACT: a widened subset must also pay in `SubsetPayableSequential` (resolves the untap between casts). Unit test `Soulfire own-target count is searched: the plan dedup keeps each count of one subset` (test/unit/test_rfx_pipeline.cpp) -- **written, NOT yet compiled/run** (mtg-test not rebuilt since) | `MTG_UNTAP_RITUAL_EXACT` (ON; plain env flag, no HeuristicArm slot) | d0 identical outcomes to widen-only; searched 2 faster / 0 slower vs widen-only |

Root causes established:
* **Handoff item 5 (Soulfire own_targets=1 missing from the Orchard prefix walk):** the autonomous powerset dedup keyed
  Soulfire by NAME only, so every own-target count of one subset collapsed to the first-ranked variant. On the
  post-Orchard-tap board costs tie and ot=0 survived; on the pre-tap board ot=1 was cheaper and survived. That is a pick
  inside the search window. Fixed by 387937e63 (key `#OT<k>` for k > 0, like `MTG_REPLICATE_SIG`). Only Hinata branches
  the count (`HinataProvider::BranchSoulfireOwnTargets`), so every other deck is byte-identical.
* **gi350 class (handoff9):** presence gate blind to the colours Spasm's untap returns. Fixed by da68c1225 + f3fd0c213.
  The fix's shape is parameter-keyed (`untap_x_mana_sources`, `etb_untap_lands`), not card-name keyed.
* **Remaining d0 slower games (NEW, this session, not fixed):** `$S/sfcls.py` (exile-count variant inline in this
  session) compares the first Soulfire's exile count, pre-Coin trace vs b21 trace, for the 39 Hinata d0 tier games
  slower than pre-Coin: in ~30 of 39 the new Soulfire exiles 1-3 FEWER cards (fewer opponent Spirits at declaration).
  Worked example smoke s1001 gi516 (pre-Coin T4, now T5): both games reach the identical T4 board; pre-Coin Soulfire
  exiled 7 (incl. Irencrag Feat + 2 Crackle), then Spasm, Spasm, Irencrag, Crackle won. New: ONE Orchard pre-tapped
  (`ABILITY:Forbidden Orchard`), the SECOND Orchard tapped inside Soulfire's own payment (after target declaration, so
  its Spirit is too late), 6 exiles, and the post-Soulfire re-solve finds no kill. The legal maximum (each Orchard
  tapped once per turn, every tap before declaration) equals the pre-Coin Spirit count, so this is the USER's ruling
  *"The token should be created before we cast and pay for the costs"*: an Orchard that will pay a Spirit-reader's cost
  should be tapped before declaration. `MTG_GREEDY_ORCHARD_PROMOTE` (OFF) is the nearest existing lever and does not
  do exactly this (see PROMOTE numbers). Next step: a canon in the greedy/executor that pre-taps every Orchard the
  payer would tap for a Spirit-reader cast, same colour (identical end mana, +1 Spirit before declaration); check
  whether the engine forces Soulfire to target every opponent creature (if so, an extra Spirit forces a deeper exile
  and the canon is not a pure dominance -- verify before calling it sound).

## (2) What remains, in order

1. **Read chain21's last job** (`hinata_smoke_d5_s1001`, one game gi24 in a long tail at 01:30 UTC). When
   `$S/chain21.status` has `DONE`: `cd <worktree>; python3 $S/deckagg.py $S/tier_b21` (per deck vs pre-Coin) and
   `python3 $S/ho/abcmp.py $S/tier_b21/w` (held-out arms; `base` = all defaults; `nos` = MTG_SOULFIRE_COUNT_SIG off;
   `nue` = MTG_UNTAP_RITUAL_COLOR off, EDF). The partial numbers (41/42 jobs) are in section 5.
2. **d8 b0 on b21 for every searched tier game slower than pre-Coin:** `python3 $S/mkd8.py $S/tier_b21 $S/d8b21.json`
   (written, not yet run) emits one job per game (`seed = base + game_index`, depth 8, budget 0). Run it as ONE pooled
   batch under the box lock (`flock build/scratch/claude_box.lock`), full threads, `MTG_RSS_CAP_GB<=18`:
   `$S/mtg-b21 --batch $S/d8b21.json --threads $(nproc) --game-log-dir $S/d8b21/w > $S/d8b21/out.txt 2> $S/d8b21/err.txt`.
   Each game must reach its pre-Coin turn or better (the job name carries `_pre<T>_new<T>`). Then update the doc's d8 b0
   table, including **reg d3 s2002 g23** (pre-Coin T5; still running on b17, below) and **smoke d5 g46 = T5** (pre-Coin
   5; done on b17, not yet in the doc).
3. **d0 residual** (+14 vs pre-Coin, 39 slower / 25 faster): build the "Orchard that pays a reader is pre-tapped" canon
   (section 1, last bullet), measure held-out (s7007/s9009 d0, and searched), keep it ON only if it is a sound fold;
   otherwise it is a USER-owned lever.
4. **Unit suite** on the final tree: `./build.sh release -- --target mtg-test` (via `scripts/box_lane.sh --slots 2` or under
   the box lock), then `UNIT_PAR_DIR=$S/unitNN bash scripts/unit_par.sh <bin> $(nproc)`. b19b: 4,905/4,905 pass (unit_par
   printed "4904/4905, counts do not add up": a test's stdout `[gods-dredge-depth1]` line split doctest's duration line in
   shard 53; every shard rc=0, every summary SUCCESS -- a harness parse artefact, not a failure). The new Soulfire unit
   test has never been compiled.
5. **Searched branching (~2x pre-Coin, handoff8 item 4):** census not re-run on b21. Remaining space: face x Orchard x
   level of genuine pre-tap options. `MTG_SOULFIRE_COUNT_SIG` adds Soulfire count branches (pre-Coin collapsed them too, so
   this one is extra vs pre-Coin but is mandated by the NO-GREEDY rule).
6. **Doc:** add "Session 9/10" to `docs/design/orchard-deck-slowdown-recovery.md` (gi350 root cause from handoff9, the
   Soulfire dedup root cause, exact rescue, EDF twin, the d0 exile-count finding, all numbers in section 5).
7. handoff8 items 6-7: coordination with `wip/cg-orchard-claude` (never edit its worktree); remove
   `.claude/worktrees/orchard-verify-claude` with `scripts/safe_worktree_remove.sh` after
   `python3 scripts/check_references_safe.py`.

## (3) USER rulings, verbatim (carried from handoff8/handoff9 and this session's brief)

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
- Brief (carried): target NO extra branches vs pre-Coin; budget-only recoveries are not an acceptable end state; a d0
  game is justified only if no legal ordering reaches the pre-Coin outcome (list with proof). Adoption bar: every slower
  game recovers at d8 b0 AND each deck's aggregate is net <= 0 vs pre-Coin.
- Parent brief (carried): mana floated from a pre-cast Orchard tap stays in the pool through the phase, and the Orchard
  makes any colour.
- Parent rulings (carried from handoff8): 1. Greedy-only changes move order only: keep default ON; scope only if valid
  only for Hinata. 2. FLAT_FOLD / PROMOTE / FILTER_EXACT_FEED clean only if net <= 0 on held-out seeds for EVERY deck that
  moves. 3. Filter-land payer: A/B per filter deck; do not accept GT. 4. Branching is the USER's central test; each fold
  default ON with VERIFY, unit test, census. 5. Then d8 b0, justified losses, unit tests. CG d0 belongs to the CG agent.
  6. The tier is the ONE big process: full threads (nproc), MTG_RSS_CAP_GB=18; lane jobs wait for it. 7. Reuse
  wip/cg-orchard-claude's OrchardTapFloatsAnyColour rather than a second implementation; make the twin fold and the
  symmetry fold compose; never edit that branch's worktree.
- This session's brief (from the parent): review the fix's shape (general, keyed on cards.json parameters, never a
  card name; greedy only beyond the horizon / d0 runner); PROMOTE default is USER-owned (report, do not adopt); other
  decks byte-identical unless the general version moves them; every remaining slower game recovers at d8 b0.

Standing rules: no timeouts; one big process under `build/scratch/claude_box.lock`, small work via
`scripts/box_lane.sh --slots <=2` (check `free -g`); `MTG_RSS_CAP_GB <= 20`; pooled `mtg --batch` only; no greedy in the
search window; "do nothing" always offered; sound folds / completeness fixes default ON, lossy changes default OFF and
USER-owned; NEVER accept GT; NEVER push `phase-1-2-deck-analyzer` or use `push_queue.py` -- push only
`wip/orchard-recover-claude`; never touch PRIMARY; never touch Codex PID 2688203 or the Coin launchers 2760531, 2761584,
2775190, 2805337; rebase only; never `json.dumps` cards.json; PID- or marker-keyed waiters only; rebuild mtg-test before
trusting unit results; never edit `src/` while a build of this worktree compiles; never edit wip/cg-orchard-claude's
worktree.

## (4) Running jobs (both started from Claude sessions; they may die when those sessions end)

| PID | what | output / marker | holds box lock? |
|---|---|---|---|
| 3884304 (`bash $S/chain21.sh`), child 3909910 (`$S/mtg-b21 --batch $S/d20/big.json`) | pooled b21 batch, 42 jobs, 41 done; last = `hinata_smoke_d5_s1001` gi24 | `$S/tier_b21/{out,err}.txt`, wins `$S/tier_b21/w/`; status `$S/chain21.status` gets `batch rc=...` then `DONE` | **YES** (`build/scratch/claude_box.lock`, since 00:18 UTC). The box is otherwise idle behind it (1/32 busy) |
| 3596487 (under box_lane 3593345) | `$S/mtg-b17 --batch $S/val/new_d8b0.json --threads 2`: reg d3 s2002 g23 at d8 b0 (pre-Coin T5), running ~9.5 h | `$S/val/new_d8b0.out` (line `hinata_regression_s2002__g23_d8b0` appears when done) | no (lane, 2 slots) |

Waiters: `while kill -0 3909910 2>/dev/null; do sleep 60; done` or `grep -q DONE $S/chain21.status`.
If chain21 dies before the last job: run only that job -- `python3 -c "import json;J=json.load(open('$S/d20/big.json'))['jobs'];json.dump({'jobs':[j for j in J if j['name']=='hinata_smoke_d5_s1001']},open('$S/d21/last.json','w'))"`,
then `flock build/scratch/claude_box.lock $S/mtg-b21 --batch $S/d21/last.json --threads 1 --game-log-dir $S/tier_b21/w >> $S/tier_b21/out.txt 2>> $S/tier_b21/err.txt`
(cwd = the worktree). If g23 dies with no result: `bash scripts/box_lane.sh --slots 1 --cap-gb 4 -- $S/mtg-b17 --batch <one-job manifest> --threads 1`
(b17 = the binary it was started on; on the final binary use mkd8.py instead).

## (5) Measurements so far

Binaries: `$S/mtg-b19b` = da68c1225 src; `$S/mtg-b20` = 387937e63 (not used for the batch); `$S/mtg-b21` = f3fd0c213 src
(the current candidate). `$S/mtg-test-b19b` = unit binary of da68c1225.

**Tier vs pre-Coin GT (deckagg.py; slower/faster = games; net = slower - faster; non-win scored 9):**

| binary | Hinata d0 | Hinata searched | Stuffy d0 | Stuffy searched |
|---|---|---|---|---|
| b17 (handoff8) | 41/19 net +22 | 19/10 net +9 | 2/8 net -6 | 2/0 net +2 |
| b19b (Spasm widen) | 39/25 net +14 | 26/7 net +19 | (not run; byte-identical by construction) | |
| b21 (41/42 jobs; smoke d5 s1001 missing) | 39/25 net +14 | **13/25 net -12** | 2/8 net -6 | 2/0 net +2 |

(b21 d0 rows also measured in the lane, `$S/d21/{ex,nx}`: exact on/off identical outcomes.)

**Held-out arms (abcmp.py; "slower" = the arm is slower than base):**
* b19b, `nu` (Spasm rescue OFF) vs base: d0 4 slower / 0 faster (fix helps +4); searched (d3+d5 s7007, 225 games)
  0 / 3 (widen-only hurt searched by 3); 2HG 0/0.
* b21 `nos` (Soulfire count key OFF) vs base: d0 0/0 (2,000 games); searched 7 slower / 5 faster (key helps +2);
  2HG 3/0 (+3). Units (budgeted, d3/d5/2HG): base 2.95M/15.4M/4.71M vs nos 2.63M/16.1M/3.85M.
* b21 vs b19b, exact rescue vs widen-only (b21 `nos` vs b19b `base`): searched 0 slower / 2 faster; d0 identical.
* EDF b21 `nue` vs base: byte-identical digests on all 5 jobs (d0 s7007/s9009 1000 each, d3 50, d5 100, 2HG 25).

**PROMOTE (`MTG_GREEDY_ORCHARD_PROMOTE`, OFF; USER-owned default):**
* b19b held-out, `pu` (PROMOTE on) vs base: d0 31 slower / 21 faster (net +10 against PROMOTE; it was 31/18 before the
  Spasm fix); searched 0 / 2 (2 faster with PROMOTE); 2HG 1 / 0.
* b21 tier d0 rows with PROMOTE on vs pre-Coin: 34/24 net +10 (vs +14 with it off) -- `$S/d21/pr`.
* Diag games (b19b and b21 identical): s1001 gi350 PROMOTE on T5 / off T6; s7007 gi696 and gi764, s9009 gi276 PROMOTE
  off T5 / on T6. The handoff9 hypothesis (the presence-gate defect explains PROMOTE's d0 losses) is REFUTED for those
  three games.

**Census per deck vs pre-Coin** (units / searched subsets / greedy subsets / CPU s; from handoff8, NOT re-run since):
Hinata pre-Coin 1.34M / 0.54M / 1.20M / 100; b18 2.07M / 1.06M / 3.17M / 203. Stuffy pre-Coin 215K / 95K / 117K / 7.4;
b18 341K / 132K / 173K / 17.3. No-extra-branches target NOT met. Census on b21 is owed (`$S/census`, see handoff8).

**Unit suite:** b19b 4,905 / 4,905 PASS (see item 4 for the count quirk).

**d8 b0:** see the doc's table (b16/b17). New on b17: smoke d5 g46 = T5 (pre 5). Pending: reg d3 s2002 g23 (pre 5).
The b21 slower set has not been run at d8 b0 yet (item 2).

## (6) Open USER decisions (surface them; never block)

1. **`MTG_GREEDY_ORCHARD_PROMOTE` default** (OFF now): held-out d0 31 slower / 21 faster with it on (net +10 against),
   searched 2 faster, 2HG 1 slower; tier d0 vs pre-Coin +10 on vs +14 off. Recommendation: keep OFF and replace it with
   the narrower "Orchard that pays a reader is pre-tapped before declaration" canon (section 1), which matches the
   USER's own ruling; delete PROMOTE if the canon subsumes it.
2. **`MTG_SOULFIRE_COUNT_SIG` (ON):** a completeness fix under the NO-GREEDY rule, so ON by rule; it adds Soulfire count
   branches that pre-Coin also lacked (the USER's "no extra branches" target). Held-out: searched +2, 2HG +3, d0 0.
   Information for the USER rather than a decision, unless they want it scoped.
3. Carried from handoff8: defaults of `MTG_HINATA_ORCHARD_HOLD_EVAL`, `MTG_HINATA_ORCHARD_READER_GATE`,
   `MTG_HINATA_ORCHARD_READER_FOLD`, `MTG_STUFFY_ORCHARD_READER_FOLD`, `MTG_STUFFY_ORCHARD_CHAIN_CREDIT`,
   `MTG_ORCHARD_HOLD_EVAL_GREEDY_ONLY`; `MTG_FILTER_EXACT_FEED` moves filter-deck play (held-out clean: Hinata/Morph/TH
   +1 each, others 0); budget-only recoveries (searched slower games that recover only at d8 b0).
4. Hinata d0 is still +14 vs pre-Coin (needs the canon in item 3 of section 2); Hinata searched is -12 on 41/42 jobs
   (the bar needs the last job, and d8 b0 for each of the 13 slower games).
