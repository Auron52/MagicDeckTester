# NC-K vote stage 2: lossless reuse, sound folds and re-prices (idea agent `nck`, 2027-01-02)

Scope: the NC-K vote's stage 2 (every candidate re-searched on every world, the completeness rounds, the 4x
re-scores), which the set9 ledger put at **39% of duel CPU** (`logs/duel/cost-ledger.md` section 2d). Constraint
(USER rulings in `logs/duel/set11-review/FIX-BRIEF.md`): no fewer or shorter forecasts, K >= 8, no cut to the
counterfactuals; lossless reuse defaults ON (*"not redoing playouts we have already done is one of those"*); a lossy
prune needs data and the USER's agreement. Base: `wip/ctl-int13ke` 9e201dfc89. Code: branch `wip/idea-nck`.

Inference only. No build or game was run; the new code was checked with `g++ -fsyntax-only` through the box lane.

## 0. Summary

| # | idea | class | state | expected effect (this doc's measurements) |
|---|---|---|---|---|
| N1 | **Dig-twin cell fold**: a no-dig twin "X" takes its dig base "X dig"'s cell on every world where the base's root census proves the base did not dig | sound fold (the dig fold's premise, one level up) | **code, DEFAULT OFF + verify mode** `MTG_NCK_DIG_TWIN_FOLD`, `_VERIFY` | dig-twin cells = **6.2% of all restricted-cell units** in 140 traced votes, 96% of them equal-valued to the base; the S2 share alone is 4.8% |
| N2 | **Round proposer's own value**: a completeness-round proposal takes its proposing world's value from that COMPLETE round search, as stage-1 proposals already do | lossless when complete; accounting not identical (a budget re-price) | **code, DEFAULT OFF** `MTG_NCK_ROUND_OWN` | 1 of K round cells per round candidate: ~1.2% of stage-2 units in the traces, more on the EE / Merfolk / Stompy round-heavy sides |
| N3 | **Complete-world bound**: a world whose stage-1 search was complete bounds every candidate there (no win on that world => no candidate wins there; a win at T => no candidate beats T) | sound fold if "complete" is exact; lossy otherwise | **check instrument built** (`MTG_NCK_COMPLETE_BOUND_CHECK`, log only); lever not built (section 4a) | NW-world cells that stayed NW = **15.3%** of cell units; the bound tightening on won worlds is extra. Must first prove completeness (44 of 1,358 NW-world cells DID win) |
| N4 | **P5 (slow-merfolk a2): the exclusion round applies what it excludes** | sound fold | **code, DEFAULT OFF + verify mode** `MTG_NCK_EXCL_FOLD`, `_VERIFY` (section 5a) | **47%** of round candidates in the traces are twins of an earlier candidate (84 dig, 83 axis of 356); round cells 10% + exclusion searches 15.5% of stage-2 units |
| N5 | **Per-world cache carry** across the vote's phases (stage 1 -> stage 2 -> rounds -> re-scores) | lossless reuse iff every per-game cache is unit-neutral | design only | every cell re-builds its world's per-game caches from empty up to 2 + 2R + S times per decision; size unknown without a profile |
| N6 | P2 / P6 / P7 (already built, OFF) | re-price | unchanged | see ledger; the new numbers below re-rank them |

**Ranking for the current 5 decks** (by value x confidence): N1 (cheap, sound, code ready, 5-6% of cell units), N4
(sound, biggest on EE/Merfolk/Stompy round-heavy votes, needs TurnSolver work), N3 (largest ceiling, needs a
completeness proof first), N2 (small, easy), N5 (design).

## 1. Where stage 2's units go now

**set11 (int13j binary, 4,239 NC-K decisions, `[nc-k]` summary lines of `build/scratch/duel/set11/batch.err`):**
2,060 decisions ran stage-2 work (a vote, or extra units). Total stage-2 units 2,387 M. By vote class:

| class | votes | units | share | votes whose pick != world 0's own proposal |
|---|---|---|---|---|
| plain (no round, no re-score) | 605 | 1,012.6 M | 42% | 444 |
| re-score only | 238 | 430.6 M | 18% | 184 |
| round only | 673 | 506.2 M | 21% | 457 |
| round + re-score | 544 | 437.6 M | 18% | 447 |

**Stage 2 changes the played plan a lot**: 1,532 of 2,060 votes (74%) play something other than world 0's own
answer. So stage 2 is the decision, not an overhead on top of it; none of the ideas below removes a vote. By pairing,
set11's stage-2 units are 66% in the four Cyclone pairings (Cyclone-EE 20.5%, EE-Cyclone 19.9%, Stompy-Cyclone 16.5%,
Cyclone-Stompy 9.2%); the other 11 pairings are 2.7-4.2% each.

