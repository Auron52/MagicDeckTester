# Algorithmic inefficiency in the search

Line numbers are the snapshot's; `TS` = `src/ai/TurnSolver.cpp`, `AE` = `src/ai/AIEngine.cpp`.
READ = seen in the code. MEASURED = a number already recorded in the repo. INFERRED = my reasoning. Nothing was run, so
**no saving below is demonstrated**; each item names the cheapest measurement that would size it.

**Overall.** The search is already heavily folded: per-candidate dedup, wave retirement, tie prune, a game line cache, bottom-trial
cuts. The one structural gap I found is reuse **between the passes of one decision**: the "per decision" memos are emptied at
every pass, and the census used to look for duplicates is scoped the same way, so it could not show this. Items 1, 2 and 5 are that
gap; items 3 and 4 are its counterpart in the other search loop.

---

## perf_algo-1. The "per decision" memos are emptied at every pass (inefficiency, high)

**Evidence (READ)**
- `g_decision_epoch` is documented as "bumped at each committed-decision driver entry" and scopes "the per-decision caches" (TS:5072-5079).
- It is also bumped at every root `FSLineWin` call: `const bool bp_root = (g_fsline_nest == 0); if (bp_root) { ++g_decision_epoch; }` (TS:149699-149700).
- The deepening ladder makes one such call per pass (TS:155338), one more when an aspiration bound fails (155349), and one more for
  the fill-in (155412). The fill-in's comment says "the interior memo is warm"; that holds for the line cache, not for these memos.
  The probe ladder and the escalation each add their own passes.
- Memos lost each time (`grep -n g_decision_epoch src/ai/TurnSolver.cpp`):

| Memo | Check | Does a hit save billed units? |
|---|---|---|
| Greedy turn solve (`solvememo::t_cache`) | 72824 | Only on decks that charge the greedy walk or an equip-route trial |
| Main-1 plan lists (`enummemo`) | 132586 | Same |
| Main-2 plan lists | 132876 | Same |
| Preparation endpoints (`prepplymemo`) | 133163, 133172 | Yes |
| Searched second main (`t_m2cache`) | 163858 | Yes |
| Rollout first main (`m1memo`) | 164058 | Yes |

- The code disagrees with itself about the scope: 71934 says "ONE decision", 163955 says "the same per-pass scope as the m2 memo".
- The stated safety argument is that the key's library digest is sound "only inside one decision". Passes of one decision start from
  the same root and library, so that argument already covers reuse across passes (INFERRED; the existing verify modes test it).

**One memo does need the pass scope:** `xmmemo` (137369, 137403). Its proof relies on the budget being spent for the rest of *this pass*.

**What the repeats are.** Pass k expands again every interior node pass k-1 expanded, because the line cache is keyed by remaining
depth. Its lists are identical. `cross-decision-tree-reuse.md` puts the re-derived interior at "roughly 15-20% of a pass" by
arithmetic, and measures interior work at 83% of units on a model-leaf deck but only about 10% on rollout-leaf decks (MEASURED).
So expect a real gain on model-leaf, probe and leafless passes, and little on plain rollout ladders apart from repeated turn solves.

**Change**
1. Add `g_pass_epoch`, bumped at 149700. Point `xmmemo` at it. Leave `g_decision_epoch` to the real drivers (156154, 159209).
   Standalone `FullSearchLine` callers must bump the decision epoch themselves. `P18EpochIsolate` (154304) must save both.
2. Stage A: carry the greedy solve and the two list memos. Stage B, separately: the other three.
3. The list memo keeps plans only from the **second** visit (first-visit marker, 132841). With the scope widened, pass 2 stores and pass 3
   hits. A ladder that commits at pass 2 gains nothing from the lists unless they are stored on the first visit when a next pass is likely.

