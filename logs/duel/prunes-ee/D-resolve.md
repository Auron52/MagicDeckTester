# D-resolve: re-solving after EE's mid-turn draws (analysis, read-only)

Source read: `.claude/worktrees/prunes-ee` @ 240fc0995b. Data: set10 traces and `build/scratch/duel/set10/batch.err`
(engine int13h, K=8, play budget 100 virtual ms = 90,000 units per decision, d5). No code, builds or engine runs.

USER (2026-12-31, verbatim): *"It's kind of messy we end up re-solving so much. We might want to only consider cases that
diverge because of the draw somehow. I'm not sure if that is worth it, but it feels like we are redoing a lot of the same
work."*

## TL;DR

* **What happens.** After a pass of the real turn draws an unknown card, the phase is searched again with a full
  NC-K vote: 8 own-world searches, each with a fresh 90k-unit budget, plus the scoring cells and completeness rounds.
  Before that vote, the executor often runs one extra **single-world** re-solve at the breakpoint and plays its
  continuation. The worlds are drawn fresh after the draw. All of EE's Presence draws in one plan are already batched
  into ONE breakpoint (MTG_EXEC_PUT_DEFERRED). Inside each world's lookahead, "only the continuations that use the new
  card" already exists: MTG_BP_NEW_ONLY, default ON.
* **How much is redo.** Set10 has 12 EE turns with mid-turn draws. In decision-budget units, the post-draw searches are
  **45-48 % of those turns' search units** (8.9-13.8 M of 20-29 M). But **90.6 % of those turns' CPU is forecast
  counterfactual games** (dev_ms 40.4 M of 44.6 M CPU-ms), and those games already persist across the re-solves:
  they sit in a set-keyed cache that lives for the whole half-turn. So the search-side redo is about **4 % of EE
  draw-turn CPU**. Almost none of it is *identical* work, because every post-draw world is a new sample and every
  line reads the library.
* **Sound reuse: not worth building.** (a) Carrying TT / plan caches across the breakpoint, keyed on the hidden
  content, is identity-preserving but gets about 0 hits: the post-draw views are re-sampled, and every d>=2 line and
  every rollout draws from the library. Changing to "consistent worlds" (delete the drawn card from each world's
  order) is itself a play change, and it hits only in the worlds whose sampled draw was the real card: about 6 % for
  EE's list with one draw, about 0.4 % with two. (b) "Search only the new-card lines and keep the old lines' scores"
  is a **projection**, and lossy. Its loss is the non-clairvoyant kind, which the USER classes as a defect. (c)
  Casting Presence first does **not** reduce the number of breakpoints, because the draws are already deferred to one
  breakpoint per plan section. It only increases the number of cards drawn in that section (good for play).
* **One small, optional change that *is* worth it, but as a play change and not a reuse:** in blind duel mode, drop
  the executor's single-world breakpoint re-solve. Request the phase re-entry instead, which runs the K-vote anyway.
  This removes one budget-capped search per affected pass (about 1.5-2 % of draw-turn search units, under 1 % of CPU),
  and removes a **1-sample decision from the real game**: today the post-draw continuation is played off ONE sampled
  world before the K-vote ever sees it. About 40 src lines in 4 files plus a unit test. Spec in section 4.

---

## 1. Mechanics: what a mid-turn draw does in a duel (EE's own turn)

### 1.1 Real game (executor + phase loop)

1. **The phase loop re-enters after an unknown draw.** `GameEngine::MainPhase`
   (`src/core/GameEngine.cpp:1817` `nc_redraw = (NcSearchOn() || BlindSearchSalt() >= 0) && NcRedrawOn()`;
   `Library::UnknownDrawScope` counts real draws not known at the last decision, with MTG_NC_REDRAW_SEEN on). After
   each `m_ai.TakeTurn` pass (`:1833`), `may_draw_spells = nc_unknown_draws > 0` (`:1842`, `:1878`). The
   window-response and unpaid-cast "drop" re-solves also force a re-entry (`:1848-1852`). The re-entry loop is at
   `:1865-1881`, bounded by library size + 1. **Every re-entry is a fresh `TakeTurn`, which means a fresh NC-K vote.**
