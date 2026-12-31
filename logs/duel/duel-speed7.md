# duel-speed7 (2026-12-31, branch `wip/duel-speed7`, base `wip/duel-speed2` bd59b48f83)

Continues `docs/design/duel-speed.md` (speed5/6 section). Inference-first: no panel was run. Every number below is read off
existing traces (speed5 `diag_cyc` / `diag_mburn`, speed6 `panelS0` / `panelS`, older panels A-E2 for the window totals,
`s8fix-cyc*` / `duel/int12_rep` for `[blind-choose]` / `[blind-outcome]` values). Scripts: `logs/duel/duel-speed7/`
(`simbound.py`, `poolsize.py`, `chooser_lines.txt` = the 24 traced K=8 chooser calls).

USER rulings this work follows (verbatim, 2026-12-31):
- *"Ideally the median would be closer to 5 seconds, but we can make do with 10 if needed. I also agree that we don't want it
  taking longer than a minute to make its plays."*
- *"I strongly suspect we'll need prunes rather than just budget limitations. I don't want to sacrifice too much quality to a
  budget so we should aim to help the search out with prunes rather than just cutting it short. ... If we do set a budget it
  should be relatively permissive to ensure we only sacrifice on quality in cases that are really difficult. (and maybe flag
  those as potential cases to prune) I don't think cutting the forecast games or turns is a particularly good idea because it
  misses too much."*
- *"I would recommend pulling in heuristic hints on this as needed based on our discard heuristic needs to help address one
  bad future cases. Unlike clairvoyant lookahead sometimes the heuristics will be smarter."*
- Prunes may remove lines only if data shows them safe AND the USER agrees (every lossy prune below is DEFAULT OFF).
- Never fewer or shorter forecast games, never fewer worlds (K >= 8).

## What was built

| flag | class | default | where | what |
|---|---|---|---|---|
| `MTG_DUEL_CHOOSER_STOP` | SOUND stop | **ON** | `nck::PickOverSamples` / `LastCandidateDecided` (NcK.h), `BlindChooseDrawSpell` | the LAST candidate's remaining samples are skipped once its worst case (every unscored sample a no-win) beats the fully scored leader on samples won + summed win turn, robustly (with any one sample left out of both). The pick is unchanged; so is the game after it (every chooser search runs between two `InstallSample` calls, each clearing the per-game caches; the outcome pool's shares are fixed at its start). `vals` keeps -1 for the skipped samples; the robustness clause makes s10fix-cyc2's `RestsOnOneSample` (the Ponder hint) read the same verdict as on the full row. |
| `MTG_DUEL_OUTCOME_DUP_FOLD` | SOUND identity fold | **ON** | `BlindChooseOutcome` (AIEngine.cpp), `chooserfold::FirstEqualEarlier` (new `src/ai/ChooserFold.h`) | two options whose `apply` leaves the COMPLETE same state (`boardid::BoardsEqual`, GameState's defaulted `==`) have the same search input on every sample (the blind key is the pre-choice state's, common to all options); the later one copies its twin's row. The twin test runs inside sample 0's loop right after the option's own `apply`, so every apply and search runs in the current order. All options twins of option 0: samples 1..K-1 are skipped (pick 0; `InstallSample(0)` as the loop's end leaves it). Byte-identical except where a twin's re-search on warm caches would have differed under a finite budget. |
| `MTG_DUEL_CHOOSER_BUCKETS` | LOSSY one-option provider prune | OFF | `BlindChooseDrawSpell` (Ponder branch) | on a duel side's real turn (nck::t_k > 1), a keep-vs-shuffle Ponder fan of two is played on the deck's discard-bucket verdict (`DecisionProvider::PonderHintVerdict`: KEEP when the look holds what the deck needs now, SHUFFLE when every card is bottom-bucket) WITHOUT the 2 x K searches. No verdict (the middle buckets): the searched pick. Prints `[chooser-prune] ... verdict= pick= searches_skipped=` on every firing. Never in human play. |
| `PonderHintVerdict` (virtual + Cyclone override) | carried verbatim | -- | DecisionProvider.h, DecisionProviders.{h,cpp} | copied from `wip/s10fix-cyc2` 6bfc856f6f (minus KnownTopWorthHolding) so this branch builds alone. **Take ONE copy when both land.** |
| `MTG_DUEL_WINDOW_SACDRAW_SURPLUS` | LOSSY one-option provider prune (window menu) | OFF | `OwnActionOptions` (e) (OpponentResponses.cpp), `opresp::SacDrawLandSurplus` | an ENGINE responder is offered a Horizon land's end-step draw only when the land is surplus: lands left after the sacrifice >= max(2, the highest MV among nonland cards in hand). Pruned, the menu is empty and no window search runs. A human responder keeps it. |
| `MTG_NCK_VOTE_POOL_W0_SHARES` | value lever (re-price) | 1 (= as before) | AIEngine.cpp (W0 site), `VoteSearchScope(pool, left, weight)` (DuelSpeed.h) | with `MTG_NCK_VOTE_POOL_W0`: world 0 counts as W searches of the first phase (planned 2K - 1 + W) and is capped at W shares. W = 1 is byte-identical. |
| `[budget-bind] what=vote_declined_round` / `vote_declined_rescore` | log only | -- | AIEngine.cpp | the vote pool refusing an optional completeness round / re-score cell is a bind too; it now prints like every other (cap = the pool, spent = its spend). |

