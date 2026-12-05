# Keep Mana search-cost agent -- HANDOFF 2 (2026-12-05, ~08:00 UTC)

Brief: `logs/keepmana/searchcost-brief.md` (keepmana worktree). Previous handoff: `logs/keepmana/searchcost-handoff.md`.
Full write-up of everything measured: `docs/design/keepmana-search-cost.md` on branch `keepmana-search` (commit 6092293f1).

## Setup (unchanged)
- Worktree `/workspaces/MagicDeckTester2/.claude/worktrees/keepmana-search`, LOCAL branch `keepmana-search`. NEVER push.
  Build dir -> volume (`build/wt/keepmana-search`). Scratch `/workspaces/MagicDeckTester2/build/scratch/kmsearch/`.
- **CORES 1,2,3 ONLY**: `taskset -c 1,2,3`, `--threads 3`, `MTG_BUILD_JOBS=3`. The sibling agent (branch `keepmana-m2`) holds
  cores 0,4,5 and OWNS `KeepManaProvider` and the Omnath bank in `ManaPayment.cpp` -- coordinate with the parent before
  touching KeepManaProvider (the task below puts the prune in a provider; see the note there).

## Commits on keepmana-search
- `d68a60d8d` step 0: deleted MTG_BOTTOM_TRIAL_HORIZON / _REFUTE / MTG_CURVE_EARLY_PLAY / MTG_BATCH_MULL_STATS (byte-identical).
- `fe5bfeede` inert census counter `dedup_ctt clones=/dup=` in `[rollout-stats]` (MTG_DEDUP_CENSUS only).
- `6092293f1` write-up `docs/design/keepmana-search-cost.md`.
- The scratch probe `MTG_PROBE_CTT_OPP_ONLY` is REVERTED from the tree (patch kept: `logs/keepmana/searchcost-probe-ctt.patch`
  in keepmana-search, and `build/scratch/kmsearch/probe-ctt.patch`; probe binary `build/scratch/kmsearch/mtg_probe`).
- Working tree clean except this agent's nothing; `test/ref_bench.json` modification belongs to the primary tree, not here.

## Validation of the tree at 6092293f1
- mtg-test built at this tree: **4583 / 4583 PASS** (`scripts/unit_par.sh`, 3 cores).
- `test/scenarios.sh`: **698 passed, 0 failed**.
- Smoke (`MTG_PGO=0 THREADS=3`, `bash test/regression.sh --smoke`): see SMOKE RESULT at the bottom (log
  `build/scratch/kmsearch/smoke.log`, marker `build/scratch/kmsearch/SMOKE_DONE`). Known pre-existing movers vs GT: the 4
  Gods rows + Cyclone d5 s1001.

## NEXT AGENT'S FIRST TASK: the USER ruling on Ulamog's cast-trigger targets

USER ruling, VERBATIM (relayed by the coordinator 2026-12-05):
> "1. Yes, that makes sense to me. There is nothing on our end that we want to remove. Also, I don't believe we really
> care what it hits on the opponent's side so we should just choose 2 permanents and call it a day."

Coordinator's statement of what it means (verbatim from the coordinator's message):
- When the opponent has 2 or more permanents, the Ulamog, the Ceaseless Hunger cast trigger is ONE option: two opponent
  permanents in a fixed deterministic order. No fan, no own-side option.
- Same for Ulamog, the Infinite Gyre's single destroy target: one fixed opponent permanent.
- Build it as a provider prune (CastTriggerTargetOrder becomes a restriction, not just an order), generic in its
  predicate. Unit cases.
- In the forced case (opponent has fewer than 2, so CR 603.3d forces our own permanents), keep the current searched
  choice for now; the coordinator is asking the USER about a fixed own-side pick.