2. **The NC-K vote** (`src/ai/AIEngine.cpp:5551-5760`; `src/ai/NcK.h`). World 0 is `blindsearch::View(state, ..., 0x46531)`
   and worlds 1..7 are `BlindInPlace(kv, Mix(Key(state, tag0, true), 0x4B53414D50 + k))` (`:5597-5612`). Each world gets
   `FullSearchLineHybrid` with a fresh `DecisionBudget()` (`:5580-5593`). The candidates are then scored on every world
   with the root restricted to each one (`eval`, `:5728-5760`, again a fresh `DecisionBudget()` per cell). Completeness
   rounds run within a pool of K budgets.
   * The sample key mixes the hand card numbers, library size, battlefield size and `search_count`
     (`AIEngine.cpp:2054-2068`). **After a draw, every world's own-library order is a NEW random permutation.** It is
     not "the old world minus the drawn card".
   * The opponent side of world k is consistent across the half-turn. Its hand is forecast k's dealt hand
     (`duel/DuelZoneWire.cpp:217-234`, `AlignOpponentHandToForecast`), and the K forecasts are made once per half-turn
     (`duel/DuelRunner.cpp:7498-7516`, `ScratchForecast(... &fck, nk)`).
   * `nck::InstallSample(k)` calls `TurnSolver::ClearPerGameCaches()` on every world switch
     (`duel/DuelRunner.cpp:4689-4699`; the definition is at `TurnSolver.cpp:126548`). So no plan memo, bp-enum cache or
     solve memo survives a world switch, inside one vote or across votes. Scoring cells pass `tt = nullptr`. Only world
     0's own search sees the leaf cache / `m_shared_tt` (`AIEngine.cpp:5496-5498`).
3. **Inside one pass: the breakpoint.** Enchantress's Presence is `draw_on_cast_types ["Enchantment"]` (cards.json), a
   site-10 "put-in-hand" watcher. In the executor's cast loops, `put_armed && ExecPutDeferredEnabled()` (DEFAULT ON,
   `EngineFlags.h:2438-2442`) DEFERS it: `arm_acq_deferred` (`AIEngine.cpp:11207-11211`, and twin at `:11420-11424`).
   The plan casts ALL its spells, so every Presence draw of the plan lands, and then the **end-of-main catch-all** runs
   ONE `resolve_draw_breakpoint(0)` (`AIEngine.cpp:12114-12130`).
   * It runs only when the plan is not "committed". In blind mode a plan carrying recorded breakpoint continuations is
     de-committed on purpose (`CommittedPlanReplaysRecords`, `AIEngine.cpp:12898-12905`, used at `:6582`; MTG_NC_BP_RESOLVE
     default ON). Typical EE plans carry them: the root lists show `[bp child]`.
   * In blind mode, `resolve_draw_breakpoint` does no index replay (`!blindsearch::NoReplay()` guards `:8581`, `:8673`).
     It runs **one** `TurnSolver::SolveWithLookahead` on **one** blind view (tag `0x4250 + bp_depth`) with a fresh
     `DecisionBudget()` and `m_shared_tt`, census-tagged `kSiteBpResolve` (`AIEngine.cpp:8733-8752`). Its continuation
     is then **executed**.
   * A draw inside that continuation re-enters `resolve_draw_breakpoint(bp_depth + 1)` (`:9027`). The site-9 blind
     twin is at `:9116-9124`. Caps: depth 40, 4096 calls (`:8395`, `:8405`).
   * After the pass, GameEngine sees the unknown draws and re-enters, so a full K-vote runs on top. **So a drawing pass
     costs (sometimes) one single-world re-solve + one K-vote.** The single-world re-solve is a K = 1 decision in the
     real game.
4. **Forecast counterfactuals are already shared across all of this.** The K forecasts are made once per half-turn.
   Each one's removal / land / hand / **addition** counterfactual games go into
   `ForecastRemovalAlt::cache`, keyed by the sorted `(num, dest, pos)` of the set, "never erased"
   (`duel/DuelChannel.h:1191-1229`; the addition counterfactual is described at `:1364-1378`). A post-draw search that
   reaches an addition set a pre-draw search already read gets the cached game. Only sets that are new because of the
   new card (for example `{..., Exploration@k}`) play new games, and those are not redo.