Unit tests: `test/unit/test_duel_speed7.cpp` (6 cases; registered in CMakeLists.txt): LastCandidateDecided cases, a
4,000-trial property test that the stop never changes PickOverSamples' pick (and saves calls), the -1 trace entries, the
fold's class mapping, the weighted vote scope's cap, SacDrawLandSurplus. Not run here (no build); `g++ -fsyntax-only` clean
on every changed TU (flags of int13i-heldup's compile_commands).

## Task 1: the outcome / draw-spell chooser

### Sound folds: what exists, what is left (measured on the 24 traced K = 8 calls)

- The candidate generators ALREADY fold the obvious equivalences: same-NAME scry / surveil / ReorderNoShuffle dispositions
  (TopDispositionCandidates' identity fold), ExileThenReorder (fold M1), the look-take dig (EtbDigCandidates' name fold),
  Jaya (`distinct`). So "same card to the same zone" rarely reaches the chooser. The new complete-state fold is the
  safety net for what still does (clamped pins, a pile / put option that changes nothing); its yield in the traces is ~0.
- Samples cannot be folded: each sample re-blinds the own library (`key_of(k)`) and installs another forecast, so no two
  samples share a search input; options differ by construction (Ponder keep vs shuffle never coincide).
- The early stop is the only sound saving with any yield, and it is small: `simbound.py` over the 24 calls (448 searches):
  the existing PickOverSamples bound already gives 439; + the last-candidate stop 433 (draw-spell only); a sample-major
  two-sided bound for BlindChooseOutcome would give 1 search of 192 (not built: it would also reorder that chooser's
  cache-sharing searches). Why so little: 10 of 24 calls are TOTAL ties (every option, every sample = 16 = no win, or
  identical rows), and the rest are near-ties decided by one or two samples -- a bound needs a gap larger than the samples
  left. **The chooser's cost is not wasted branching; it is real indecision. That is what a prune (below) is for.**

### The lossy prune (MTG_DUEL_CHOOSER_BUCKETS, DEFAULT OFF)

Ponder keep-vs-shuffle only (the measured case: speed5 `diag_cyc` Cyclone T1 Ponder = the 16 roots, 202 s priced / ~207 s
CPU; panel S's 11 `drawspell_k` binds are the same call). Put-backs (Brainstorm / Brainsurge) are not covered yet: the
chooser does not see which cards a put-back index returns without resolving it, and Cyclone already has a USER-pending
one-option put-back lever (`MTG_CYCLONE_PUTBACK_SINGLE`, Q33). Scry / surveil already have a provider prune of the same
kind (`DecisionProvider::ScryVerdict`, applied in TopDispositionCandidates).

Expected saving per firing: 2 x K = 16 full searches -- ~200 s priced unpooled (diag_cyc), ~60-72 s with
`MTG_DUEL_OUTCOME_POOL` at 4K (11 of 16 cut at 4.5 s).

## Task 2: window leaves

Why a one-option menu runs 16 leaves: `GenericWindowY` (DuelRunner.cpp) -> the exchange's root decision
(`decide_uncapped`): for each of the decider's `fov_k` = 8 determinisations (`NcModelOf` -> `Determinise`: the other side's
hand AND library re-sampled, salts re-keyed) `ex.Search` scores every root candidate -- pass + the one option = 2 leaves,
each a `FovForecast` game of `fov_turns` plies. 2 x 8 = 16. Same shape as the chooser: n options x K samples.

Sound folds: none of material size. Determinisations never coincide (library order + salts always differ); pass and the
option differ by the act. A sound bound on the summed FovScore (outcome 0..2 per determinisation) needs a gap of more than
2 x (dets left); both observed one-option windows tie on outcome (8 = "neither" in all 8 dets) and on `won`, and differ only
in the leaf keys. (Same lesson as task 1.)

The two one-option windows in speed6 (panel S, also in S0 and panels A-E2):
- Stompy__Merfolk__00 r2, B's end step: the menu is **"Waterlogged Grove (sacrifice: draw)"** (section (e) of
  OwnActionOptions; B: Botanical Sanctum + Waterlogged Grove, hand Master of the Pearl Trident x2, Lord of Atlantis x2, Sink
  into Stupor). Pass won (keys 8/0/15/-19/6002/76/-1 vs the draw 8/0/15/-25/5007/28/-6). 61.5 s CPU pooled, 83.6 s S0,
  151-172 s in E1/E2. -> `MTG_DUEL_WINDOW_SACDRAW_SURPLUS` (lands after 1 < max(2, 3)): pruned, no window.