**Play.** Stage A: byte-identical except on decks where a hit skips billed units (Snow's greedy charge, equip-route decks;
`cache-unit-neutrality-audit.md` #3-#5). Stage B: moves budgeted play, because hits free units; needs an A/B.
**Risk.** Memory: the clear is also what bounds these tables (`fivecolour-search-waste.md`), and one heavy decision can already
overflow the 16k solve memo (MEASURED note at 71995), so the largest decisions gain least. An input that changes between passes but is not
in the key would be exposed. **Effort** S for the counter split, M with verification.
**Size it first.** Make the census bump-free per pass (item 2) and read `dup_calls`. Then `MTG_SOLVE_MEMO_VERIFY=1` and `MTG_ENUM_MEMO_VERIFY=1` must show 0 mismatches.

## perf_algo-2. The root menu is rebuilt on every pass, and the census that cleared it cannot see that (inefficiency, high)

**Evidence (READ)**
- The list memo refuses the root: `&& !g_bp_root_enum` (132552). The reason given is "the root is already single-consideration (measured 0 dup)" (130970).
- That measurement is `single-consideration.md`'s row "enum.m1.root 889 calls, 889 distinct, 0%". The census key is mixed with
  `g_decision_epoch` (67068), which moves on every pass. **Two passes over the same root therefore count as two distinct states.** The
  0% is guaranteed by the instrument.
- So the same root list is built once per pass of the probe, again per pass of the escalation (149737), and once more by
  `SolveWithLookahead` when no line is committed (AE ~6392 → TS:159371). `SolveWithLookahead` itself builds it once for all its passes.

**Cost.** Unknown, and concentrated. For ordinary menus a root list is a tiny share. It matters where one list is the decision: Shrines'
turn-6 lists built 3.4M plans to keep 118K (`analysis-Shrines.md:115`), and Hydras had single enumerations running for hours
(`uncharged-enumeration-backstop-hole.md`).

**Change.** Build the root list once in `FullSearchLine` / the hybrid and pass it to each root `FSLineWin`: the plans, the lazy layout,
`max_dropped`, the Revelation-pending flag, and the truncation and condemnation deltas. Reuse it only while the enumeration context is the same (fresh-spend axis,
condemnation suppression, the two-pass sequence mode). Do not share it with `SolveWithLookahead`, whose list differs (no fresh-spend variants).
Fix the census in the same change: scope it by the decision, not the pass.

**Play.** Byte-identical if the side outputs are replayed. Decks whose enumeration bills units must replay those units too.
**Risk** medium: the side outputs are the trap; the list memo shows how to replay them. About 80-120 lines. **Effort** M.
**Verify.** Compare the carried list with a fresh one plan by plan (`Plan::operator==`), then smoke digests and units.

## perf_algo-3. `SolveWithLookahead` keeps deepening after an unbeatable win (inefficiency, medium)

**Evidence (READ)**
- `FullSearchLine` stops at the first win inside the searched window (`if (line.win_turn <= state.turn_number + pass_depth - 1) { break; }`, 155571).
- `SolveWithLookahead`'s pass loop (159700-~162240) has no such stop. Its exits are: kill-only, the start gate (only when `gate`), the
  repeat-abort skip, and an aborted pass. I listed every comparison of `pass_best_win` / `committed_win` with the turn number: 160576 and
  162164 only, and both end the *candidate* or wave loop, not the ladder.
- A nested solve has `gate == false` (`enforce_budget` is false in rollouts), so it always runs all of passes 0..depth-1.

**Why a stop is sound.** Each candidate's this-turn win is found directly by applying it and fighting, in every pass, and returns at
once. So when a completed pass's best wins **next turn**, no deeper pass can win earlier.

**Change.** After a completed pass in a nested solve: if the pass was not cut and `pass_best_win <= state.turn_number + 1`, stop. Start with
nested solves only: there the win turn is what the caller reads (the argument already written at 159826-159838). At the root a deeper
pass could still choose a different plan with the same win turn. Do not start with the wider form (win <= turn + sub_depth + 1); it needs its own proof.

**Extra-turn decks:** test against the turn sequence, not only the round. If several turns share a round, "next turn" needs restating.

**Where it applies.** Only nested solves of depth 2 or more: lookahead passes with `sub_depth >= 2`, and the non-clairvoyant instrument,
which runs an unbudgeted depth-2 solve at every ply (`nc-search-intractable-decks-2026-12-27.md`). Ordinary leaf playouts are
depth 1 (one pass) and gain nothing; Cantrips' first-level nested solves ran exactly one pass each (MEASURED, `cantrips-cost-tail-20261226.md`).

**Play.** Same win turn per solve; can move budgeted play through freed units and equal-win ties. Needs an A/B. **Risk** low.
About 10 lines. **Effort** S. **Size it first** with `MTG_NESTED_LA_STATS`: its `warm` field is the cost of all passes but the last.

## perf_algo-4. With no budget, a nested solve's shallow passes decide nothing (inefficiency, medium)

**Evidence (READ).** When `budget` is null or unlimited and the solve is nested:
- there is no start gate, and `nested_bail` is off (it requires a limited budget), so pass k-1 is never a rollback target;
- each completed pass overwrites `best_plan`, `committed_win` and the escalation pool (162230);
- only the last pass's answer survives. The shallow passes contribute warm caches and nothing else.

**Change.** Start such solves at `first_pass = depth - 1`; the variable already exists (159699) and `MTG_PREP_PLY` uses it. Keep pass 0 for kill-only.

**This is the structural exception to "no unbudgeted-only changes":** under a finite budget the shallow pass is the rollback target. The
2026-12-26 note says exactly that when it rejects the change for budgeted play, and I am not reopening it there.

**It competes with item 3.** Item 3 pays the shallow pass and sometimes stops; this one skips it. Measure both on non-clairvoyant
games, where the cost is about K x plans x turns depth-2 solves. Keep one.
**Play.** Win turns should match; ties may differ because the caches are filled in another order. No tier's main rows cover it: use the
unbudgeted backstop rows and `d8 b0` replays. **Risk** low-medium. About 5 lines. **Effort** S.

## perf_algo-5. `FSLineWin` re-enumerates the deferred group waves each pass; its twin keeps them (inefficiency, medium)

**Evidence (READ)**
- `SolveWithLookahead` builds the tranches once and reuses them in every pass (`gw_tranches`, `gw_built`, 162087).
- `FSLineWin` calls `EnumeratePlansWithLand` once per dropped group at every node, every pass (152000).
- The list memo refuses tranche mode (`tranche_rank < 0`, 132554) because of its extra outputs (`call_active`, `bound_exceeded`).
- MEASURED on the Hydras runaway: a horizon rollout "re-enumerates once per GROUP-WAVE tranche (budget 0 walks every tranche)". Tranches cost about 12% of
  wall on Anti-Lifegain and 9% on Five Colour when measured (`antilife-main-phase-split.md:324`, an old figure).

**Change.** After item 1, admit tranche lists to the memo: fold `tranche_rank` into the key and store the two outputs. Never store a list whose bound
was exceeded, since the bound is the remaining budget. A lookup must also re-check that bound, or a hit would score a tranche the budget refuses today.
**Play.** Byte-identical with the bound re-checked. **Risk** medium. About 40 lines. **Effort** M.
**Size it first** with the group-wave probe's `tranches` / `enumerated` counts per pass.

## perf_algo-6. Keep generation still carries bottom-trial caches into the labelled game (bug, medium)

**Evidence (READ)**
- `bottoming-rollout-cache-carry.md` (status "OPEN, not applied") asks for a cache clear after bottoming in **two** places.
- Real play has it: `MTG_BOTTOM_POST_CLEAR`, default ON, in `HandleMulligan` (AE:1680-1685).
- The generator's oracle does not. `RolloutKeepWinTurn` clears before bottoming, calls `BottomCards`, then goes straight to
  `RolloutWinTurn` (AE:2773-2787).

So when a labelled hand mulligans and bottoms by trial games, the label's game starts with warm caches and the real game with empty ones.
With a finite budget that can change depth, and so the label.

**Change.** Make the same clear after `BottomCards` there, under the same switch; update the document's status.
**Play.** None in games. Moves labels for hands with a mulligan. I did not trace which generator stages reach this call with
`mulligan_count > 0`, so check that first. **Do not land it during a generation**: it changes what a resumed journal would mean.
**Risk** low otherwise. About 5 lines. **Effort** S.

## perf_algo-7. The round-win stop is proved for every deck but only two providers use it (inefficiency, low-medium)

**Evidence (READ).** The comment at TS:159826 is headed "WHY IT IS EXACT FOR EVERY DECK (for the planned shared commit)". The hook defaults to
`false` (`DecisionProvider.h:1858`); the two overrides are Blood Sun and Shrines (`DecisionProviders.h:5042, 5416`).
**Limit.** An ordinary this-turn win already returns immediately, so this adds something only where a rollout can win in the *same round*:
extra-turn decks. For the rest it is mostly one virtual hook less to maintain.
**Change.** Make it the engine rule, delete the hook and both overrides; keep `MTG_BLOODSUN_ROUND_WIN_STOP` only if its verdict is still open.
The horizon-class fold (159847) is gated on the same boolean, but also on `MainInertThisRound`, which defaults to false, so it stays opt-in.
**Play.** Same win turn; equal-win ties may move. Test on the extra-turn decks. **Risk** low. About 20 lines. **Effort** S.

## perf_algo-8. A completed deeper pass can replace a better result, and nothing counts it (tests-tooling, medium)

**Evidence (READ)**
- On an abort, both ladders keep whichever pass wins earlier. On completion neither compares: `line = attempt;` (155427) and
  `best_plan = pass_best; committed_win = pass_best_win;` (162230).
- In principle a deeper pass includes the shallower line, so a later win turn points to a defect or a mismatch between playouts.
- Two such games are recorded as open: Treasure Hunt s2002 gi276 (`no-greedy-in-search-window.md`: "the non-monotonicity is the bug to
  fix") and d3 s5005 gi211, which wins T5 at small budgets and never at `d8 b0` (`no-greedy-worse-cases.md`).

**Do not just keep the better number.** That was tried on the sampled gate (`_pqk`) and rejected: a line scored T4 really won T8
(`sampled-gate-ladder.md:871`). A rollout's win turn is an estimate until the executor realises it.

**Change.** Count it. Per completed pass at a real root with a rollout leaf, record "win turn later than the previous pass" and print the seed, turn, depth
and both plans under a trace flag. Each hit is a cheap repro of a search or lockstep defect, and d8 b0 recovery checks rely on the
property holding. **Play** none. **Risk** none. About 25 lines. **Effort** S.

## perf_algo-9. Two documents and three comments now misstate these mechanisms (docs, low)

- `bottoming-rollout-cache-carry.md`: "OPEN ... not applied"; half of it is applied (item 6).
- `single-consideration.md`: "The root is already single-consideration"; an artefact of the census (item 2). TS:130970 repeats it.
- TS:5072-5079 and 71934: "one decision"; in fact one pass (item 1).
- TS:155408: "the interior memo is warm"; true only for the line cache.

**Play** none. **Effort** S. Fix them with items 1, 2 and 6.

---

## Suggested order
1. Item 2's census correction and item 8's counter: no play change, and they size the rest.
2. Item 1 stage A, then item 2, then item 5.
3. Items 3 and 4 together on non-clairvoyant games; keep one. Then items 6 and 7.

## Already tried or ruled out: do not re-propose
| Idea | Verdict | Source |
|---|---|---|
| Predict and skip passes that will be rolled back | Lossy; a projected abort made play worse | first review; `rolled-back-pass-waste-deferred.md` |
| Skip a pass already aborted earlier this turn | Built, default ON in this snapshot (`MTG_REPEAT_ABORT_SKIP`) | `cantrips-cost-tail-20261226.md` (still says OFF) |
| Skip or force escalations by prediction | Nothing adopted; today's skip is at the lossless edge | `search-shape-open-items.md` 3d |
| Jump straight to a predicted depth | Work-neutral and worse on Hinata | `escalation-interior-reuse.md` |
| Cross-decision cache of expansions | About 1% on rollout decks; the value cache is built and ON | `cross-decision-tree-reuse.md` |
| Evict stale solve-memo entries more finely | No effect; capacity binds | TS:71995 |
| Clip bottom trials' horizon, or refute them early | Deleted by the USER | `bottom-trial-horizon-crossdeck.md` |
| Cheaper or greedy leaves | Lossy, and against the no-greedy rule | `bruna-mullgen-cost-tree.md` |
| Lower the 25x ceiling or the priced ceiling | A re-price; the USER's decision | `triple-tail-cost-20261220-claude.md` |

## Uncharged work: no new item
The known holes are documented and polled (`MTG_ENUM_WALK_POLL`, the priced ceiling, the pass ceiling now armed in `SolveWithLookahead`).
What remains is pricing: counters for payment work (first review, performance 4) and the uncharged fans (`TurnSolver_cpp_9-6`). The
non-clairvoyant route ignoring the budget is already written up in its own document; items 3 and 4 reduce its cost but do not bound it.

## Healthy
- **Bottom trials.** `BottomCards` (AE:2790-3540) already has legal subsets only, name dedupe, preference order with a strict stop, turn cut,
  refine cuts and a shared table. I found no further sound cut that the USER has not already ruled on.
- **The retired cleanup-discard trials** (AE:9086) look dead but are not: `scripts/analyze_deck.py:1182` runs them to collect evidence.
- **Candidate loop.** Within one pass, repeated applies are folded before the apply where a proof exists, and by state key after it.
- **Tie prune.** Once a nested pass holds a win, later candidates are searched only for a strictly earlier one.

## Coverage
- **Read closely:** `BottomCards` and the rollout entry points; `SearchBudget.h`; the `FullSearchLine` pass loop (155085-155470); the
  `SolveWithLookahead` prologue, pass loop, waves and escalation; the epoch and every use of it; the list, solve and rollout memo hosts.
- **Skimmed:** `FSLineWin`'s node entry and group-wave phase; the hybrid's escalation; the sampled-gate and sparse ladders; about 20 design documents.
- **Not reached:** the body of `FSLineTail`; `BoundaryChooseByRollout` and the boundary fan's replay of each prefix (already proposed in
  `triple-tail-cost`, item 1); the breakpoint list cache's internals; the equip, coin and Alchemist routes. Lines marked "~" are approximate.