### 1.2 Inside the search's own lookahead (one world)

There is no re-sampling inside a world. The world's library is a concrete sampled order, so the draw is deterministic
within that world: determinization, clairvoyant per world.
* `ApplyPlanDirect` arms site 10 as a **deferred** re-solve: once per plan section, from the first arming cast
  (`TurnSolver.cpp:91430-91462`, `deferred_put_armed`; the hand snapshot is pinned at the first arming).
* The continuation is branched through the breakpoint machinery (`EnumerateBreakpointPlans`, bp variants: the
  `[bp child]` entries in the trace's root lists), searched at depth > 0 (no greedy).
* **MTG_BP_NEW_ONLY (DEFAULT ON since 2026-09-22, `TurnSolver.cpp:7099-7186`) already does the USER's "only cases that
  diverge because of the draw", inside each world.** A continuation that only casts OLD cards is the sibling root plan
  P ∪ {X}'s line, so it is dropped. "New" means: cast or played a card that arrived, or activated an ability that was
  not available before. That is sound there because the sibling was enumerated at the root of the SAME world's search,
  on the SAME library.
* Under the K-vote, a plan's breakpoint continuation is not part of the root key (`NcK.h:173-178`), and in the real
  game it is re-solved rather than replayed (§1.1.3).

## 2. Numbers: the 12 set10 EE turns with mid-turn draws

Method: the per-step `why` blocks of `*_duel.json` (each `[fd] NC-K ...` search and each single `[search] ... main1`
breakpoint re-solve, in order), matched to `[nc-k] ... extra_units=` (the scoring cells' units) and `[duel-turn]
cpu_ms/dev_ms` in batch.err. The own-world searches' units are not logged, so they are bracketed. Low bound: each search
that stopped before 5 passes counts as budget-exhausted, 90k units. High bound: every own search counts as 90k.
`exh` = budget-exhausted own searches out of 8. "pre" = the first vote of the turn; "post" = everything after the first
mid-turn draw.

| job | round | sequence of decisions (seq) | turn cpu_ms | dev_ms |
|---|---|---|---|---|
| R14__EE__Cyclone__02 | 3 | vote@40 exh 6/8, cells 1.16M, 9 cands -> [4 trivial singles] -> vote@44 exh 5/8, cells 0.81M (played the drawn Plains) | 10,395,879 | 9,961,928 |
| R14__EE__Cyclone__02 | 4 | vote@66 exh 4/8, cells 0.34M -> vote@68 exh 6/8, cands 1 (pass) | 9,625,185 | 9,480,768 |
| R14__EE__Cyclone__02 | 5 | vote@79 exh 8/8, cands 1 -> vote@84 exh 8/8, cands 1 (attack) | 494,588 | 493,870 |
| R14__EE__MBurn__01 | 3 | vote@32 exh 5/8, cells 1.06M -> single@36 -> vote@37 exh 5/8, cands 1 (Wave activation) | 2,591,858 | 2,345,160 |
| R14__EE__Merfolk__02 | 3 | vote@40 exh 8/8, cells 2.62M -> vote@45 exh 7/8, cells 0.37M (pass) | 1,326,650 | 227,855 |
| R14__Merfolk__EE__02 | 4 | vote@42 exh 8/8, cells 0.79M -> single@49 (24 opts, chose Exploration; its cast was dropped, `[exec-drop] ... resolve=1`) -> vote@50 exh 8/8, cands 1 (Exploration) -> single@52 (12 opts) -> vote@53 exh 8/8, cells 0.86M, 1 completeness round (Wave activation) | 15,757,752 | 13,898,472 |
| R14__Stompy__EE__01 | 6 | vote@84 exh 7/8, cands 1 -> single@88 (54 opts, played the drawn Forest) -> vote@89 exh 4/8, cells 1.35M, 10 cands (chose the idle pass over the OLD Wave activations) | 730,609 | 627,891 |
| S10__Merfolk__EE__01 | 4 | vote@62 (agree; Presence + Grove) -> 2 trivial singles -> vote@65 (pass, 1 option) | 30,210 | 19,983 |
| S10__Stompy__EE__00 | 3 | vote@30 cells 0.31M -> vote@32 (played the drawn Temple Garden) | 2,861,209 | 2,778,961 |
| S10__Stompy__EE__00 | 4 | vote@49 -> vote@51 cells 0.13M (played the drawn Temple Garden) | 75,492 | 9,371 |
| S10__Stompy__EE__00 | 5 | vote@63 -> vote@67 (attack) | 320,309 | 223,904 |
| S10__Stompy__EE__00 | 6 | vote@83 -> vote@86 (pass) | 349,456 | 310,016 |

Aggregates over the 12 turns:
* Search units: pre 11.1-14.9 M, post 8.9-13.8 M, so the **post-draw share is 45-48 %**. Root-option evaluations
  understate it (18.5 % post) because a re-entry vote's 8 own searches usually spend their full 90k budget even when
  the menu is tiny. R14 Cyclone r5's re-entry spent about 720k units on 8 budget-exhausted searches, all agreeing on one
  candidate.
* CPU: 44.6 M CPU-ms total, of which dev_ms (forecast counterfactual games) is 40.4 M, **90.6 %**. The search share is
  about 4.2 M CPU-ms (9.4 %). Search redo is about 46 % x 9.4 % ≈ **4 % of these turns' CPU**, and that is an upper
  bound on what any search reuse could save. The dev part is not redo by construction (§1.1.4).
* **What the post-draw decisions were about.** Most used the new card: the drawn land played as the drop (Plains, Temple
  Garden, Forest), the drawn Exploration cast. Two exceptions were budget-heavy votes over OLD options:
  * R14 Stompy r6 vote@89 (1.35M cells): idle pass vs. activating a Parallax Wave that was already in play.
  * R14 Merfolk r4 vote@53 (0.86M cells): a Wave activation; the Wave was cast in the plan, so the activation is "new"
    by BP_NEW_ONLY's definition but was a sibling at the root.

  These are where a new-card-only rule would have saved the most, and they are also where the drawn card plausibly
  matters to the old decision. In r6, Force of Vigor was drawn: hold it, or remove now?
* **What the single-world breakpoint re-solve cost.** Non-trivial ones occurred at @36, @49, @52 and @88, about 4 x 90k
  ≈ 0.36 M units (about 1.5 % of the draw turns' search units). In R14 Merfolk r4 its chosen continuation could not be
  paid, so the K-vote re-decided the same cast: pure waste.

## 3. Design analysis: which reuse is sound

**Requirement:** at an unlimited budget, the chosen action and scores are byte-identical to today; the idle pass stays
at every root; no greedy pick.

### (a) Carry TT / plan cache across the breakpoint, keyed on the hidden content a line read

* **Soundness.** It is identity-preserving only if the keys carry the world's full identity: own-library order beyond
  the known positions, the opponent's sampled hand, and the forecast object. Today's per-game memos do NOT carry that,
  which is exactly why `InstallNcKSample` wipes them on every world switch. Done properly, (a) is sound.
* **Hits: about 0.** After the draw every world view is re-keyed (`Key` mixes the hand and library size), so no
  post-draw node equals a pre-draw node except with negligible probability. And there is no "line that never reads the
  library delta" in this search. Every d>=2 line crosses the next draw step. The hybrid's rollouts and value leaf
  beyond the horizon play future turns from the library. A d1 line's score is a rollout over future draws.
* **"Consistent worlds" variant.** Post-draw world k = pre-draw world k's order with the drawn card Y deleted (a
  uniformly random permutation minus one occurrence of Y is still uniform, so it is a valid sampler). This is a
  **play change**: different samples, the same distribution. A pre-draw node equals the post-draw root only in worlds
  whose sampled draw X_k == Y, and for two draws, only when both match. For EE's 60-card list the chance one draw
  matches is Σp² = 232/3600 ≈ 6.4 %; for two draws, ≈ 0.4 %. Expected saving is under 6 % of a re-entry's search, which
  is under 0.3 % of EE turn CPU. It costs 8 per-world TTs kept alive through execution, plus a sampler change that
  needs its own A/B. **Not worth it.**

### (b) After the draw, search only the lines that use the new card; reuse the stored scores of the old lines

This is a **projection (lossy)**, not an identity:
1. **The old scores were measured on different samples.** Each pre-draw world drew its own X_k at that breakpoint, and
   the post-draw worlds are fresh permutations. An old line's stored value is E_k over the pre-draw worlds of
   "P, draw X_k, best continuation", which includes X_k's contribution. It is not the value of that old line in the
   post-draw world.
2. **The hand changed, so old lines score differently.** Even a line that never casts Y has Y in hand from the
   lookahead's next turn on. Its rollout, leaf and opponent forecasts see a different hand (and a library without Y).
3. **Value of information.** The pre-draw vote rejected the sibling P ∪ {X} on average over worlds that did NOT
   condition on Y. A player who sees Y may now prefer P ∪ {X}, or prefer to hold X: drew Force of Vigor, so keep a
   green card; drew Opalescence, so the Wave plan changes. The real-game decision on OLD cards legitimately depends on
   Y. Dropping old-only post-draw lines (or freezing their scores) loses lines a non-clairvoyant player would play.
   The USER: *"A lossy prune that loses a line a non-clairvoyant player would play and win with is a DEFECT"*.
4. **Why the in-search rule is still fine.** MTG_BP_NEW_ONLY's sibling argument holds only inside one world (the same
   library, the sibling enumerated at that search's own root). It does not carry across the real draw.

If the USER still wants it as a speed lever, it can only be a default-OFF, USER-ruled lossy prune with an A/B plus a
DPE / d8 b0 check, and the idle pass must stay. The two heavy old-option votes above are exactly the games it would
change.

### (c) Ordering: Presence first (USER: "yes we should play the presence first if we can")

It does not reduce breakpoints. Site-10 draws are deferred to ONE breakpoint per plan section, both in the executor
(MTG_EXEC_PUT_DEFERRED, `AIEngine.cpp:11207-11211`) and in the search (`TurnSolver.cpp:91430-91462`, first arming only).
So the count is one breakpoint per drawing section (pass or continuation), however many enchantments follow Presence.
Casting Presence first means more draws inside that one section: more cards, which is the play reason to do it, at
about the same number of re-solves. It is a cast-order (USER-owned) question, not a cost lever.

## 4. Verdict and the one change worth making

**No sound cross-breakpoint reuse is worth building.**
* The identity-preserving form (a) has essentially no hits under per-decision re-sampling.
* Making it hit needs a sampler change (a play change) and buys under 0.3 % of EE turn CPU.
* (b) is lossy, and its loss is non-clairvoyant.
* The real cost of EE draw turns is the forecast counterfactual games: 90.6 % of CPU, already cached across re-solves.
  The levers there are the ADD_CF ones (blind fold, AFFORD, charge; see E-addcf.md).
* The next cost is each vote's own stage, re-entries included: 8 budget-capped searches even when all 8 worlds agree.
  The USER already approved the super-majority shortcut and adaptive K (items 13/14), which cut that for first votes and
  re-entries alike.

**Worth doing (small; a PLAY change, not a reuse): replace the blind-mode single-world breakpoint re-solve with a phase
re-entry request.**

* **Why.** In a real duel turn the post-draw continuation is decided by `SolveWithLookahead` on ONE sampled world and
  executed. Only then does GameEngine re-enter and run the K-vote on what is left. That is a K = 1 decision in the
  real game, against the USER's NC-K ruling (*"we sample all unknown cards at once a certain number of times in order
  to make our decisions"*), and the re-entry K-vote does the same job anyway. It saves one budget-capped search per
  affected pass: about 0.36 M units in the 12 turns, ≈ 1.5-2 % of their search units, under 1 % of CPU. In the
  known-draw case (no re-entry today) it replaces 1 search with a K-vote, which is the correct NC decision.
* **Shape.** Mirror the existing window re-solve (`m_window_resolve`, `window_broke()`):
  1. `src/ai/AIEngine.h`: add `bool m_bp_vote_resolve = false;` and
     `bool BpVoteReSolveRequested() const { return m_bp_vote_resolve; }` beside `WindowReSolveRequested`.
  2. `src/ai/AIEngine.cpp`, TakeTurn prologue (beside `m_window_resolve = false;`, `:4415`): reset it. Make
     `window_broke` (`:4359`) return `m_window_resolve || m_bp_vote_resolve`, so the rest of the stale plan is skipped
     exactly as after a response.
  3. `src/ai/AIEngine.cpp`, `resolve_draw_breakpoint` (`:8501`), right after the `window_broke()` early return and
     before any staged merge or enumeration: if
     `NcBpVoteOn() && m_window_resolve_live && nck::t_k > 1 && blindsearch::NoReplay() && m_lookahead_depth > 0`, set
     `m_bp_vote_resolve = true;` and `return;`.
     * `m_window_resolve_live` = real duel turn, not a rollout, no external chooser, so human play and every goldfish
       path are untouched.
     * Do the same in the site-9 blind branch (`:9116-9124`) and at the other blind `kSiteBpResolve` site (`:11834-11840`;
       check that it is a breakpoint re-solve of the same kind before gating it).
     * Do not touch the staged-card merge: the re-entry `TakeTurn` sees the real hand.
  4. `src/core/GameEngine.cpp:1848-1852` and the loop at `:1865-1881`: add
     `if (m_ai.BpVoteReSolveRequested() && !duelhook::TurnOver()) { may_draw_spells = true; }` after each pass. Bound
     the loop with `draw_reentries`: each request follows a card entering hand from the finite library. If the window
     bound is simpler, add the flag to the `window_reentries` clause.
  5. `src/ai/EngineFlags.h`: `NcBpVoteOn()` = `EnvOn("MTG_NC_BP_VOTE", <default>)` plus a heurarm slot
     (`HeuristicArm.h`), per `.claude/skills/coding-conventions.md`.
  6. Unit test (`test/unit/`): an NC duel turn (K>1) where Presence + an enchantment draws. Assert that no
     `kSiteBpResolve` search ran (the `m_bp_resolves` seam stays 0) and that GameEngine re-entered with a K-vote. Add a
     goldfish / human control showing nothing changed.
* **Size.** About 40 src lines across 4 files plus about 60 test lines.
* **Status.** A play change: validate it as one, accept the GT, and repro R14__Merfolk__EE__02 r4 (`stop_after_round 4`;
  expect no `[search]` single at seq 49/52; the Exploration decision comes from the vote). Default: proposed ON as an
  NC-correctness fix, like MTG_NC_BP_RESOLVE, but that is the parent's or USER's call.

**Side pointer (not the USER's question, but where same-state redo really lives).** Inside ONE vote, world k is
installed twice: own proposal, then the scoring cells. `ClearPerGameCaches` runs each time, and the cells pass
`tt = nullptr`. So candidate c's restricted search on world k redoes what world k's own search scored for c at the
same depth: same view, same forecast, same depth.
* Scoring cells were ≈ 9.8 M units in these 12 turns, against ≈ 10-18 M for the own stages.
* Reusing the own search's EXACT root values (not its "no better than" bounds) for the cells is a candidate sound fold
  at an unlimited budget: the same state, forecast and depth give the same value.
* Under a budget it re-prices. It needs a careful identity check, since the bp-enum cache has a measured 0.0079 %
  content residue.

## 5. Questions

None blocking. For the parent: whether to make the §4 change, and its default. The facts are in; it is a play change
toward the USER's NC-K rule. Surface it to the USER together with the answer: the redo they see is real in search units
(≈ 46 % of draw-turn search units) but small in CPU (≈ 4 %), it is not identical work, and the in-world "new-card-only"
rule they describe already exists (MTG_BP_NEW_ONLY).