- Cyclone__EE__00 r2, A's end step: A holds only Scalding Tarn untapped with Brainstorm / Ponder / Brainsurge in hand; the
  option is an end-step own-state instant (EotKindOf: Brainstorm, paid through the held-fetch mana route). Race keys tie,
  pass wins on the last key (.../7 vs .../5). Not covered: whether to Brainstorm at the opponent's end step is a real
  decision; a rule there is the USER's (question below).

## Task 3: permissive pool sizes (derived, not run)

Method (`poolsize.py`): per pool, the per-search (per-leaf) priced demand d is fitted as log-normal by maximum likelihood
with RIGHT-CENSORING (a cut search only says d >= its cap; an uncut one gives d exactly), and the p95 share is converted to
a MULT. Fixed shares scale linearly with the pool (share = MULT x budget / planned searches), so MULT_95 = p95(d) x planned /
budget. One decision budget = 90,000 units x 25 us = 2,250 ms priced (the window budget is the same at these settings).

| pool | data | p95 per search | MULT_95 (bind on ~5% of searches) | now | **proposed default** |
|---|---|---|---|---|---|
| vote (`MTG_NCK_VOTE_POOL_MULT`) | 168 `[duel-prv]` searches (diag, 58 cut) as d / cap; cross-check: panel S 122 / 794 searches cut at their share (15.4%) with the diag sigma 1.54 | d/cap = 7.0 (diag: Cyclone + MBurn, the worst decks); 2.6 (panel S, all 5 repros) | 224 (diag) / **84** (panel S) | 32 (4K) | **96 (12K)** |
| W0 (`MTG_NCK_VOTE_POOL_W0_SHARES`, new) | world 0 = the side's full search under its own 225 s ceiling: 21 S0 decisions (priced - vote_priced; the one decision that also held chooser roots dropped) + 7 diag roots (1 at the cap) | 55 s (sigma 1.64, p50 3.7 s) | at vote MULT 96 the first-phase share is 96 x 2.25 / (15 + W) s; W x share >= 55 s gives W >= 5.1 | W = 1 (4.5 s) | **W = 6** (61 s cap) |
| outcome (`MTG_DUEL_OUTCOME_POOL_MULT`) | the 16 chooser roots of diag_cyc (uncensored; one call) | 41 s (sigma 0.94) = 18 budgets per search | 293 for n x K = 16 | 0 (= 4K = 32) | **288 (36K)** (for n = 4 calls that is 9 budgets per search; outcome_k never bound in S) |
| window (`MTG_DUEL_WINDOW_POOL_MULT`) | panel S's 32 leaves (24 cut, uncut leaves known only as their mean) + 7 unpooled window totals (100-207 s priced, leaf means 6.3-12.9 s) | 33-85 s per leaf (sigma 1.22) | 235-600 for 16 leaves | 32 | **256** (36 s per leaf) |