Where the code is (all read during this session):
- `src/core/SpellEffects.h` ~23182-23270: `CastTriggerTargetFoldKey`, `CastTriggerTargetClasses` (already has the
  `CastTriggerTargetsOpponentOnly` provider hook, applied only when >= 2 opposing legal targets; `untap_pump` arm is the
  Raggadragga case -- leave it alone), `CastTriggerOptionCount`, `CastTriggerTargetOption`, `ChooseCastTriggerTargets`.
  Human play (`HumanPlayActive()` / `g_play_loyalty_chooser`) must keep the full legal set.
- `src/ai/DecisionProvider.h` ~1317-1336: `CastTriggerTargetOrder` (contract says ORDER ONLY -- that comment must be
  amended for the new restriction licence) and `CastTriggerTargetsOpponentOnly`.
- `src/ai/TurnSolver.cpp` ~107690-107720 (`AppendSubdecisionAxes`): the CTT axis width; the Blood Sun branch narrows the
  width to the opponent-only option count when `ResolveProvider(state).Name()=="BloodSun"` (MTG_BLOODSUN_CTT_OPP_WIDTH).
  A one-option restriction must make the width 1 (no `cast_trigger_target_choice` clones at all) or the fan survives
  as clamped duplicate ranks. Precedent: BloodSunProvider::CastTriggerTargetsOpponentOnly + MTG_BLOODSUN_LAZY_CTT.
- KeepManaProvider is the sibling's file: the prune predicate should be generic (in DecisionProvider base or a shared
  helper the provider opts into), and the KeepManaProvider opt-in line coordinated through the parent.
- Validate as a play change: mtg-test, scenarios, smoke; held-out A/B on the decks that move (Keep Mana; any suite deck
  with Ulamog: Storage Lands / Unpredictable Cyclone hold Eldrazi -- check which providers opt in) + every slower game at
  `--depth 8 --budget-ms 0`.

### The probe that priced it (same binary, flag off vs on; `docs/design/keepmana-search-cost.md` section 2)
| shape | arm | digest | avg | units | real-game units | CTT clones scored |
|---|---|---|---|---|---|---|
| 2HG d5 b20 35 g (census/hga.json) | off | 7be12ab1c4e5dee9 | 6.0000 | 14,784,297 | 1,866,519 | 4,970,506 |
| | opp-only | 2924fa719150b05c | 5.9714 | 10,190,537 (-31.1%) | 920,356 (-50.7%) | 947,729 |
| std d5 b20 60 g (census/d5b.json) | off | a75603f38251c4db | 5.9833 | 12,970,154 | 2,504,108 | -- |
| | opp-only | b1a56cd2a1cca823 | 5.9833 | 12,067,074 (-7.0%) | 2,433,766 (-2.8%) | 133,581 |
Wall hga side by side: 782 s -> 541 s. The probe still fanned over opponent classes; the USER's single fixed pick removes
the rest of the fan (expect a further cut).