**Inside the votes (140 traced votes, single-game `MTG_NCK_TRACE=1` replays on int13j/int13k binaries:
`build/scratch/{s11fix-repro/r1-r4,s11fix-cyc/R1-R3,int13k/rep/{v1,v2,v3,v4,v7,b1,b2},s11fix-sb/R1,int13kd/rep/kb-*}`;
parsers in `build/scratch/idea-nck/*.py`, re-runnable in seconds):**

| phase | units | share of stage-2 units |
|---|---|---|
| stage-2 cells (every candidate x every world) | 56.8 M | 63.7% |
| completeness exclusion searches (extra minus every traced cell) | 13.8 M | 15.5% |
| 4x re-score cells | 9.3 M | 10.5% |
| completeness-round cells | 8.9 M | 10.0% |
| land-swap / honest twin cells | 0.3 M | 0.3% |

These replays are Cyclone-heavy (as is set11's cost); the set9 ledger's EE and Merfolk sides had far more of their
stage-2 units in rounds (84-90% of stage-2 units in votes that had a round).

**No (candidate, world) pair is scored twice at the same settings.** `known[c][k]` guards every cell, candidates are
deduped by key, and world k's own proposal is already read from its stage-1 search. The only deliberate repeat is the
4x re-score. The waste is elsewhere: (a) cells that are provably the same search as another cell (twins: N1, N4);
(b) cells whose answer an earlier COMPLETE search already contains (N2, N3); (c) per-world caches rebuilt from empty
at every world switch (N5).

## 2. N1: the dig-twin cell fold (code, DEFAULT OFF)

**Mechanism.** `MTG_DIG_SEARCHED_CHOICE` gives a dig plan two root siblings in one `dig_group`: the base
(`dig_choice == 2`, key "X dig") and the no-dig twin (`dig_choice == 0`, key "X"). Inside one search the twin is free:
the dig fold (`DigFoldMemo`, TurnSolver.cpp) declines it when the base's apply ran to the end without digging, since
the twin's state IS the base's. The vote cannot use that: when both keys are candidates (world j proposed "X dig",
world k proposed "X", or a land twin / round found one of them), each is a separate restricted search on every world,
and in the twin's cell the base is not admitted, so the fold never fires. Measured: 97 base/twin pairs in the 140
votes; the twin's cells cost **4.7 M units = 6.2% of all cell units** (3.6 M = 4.8% in stage 2, 1.0 M in rounds), and
593 of 616 twin cells (96%) read the same value as the base on that world (the 23 others are worlds where the dig was
real, or cache/budget noise).

**The fold.** The base's cell on world k runs with a *dig census* armed on its root filter (`nck::RootFilter::
dig_census`): `Admit` records the dig_group of every root plan carrying the twin's key (those are not admitted in the
base's cell) and `NoteDigApply` (FSLineWin's root loop, right after `dig_fold.Record`) records every admitted base's
apply. `nck::DigCensusClean` accepts the cell only if every admitted plan (over every pass of the search, as
`admitted` counts them) was a dig base whose apply ran to the end without digging, and the root offered exactly one
twin per such base (the same groups as a multiset). Then the twin's restricted search on world k would start from the
same post-apply states in the same enumeration slots: the same search. In `eval` (the sequential route), the twin's
1x cell on world k takes the base's value, FIT depth and completeness bit (`csame`), and the vote BOOKS the base's
units for it (`extra`, `cell_units`, `n_cells`, `t_vote_cells`), so the pool test, the completeness price and every
later test read the numbers they would read without the fold. It folds only where that world gives the twin no line
the vote would keep (`nck::DigTwinFoldCell`: the value is a no-win, or the twin already holds a line from a lower
world; `take_line` keeps the lowest world's line). The re-score (4x, deeper), the fidelity re-price and a cell cut at
the vote pool's share never stand for a twin (`digc[c][k].clean` is cleared there). Lanes (`MTG_DUEL_PAR_WORLDS`)
are untouched: their commit order is timing-dependent, and batch runs are sequential anyway.

**Soundness class.** Sound identity fold, the same state-identity premise as `DigFoldMemo` (which is ON). It is not
guaranteed byte-identical to today: the twin's own cell runs later, with the world's caches in a different state, so
where caches are not unit-neutral (`docs/design/cache-unit-neutrality-audit.md`) its value or units can differ by
noise. That is why the default is OFF until the verify run below reads clean.

**Files.** `src/ai/NcK.h` (RootFilter census fields, `Admit`, `NoteDigApply`, `FilterScope::ArmDigCensus`,
`DigCensusClean`, `DigTwinFoldOn/VerifyOn`, `DigTwinFoldCell`, `DigBaseOf`); `src/ai/TurnSolver.cpp` (one line after
`dig_fold.Record` in FSLineWin's root plan loop); `src/ai/AIEngine.cpp` (`CellRes::dig_clean`, census arming in
`cell_search`, `digc` table, `dig_fold` before `eval`, fidelity invalidation, `digfold=` in the `[nc-k]` summary);
`test/unit/test_idea_nck.cpp` (census is log-only, every broken premise is unclean, the fold test, the key pairing).

**Validation.**
1. Unit: `mtg-test -tc="idea-nck*"` (5 cases).
2. **Identity check (the gate for default ON):** replay the traced repro games with `MTG_NCK_DIG_TWIN_FOLD_VERIFY=1
   MTG_NCK_TRACE=1` (verify runs the twin's real cell and prints `[nc-k]   digfold verify ... same_units=.. same=..`
   per foldable cell; play is exactly today's). Suggested set: `s11fix-repro` r2/r3 (Merfolk/Cyclone), `int13k/rep/b2`
   (MBurn, many dig twins), one EE-Merfolk and one Stompy-Merfolk set9/set10 game (the slow-merfolk R13 deals had
   no-dig twins in every round). Expect `same=1` on every line; a `same=0` line is either a real dig the census missed
   (a bug: fix the census) or cache noise (then say so: the fold is still sound; the USER may still want ON).
3. Then ON as a play change: unit + the pairing repros, accept the GT; a held-out A/B is not required for a sound fold
   (CLAUDE.md "collapse wasted search unconditionally"), but a small-set CPU read (`[duel-cost]`, `digfold=` counts)
   shows the gain.

**Risks.** A root path that applies a base without reaching the record site is conservative (unclean, no fold). A
pass that stops early (budget) before a twin's slot makes the multiset differ (no fold). The remaining risk is a base
whose apply "did not dig" by `g_apd_last_dug` while its state still differs from the twin's; the in-search dig fold
carries exactly the same risk today, and the verify mode measures it.

## 3. N2: the round proposer's own value (code, DEFAULT OFF)

**Mechanism.** Stage 2 reads world k's own proposal at world k's own search's value (no cell; `MTG_NCK_RESCORE_OWN`
off). A completeness round's world-k search (every scored plan excluded) also proposes a plan X with X's value on
world k, but `score(before)` then searches X on world k again with the root restricted to it. With
`MTG_NCK_ROUND_OWN=1`, when that round search was COMPLETE (`RescoreSameSearch(depths[k], reached, fit, used, limit)`:
every depth, the FIT pass at full depth, budget left), X's cell on its proposing world takes the round search's value
and line (as a stage-1 proposal's). A complete search's best child is exact, and X's restricted search is the same
subtree at the same depth and pass.

**Effect.** One cell per round candidate (1 of K), only where the round search was complete: at most ~1.2% of
stage-2 units in the traces (round cells 10% / K = 8), more on EE / Merfolk / Stompy sides whose cells are not
budget-bound. Small; included because it is ten lines and of the USER's "not redoing playouts" kind.

**Class.** Lossless in value where it applies; NOT accounting-identical (the skipped cell's units are not spent, so a
later `extra >= pool` test admits more), so a budget re-price. DEFAULT OFF until a small-set A/B; the parallel
completeness route (`MTG_NCK_PAR_COMPLETENESS`, OFF) does not record round proposals (wire it if that lever is adopted).

**Files.** `src/ai/AIEngine.cpp` (`RoundOwn` / `round_own`, recorded in the sequential completeness loop, consumed at
the top of `score(from)`), `src/ai/NcK.h` (`RoundOwnOn`).

**Validation.** A paired A/B on the small set (the round-heavy pairings EE-Merfolk, EE-Stompy, Stompy-Merfolk,
Merfolk-EE first) reading the pick per decision (`[nc-k] pick=`) and stage-2 units; expect identical picks in most
votes and fewer `extra_units`.

## 4. N3: the complete-world bound (design; the largest ceiling)

**Mechanism.** If world k's STAGE-1 search was complete at its depth d (no budget cut, FIT pass at d, no root
truncation), its best win turn W_k is the exact optimum over every root plan at depth d. Every stage-2 cell on world k
searches ONE root plan at the same depth d (`want = depths[k]`). So:
* **W_k = no win** (the world's own search found nothing): every candidate's cell on world k is a no-win (if the
  candidate is playable there) or absent. Fold them all: no search.
* **W_k = T**: no candidate can read better than T on world k. Use it in the sound bound (`nck::CannotBeat`: an unscored
  world counts as a win at max(now, T) instead of now) and in the leader choice. More candidates bounded, sooner.

**Evidence (140 traced votes).** Cells on worlds whose own search found no win: 1,358 cells; 1,314 stayed no-win
(**10.1 M units, 15.3% of cell units**), 44 won (4.0 M units). Cells on won worlds: 1,699 read exactly W_k, 1,331
worse, **50 better** (5.1 M units). The 94 "beat the world's own best" cells are the problem: almost all sit at the
decision budget (used ~ 90,000-150,000, i.e. the world's stage-1 search was budget-bound on a bigger tree), a few are
cheap (`int13k/rep/b2` world 3: own d4 T12, a Searing Blaze cell read T11 in 608 units), which means either an
incomplete stage 1 or a non-monotone search (root beam `g_esc_beam_width`, gdom width, tractability caps, FIT pass
choice). The bound is exact only if "complete" is exact.

**Design.**
1. Instrument (no play change): capture per world `used/limit` of the stage-1 budget (`run()` in AIEngine.cpp, and
   world 0's `budget`), `nck::t_fit_depth`, the reached depth, and the FSLineWin truncation counter across the search
   (`g_fs_trunc_events`, needs a TurnSolver accessor). `complete_k = RescoreSameSearch(depths[k], depths[k], fit_k,
   used_k, limit_k) && trunc_delta_k == 0`.
2. Verify mode `MTG_NCK_WORLD_BOUND_VERIFY`: run every cell as today and print, per cell on a complete world, whether
   the cell violated the bound (`win < W_k`, or a win where W_k is none). Run it on the repro set above plus a few
   set11 deals per pairing. Zero violations on complete worlds => the fold is sound as instrumented.
3. Lever `MTG_NCK_WORLD_BOUND` (OFF until 2 reads clean): (a) NW-world fold: needs playability without a search, so
   record each world's root KEY census during stage 1 (an `Admit`-style hook that records every root plan's key while
   the filter is inactive; RootKey is already computed there under a filter), then a candidate absent from world k's
   census is absent (-1), present is a no-win; (b) the LB in `CannotBeat` and `RescoreTargets`' best case (re-scores
   run deeper than d, so NOT in the re-score: the LB holds only at depth d).
4. Accounting: a folded NW cell books nothing or books a nominal cost; either way it is a re-price, so the lever is an
   A/B item, not an identity (unless every folded cell is booked at what it would have cost, which is unknown).

**Class.** Sound fold if complete_k is exact (verify proves it); until then treat as lossy (default OFF, data + USER).

### 4a. The check instrument as built, and why a "complete" world could be beaten (2027-01-02)

**Correction to the evidence above.** The 44 of 1,358 no-win-world cells that won (and the 50 cells that beat a won
world) were counted WITHOUT any completeness filter: the `[nc-k]   own k=..` trace line carries the world's depth and
win turn but not its budget, FIT depth or truncations, and the `used=` figures quoted were the CELL's units. So those
94 cases say nothing yet about worlds whose own search was complete; the "budget-bound" reading was an inference from
the cells' units. The instrument below is what can answer it.

**`MTG_NCK_COMPLETE_BOUND_CHECK=1` (log only).** Each world's stage-1 search records a `nck::SearchRec`: depth asked /
reached, the FIT depth (`t_fit_depth`), used / limit of its budget (`run` now stores them in `nck::t_run_used/_limit`;
world 0 reads the decision's `budget`), and the truncation events (`TurnSolver::TruncEvents()` delta) and binding budget
tests (`budgetbind::t_binds` delta) it booked. Every cell keeps its evidence in the vote's per-cell record (`DigCell`:
mode 1 = 1x cell at the world's depth, 2 = a re-score / deeper want, 3 = N1's fold, 4 = a fidelity re-price taken,
5 = N2's round-own value; mult, want, reached, fit, used, limit, pool cut, admitted). Just before the pick (every value
final) the vote prints, for every world that reads complete at the depth it reached (`CompleteReached`:
`RescoreSameSearch(reached, reached, fit, used, limit)`, the depth every cell there runs at), each candidate cell that
beats the world's own result (`nck::BeatsWorld`; the world's own plan is skipped):
`[nc-k-bound] VIOLATION job seed T side pre round world own own_win own_search: want reached fit used limit trunc binds
complete_asked strict | cand {key} win cell: mode mult want reached fit used limit vcut admitted csame`, then a summary
line per vote (`complete_worlds strict cells violations strict_violations violations_1x`). `round` is the completeness
round that added the candidate (0 = stage 1/2). Arming it keeps the vote sequential (like `MTG_NCK_TRACE`;
DuelParWorlds.h proves that plays the same), so every world is captured. Unit test: `BeatsWorld`, `SearchRec`'s three
readings.

**Why a world search that reads "complete" could still be beaten (code reading; the check's fields separate them):**
1. **"Complete" ignores truncation.** `RescoreSameSearch` (the vote's notion, also behind `csame` and N2) tests depth,
   FIT depth and `used < limit` only. It does not see the truncation events the engine books elsewhere for the same
   purpose (`LandTwinMark::Clean`, `MTG_REFUTED_FOLLOW`): the near-leaf escalation beam (`g_esc_beam_width`, top-W by
   value), constant-leaf exhaustion, a budget-starved memo reuse, a refused tranche bound, condemnation drops, the
   per-decision work ceilings. A world search cut that way still reads complete. The check prints `trunc`/`binds` and
   `strict`; if the violations sit on `strict=0` worlds, completeness is MIS-REPORTED and the fix is to use the strict
   reading (a defect in how N2 and `csame` read completeness too, worth fixing on its own).
2. **The cutoff differs.** In the world search every root plan's subtree runs under the incumbent's cutoff
   (`FsChildCut(.., cut_best(), ..)`); the cell runs one plan with no incumbent. With exact search that is sound
   (strictly-better B&B). It stops being sound when a memo or the TT returns a value computed under a different bound:
   the ident-mismatch probe traced 96% of same-state mismatches to exactly that (`MTG_TT_CAP=1` cut the rate 27x, see the
   MTG_FS_PRE_STATE_SKIP comment). A cell can then find a line the world's subtree refuted through a bound-tainted entry.
   The check shows this as `strict=1`, mode-1 cells at the same reached / fit depth beating the world by a turn or two.
3. **World 0 runs with different settings.** Its search is the decision's own (`FullSearchLineHybrid(view0, ..., fd_tt,
   &budget, ...)`): `fd_tt` is the game-persistent rollout cache under `MTG_LEAF_CACHE` (DEFAULT OFF) or the engine's
   `m_shared_tt` when a host set one, while worlds 1..K-1 and every cell pass `nullptr` (a per-call table). Where either is
   live, a leaf stored in an earlier decision (another view, another cutoff) can differ. Violations concentrated on
   `world=0` point here; with both off this mechanism is inert.
4. **Re-priced cells are not the same search.** A 4x re-score (mode 2; `mult`, deeper `want`, a FIT floor) or a
   fidelity re-price (mode 4) legitimately searches more than the world did; the LB holds only at the world's depth and
   budget. The check counts `violations_1x` separately; only mode-1 violations are evidence against N3.
5. **Root-level holds.** The root's held ends (the in-horizon hold `idh_pending`, the progress / life-twin /
   spare-instant ties) skip plans that "could only tie" the incumbent. They are ORDER among equal win turns by their own
   comments, so they should never hide a strictly earlier win; a violation whose candidate the world never scored would
   test that claim (the world's `fs` dump with `MTG_FS_ROOT_DUMP_TURN` shows which plans its root scored).
6. **Budget-bound worlds (not a defect).** A world whose search spent its budget, stopped deepening, or ran a shallower
   FIT pass is not complete; the check excludes it (`CompleteReached` false) and those are, by the earlier reading, most of
   the 94.

**Next step (parent, CPU):** replay the 140-vote repro set (section 1) and a few set11 deals per pairing with
`MTG_NCK_COMPLETE_BOUND_CHECK=1 MTG_NCK_TRACE=1` (`grep '\[nc-k-bound\]'`). Zero mode-1 violations on `strict=1` worlds
=> N3's lever (3a/3b above) is a sound fold on strict worlds; violations on `strict=0` only => switch the completeness
reading to strict (fix 1); mode-1 violations on `strict=1` worlds => mechanism 2 or 3: replay the cell and the world with
`MTG_TT_CAP=1` / `MTG_LEAF_CACHE=0` to attribute, then fix the memo's bound handling rather than the bound.
**Effect.** Up to ~15% of cell units on non-Cyclone sides (their cells and stage-1 searches are rarely budget-bound;
P7's note: "Cyclone's cells run to ~61k of the 90k budget; others are not budget-bound"), plus the bound gain. Small
on Cyclone, whose worlds are budget-bound and whose cost dominates set11.

## 5. N4: P5 re-measured (designed in `logs/duel/slow-merfolk-nck.md` a2, not built)

The design stands as written there (FSLineWin's root loop under an EXCLUDE filter applies the excluded plan, records
its post-apply key in `bp_seen_states` and arms the dig fold, then skips it; the same at the wave / tranche `Admit`
sites; the node-host path must not run for an excluded plan). New numbers, same 140 votes: of 356 completeness-round
candidates, **84 are dig twins and 83 axis twins** of an earlier candidate (47%); their cells are 4.6% of cell units in
these Cyclone-heavy replays, and each also cost a slot in an exclusion search and keeps rounds going (a round ends
only when no world finds a new key). In set9 (slow-merfolk r2) twins were 59% of one round's cells. N1 does not cover
this: a round twin's base is often excluded, not a scored candidate on the twin's world at that point, and the round
search itself is where the waste starts. Build N4 in TurnSolver.cpp with a digest check on the R13 Merfolk deals (twins
gone, picks unchanged except where a twin was played). Class: sound fold, default ON after that check.

## 5a. N4 as built (2027-01-02, second agent; DEFAULT OFF)

**Mechanism (TurnSolver.cpp, FSLineWin's pass root).** When the root runs under an EXCLUDE filter (a completeness
round's world search; `nck::t_filter.active && !include`) and `MTG_NCK_EXCL_FOLD` or `_VERIFY` is on, a pre-pass before
the plan loop applies every excluded root plan (`RootFilter::Excluded`, membership only, no `admitted` count) on a
scratch copy of the root state, with the same node-capture pointer the loop would pass, and records its post-apply
`BuildDedupKey` in `nck::ExclStateSet` under the excluded plan's key. The search budget is saved and restored around
each scratch apply, so the search's unit accounting is unchanged (the game-work meter keeps the CPU). An apply that
pends at a breakpoint node or spends a unit inside the apply is NOT recorded (conservative). In the plan loop, after the
existing post-apply dedup block (so an ordinary dedup hit keeps its own path), an admitted plan that the dedup may skip
(`PlanDupSkippable || FsPreStateSkipOn`, the dedup's own predicate), whose apply ran to the end and spent no unit, and
whose post-apply key is an excluded plan's, is skipped with the dedup skip's bookkeeping (no-win probe value, beam
refund, `FswDeclinedTrace` reason `nck-excl-fold`). The search then returns the next genuinely different plan.
The pre-pass makes the fold independent of whether a twin sorts before or after its base in `pre`.

**Soundness.** The dedup's own state-identity premise: the excluded plan was scored on every world, and on THIS world
the twin's post-apply state is exactly its state (exact key, no land-twin "uncut twin" relaxation), so the twin's value
here is the excluded plan's. A twin that is not inert on another world j is not skipped by world j's search. Not
covered (no fold, so only fewer folds): walker wave variants, group tranches, Revelation packages, and a node's
breakpoint children. Not byte-identical even in verify mode: the scratch applies warm per-game caches, so where a cache
is not unit-neutral a later search can differ by noise.

**Booking (AIEngine.cpp, the vote's `excl_fold_after`).** A folded twin never becomes a candidate, so its K cells are
not run. After each round search the vote reads the root's record (`RootFilter::excl_pairs` = (twin key, excluded key),
`excl_folds`) and books, at most once per excluded candidate per vote, the K cells of the twin that search would have
returned today: `nck::ExclFoldBookTarget` picks the best winning excluded value on that world among the folded twins'
bases, when it is no worse than the returned line (a tie books). Each world is booked at the base's last 1x cell units
(`DigCell::used1`, a new field; the round estimate `cell_units / n_cells` where the base has no 1x cell there), into
`extra`, `cell_units` and `n_cells`. So the pool test, the completeness price and every later test read what they would
have read. What cannot be booked: the extra round today's twin would have started (a round ends when no world finds a
new key), and the exclusion search's own subtree units for the skipped twin (as with every dedup skip). Both the
sequential and the parallel completeness routes call it. `MTG_NCK_VOTE_POOL` (OFF) is not told about bookings.

**Verify (`MTG_NCK_EXCL_FOLD_VERIFY=1`, wins over the fold).** Nothing is skipped; hits are recorded; after each round
search the vote prints `[nc-k]   exclfold verify k=.. returned {T} = twin of excluded {E}: excluded value=.. returned
win=.. same=0|1` whenever the search RETURNED a plan the fold would have skipped (the event the fold removes). `same`
compares the round search's value with E's cell on that world; those are two separate budgeted searches, so a `same=0`
line is either noise or a key hole, and the pair is a repro.

**Log fields.** The `[nc-k]` summary line gains `exclfold=` (twins skipped across the vote's round searches) and
`exclbook=` (bookings). With `MTG_NCK_TRACE=1` each booking prints `[nc-k]   exclfold k=.. folds=.. booked twin of {E}`.

**Unit tests** (`test/unit/test_idea_nck.cpp`, 4 new cases): `Excluded` is membership only and the scope resets and
restores the record; the state set's first-name rule; `ExclFoldAct` folds only with every premise, is `kNone` whenever
unarmed (the identity: flag off or not an exclude root changes nothing), and verify never skips; the booking target.

**Validation owed (parent):** build, `mtg-test -tc="idea-nck*"`; then replay the traced round-heavy repros (slow-merfolk
R13 deals, `s11fix-repro` r2/r3, `int13k/rep/b2`) with `MTG_NCK_EXCL_FOLD_VERIFY=1 MTG_NCK_TRACE=1`: every `exclfold
verify` line is a twin the fold removes; expect `same=1` on most (noise otherwise), and count them per vote (the
measurement says ~47% of round candidates). Then `MTG_NCK_EXCL_FOLD=1` on the same deals: `exclfold=` > 0, twins gone
from the candidate lists, `exclbook=` close to the number of round twins, picks unchanged except where a twin was
played (16 set9 votes played a twin). As a sound fold it then goes ON as a play change (unit + repros + GT accept).

## 6. N5: per-world cache carry (design only)

`nck::InstallSample(k)` (DuelRunner.cpp `InstallNcKSample`) calls `TurnSolver::ClearPerGameCaches()` at every world
switch, because a per-game cache filled under world j's forecast / library must not be read under world k's. The
vote switches worlds at every phase: stage 1 (k = 0..K-1), the leader phase, stage 2 world-major, each round's K
exclusion searches and its cells, every re-score cell (even two consecutive cells on the same world are separated by an
install). So world k's solve memo, M1 memo, enum memo, breakpoint plan cache, mana cache and hybrid learned state are
rebuilt from empty 2 + 2R + S times per decision. Keeping a per-world snapshot (swap in world k's caches at install,
swap out at the next install) is sound in content (every entry was made under world k). It is unit-identical only for
unit-neutral caches; the audit lists drifting ones (the plan pool's residency, the lazy-entry price). Memory: K copies
of the per-game caches (tier-1 fixed allocations are per thread; the plan-pool view is per thread under parworlds).
Cheapest first step: skip the clear when `InstallSample(k)` re-installs the world that is already installed (re-score
cells on one world; with a serpentine phase order, one world per phase boundary). Needs a CPU profile of one heavy vote
(which cache misses dominate cell CPU) before any code; not proposed for now.

## 7. The built re-prices (P2, P6, P7), re-ranked by these numbers

* P2 (`MTG_NCK_COMPLETENESS_PRICE`): rounds + exclusion searches are 25.5% of stage-2 units in the traces and 39% of
  set11's stage-2 units sit in round votes. Still the right shape; N4 first makes each round cheaper, so P2's A/B
  should run with N4 on.
* P6 (`MTG_NCK_RESCORE_BASE_CEIL`): re-score cells are 10.5% of stage-2 units in the traces; set11's re-score votes
  hold 36%. Unchanged.
* P7 (stage-2 cells at a fraction of the budget, USER-owned): the stage-2 cells are 64% of stage-2 units; for Cyclone
  (budget-bound) P7 is the only lever here that bites; for the other four decks N1/N3 cut the same cells soundly.

## 8. What was checked

* `g++ -fsyntax-only` (box lane, 1 slot) on `src/ai/AIEngine.cpp`, `src/ai/TurnSolver.cpp`,
  `test/unit/test_idea_nck.cpp` with ctl-int13k's Release flags (`build/scratch/idea-nck/syntax.py`). All three: rc=0, errors=0.
* No new definition sits in an anonymous namespace that another TU declares (all new code is header `inline` in
  namespace `nck`, or local to AIEngine.cpp's vote lambda).
* Not run: the unit test, any game. The parent's integration build compiles and runs them.

## 9. Questions for the USER

None blocks the work. One item becomes a USER decision once its data is in:
* **N3 (complete-world bound)** is a sound fold only if the verify run shows zero violations on worlds marked
  complete. If it shows some (root beam / caps make "complete" inexact), the fold would remove lines the cell could
  find, i.e. a lossy prune needing your agreement and a held-out A/B. My default: build the verify instrument first and
  only propose the lever if it reads clean.