Caveats: the outcome row is ONE chooser call; the window row is TWO windows (replicated across panels); the vote row's two
estimates differ 2.7x because the diag runs are the two worst decks. The proposals are the round values at the
representative estimate, not the worst-deck one.

**Per DECISION instead of per search:** a decision binds if ANY of its searches binds (~38 vote searches per decision in
S), so binding on 5% of decisions needs the per-search tail at ~0.13%: vote MULT ~670, i.e. more than the per-search priced
ceiling (100 budgets) already allows for a 16-search phase. At the decision level the pools cannot be both permissive and
binding: the speed target has to come from prunes, and the pools stay a backstop whose `[budget-bind]` lines name the hard
cases. That matches the USER's ruling.

`[budget-bind]` coverage: every armed pool prints when it binds -- `vote_search`, `vote_w0` (also with W > 1), `outcome_k`,
`drawspell_k` (VoteSearchScope), `window_leaf` (WinLeafBook), and now `vote_declined_round` / `vote_declined_rescore`.

## Expected CPU per repro (panel S basis; nothing measured)

| repro | S game CPU | what moves | expected |
|---|---|---|---|
| Cyclone__EE__00 r2 | 778 s | CHOOSER_BUCKETS on the T1 Ponder (if the verdict is clear) | -60..-72 s with OUTCOME_POOL at 4K; -200 s unpooled. 0 if no verdict. |
| Stompy__Merfolk__00 r2 | 174 s | WINDOW_SACDRAW_SURPLUS | -61.5 s (the whole window) |
| EE__MBurn__02, EE__Stompy__01, MBurn__Stompy__02 | 88 / 504 / 22 s | none of the new levers fire in their traces | ~0 |
| all | | CHOOSER_STOP + DUP_FOLD (sound) | ~2-3% of chooser searches |

## Repros / A-B plan (for the parent's combined build)

1. Identity of the sound pair: panel S's 5 repros (S env), default binary vs `MTG_DUEL_CHOOSER_STOP=0
   MTG_DUEL_OUTCOME_DUP_FOLD=0`, `MTG_BLIND_TRACE=1`: digests must match; count `-1` entries in `[blind-choose]` and
   "every option folds" lines.
2. `MTG_DUEL_CHOOSER_BUCKETS`: Cyclone vs each of the other four, ~20 held-out seeds each, both arms, `MTG_BLIND_TRACE=1`.
   Per `[chooser-prune]` firing, compare the verdict with the arm-off searched pick at the same (undiverged) decision ->
   agreement rate; then the paired win% A/B; every disagreement checked at d8 b0 (the USER's prune rule: data shows safe,
   then the USER agrees; a non-clairvoyant loss is a defect in the verdict, to fix).
3. `MTG_DUEL_WINDOW_SACDRAW_SURPLUS`: Merfolk vs the other four, ~20 seeds; count pruned windows; paired win% A/B; the
   pruned windows re-scored at d8 b0.
4. Pool sizes: one pooled batch, panel S's repros, arm = vote 96 + W0 on with W 6 + outcome 288 + window 256 vs S: expect
   `[budget-bind]` on ~5% of searches.

## USER questions (each with the default taken)

1. **Pool defaults** (USER-owned settings): vote MULT 96 (12K), W0 W = 6, outcome MULT 288, window MULT 256, derived above.
   They stay env levers, default OFF, until you rule. Default taken: none switched on.
2. **Horizon-land end-step draw** (`MTG_DUEL_WINDOW_SACDRAW_SURPLUS`): offer it only when lands after the sacrifice >= max(2,
   highest MV in hand)? Default taken: OFF until its A/B.
3. **Ponder by bucket verdict** (`MTG_DUEL_CHOOSER_BUCKETS`): play the deck's discard-bucket verdict without the 16
   searches when it is clear (all bottom-bucket -> shuffle; a needed-now card -> keep)? Default taken: OFF until its A/B.
4. **Cyclone's end-step Brainstorm off a lone fetch** (the other one-option window, 60.9 s): rule it, or keep it searched?
   Default taken: searched.