### Finding: how often the goldfish opponent holds permanents at Ulamog cast time
Game traces of d5b (60 std games) + hgb (35 2HG games), `build/scratch/kmsearch/over/tr_d5b`, `tr_hgb`
(tool `build/scratch/kmsearch/tools/ulacast.py`): 11 real-game Ulamog casts. The opponent plays a land every turn (and in
some games has scheduled spawn creatures). Opponent permanents before the cast: median 4.5 (std) / 11 (2HG), max 7 / 13;
**9 of 11 casts had >= 2**. The 2 exceptions had 0 because an Emrakul attack (annihilator 6) had just cleared the
opponent's board -- the forced own-side case (it exiled two Breeding Pools; two Forests). In all 9 unforced casts the
committed play already exiled two OPPONENT permanents (always lands, even with spawns present).
Card check: no Keep Mana permanent gains from being exiled (no LTB/dies payoff, upkeep cost or drawback in any of the 18
cards' params/oracle).

## Overrun diagnosis (DONE; no fix built -- an open USER/ladder question)
No loop runs past `Exhausted()`/`Overrun()`. Each real-game overrun is ONE ladder pass the start gate admitted after
warm-up passes answered almost free by the game-persistent caches (game line cache / rollout game cache: the previous
decision of the same game, or the bottom trial that already played the position). The gate's estimate
`c_prev * (c_prev / c_prev2)` then predicts ~0, the pass is admitted, and it costs 4-13x budget (98% horizon rollouts),
bounded only by the 25x proportional overrun ceiling. E.g. 940140 T1 `H1:2 H2:2 H3:2 H4:173 H5:231,733` (limit 18,000).
Real game: std d5b 10 decisions > 3x budget = 1.33M of 2.50M units (53%); 2HG hgb 3 = 0.31M of 1.07M (29%); all 13
had cache-cheap prior passes, and in all 13 the over-budget pass returned the same win turn as the pass below. Occurs in
games with no mulligan too (940111, 940136), so it is not a bottom-trial artifact.
Prior art says pricing cache hits loses quality: `docs/design/sparse-heuristic-ladder.md` (branch `wip/p18j-int`), D16
`_pabb` REJECTED (41 games later), `_pabc`/`_pck`, "exact depth parity is not reachable by pricing". A gate change moves
every deck's committed depth; belongs with that research. Surface to the USER; do not build without a ruling.

## Remaining steps after the Ulamog task, in order
1. Gate re-measure (`build/scratch/kmprov/gate4/gate4.json`, km_* + hinata rows only, strip the jobs whose flags are now
   unknown names; cwd = a worktree root; cores 1-3) -- after the Ulamog prune lands, since nothing before it moved play.
2. Per-node profile if nothing sound remains: the Release binary is not stripped (`nm` works), so
   `perf record -o /tmp/...` on `build/wt/keepmana-search/Release/mtg` with a one-job manifest is possible without a
   profile build; prior flat profile: CollectActions 4.1%, BuildSimKeyBase 2.5%, ApplyPlanDirect 2.3%.
3. DEFERRED (documented in the write-up, section 4): multi-action interchangeable-source fold for Myriad Landscape
   (FinalizeFoldTags CONDITION 2; prize <= 1.0-1.9% of candidates); redundant legendary casts (Kruphix/Omnath, deck-
   specific, USER); legend_keep keep-old dominance (x2, soundness unclear).
4. Update the write-up with the Ulamog prune's measurement. Short report.

## USER rulings (verbatim)
- *"We should optimize for performance to get down the cost of Keep Mana rather than just accepting it."*
- *"We should not be changing the mulligans in order to get it below the gate."*
- *"That also sounds like the same kind of deal. It is a change meant to cheat the gate rather than optimize play."*
  (said of the bottom-trial horizon v2 / refute levers, which only cheapen the pre-keep-table bottom trials)
- *"We don't need to optimize mulligans. That is what the mulligan profile does."*
- *"Or rather than optimize to reduce its cost by making it weaker."*
- *"So, to be clear reducing its cost by reducing the cost of search is a great thing, because it helps everywhere.
  What I don't want to do are changes that only impact the performance before the mulligan profile. That is what I
  consider cheating the gate."*
- *"Essentially those changes do not help mulligan profile generation or the search after, so they are completely
  useless."* / *"All they do is make it look like the deck is faster than it actually is."* (of the v2 horizon /
  refute levers and the keep-rule arm)
- On Ulamog's targets (2026-12-05): *"1. Yes, that makes sense to me. There is nothing on our end that we want to
  remove. Also, I don't believe we really care what it hits on the opponent's side so we should just choose 2
  permanents and call it a day."*

## Running jobs
None. (Smoke finished; nothing of this agent's is running.)

## SMOKE RESULT (6092293f1 tree, MTG_PGO=0, 3 threads, makespan 116 min)
266 passed, 5 failed, 0 new -- the 5 are EXACTLY the known pre-existing movers vs GT: gods_smoke_d0/d3/d5_s1001,
gods2hg_smoke_d5_s1001 (searched: same score, play differs at gi18; d0 8.7810 -> 8.7790) and cyclone_smoke_d5_s1001
(4.6600 -> 4.6500). Nothing else moved. Not accepted (not this branch's GT to accept).
