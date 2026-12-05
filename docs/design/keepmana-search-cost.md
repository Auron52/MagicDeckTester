# Keep Mana: where the play search's cost goes, and what can be cut (2026-12-05)

Branch `keepmana-search` (local). Brief: `logs/keepmana/searchcost-brief.md` on `keepmana-analysis`. Scope set by the
USER: reduce the cost of SEARCH (helps everywhere); do not cheapen only the pre-keep-table bottom trials, and do not make
play weaker to buy cost.

## 0. Levers deleted (USER: "completely useless")

Commit `d68a60d8d`: `MTG_BOTTOM_TRIAL_HORIZON` (v2, `m_real_horizon_cap` and its GameEngine plumbing),
`MTG_BOTTOM_TRIAL_REFUTE` (+ `budgetbind::t_silent*`), `MTG_CURVE_EARLY_PLAY`, `MTG_BATCH_MULL_STATS`, their HeuristicArm
slots and unit tests. All default OFF; deletion byte-identical (14/14 rows, digests and units, vs the pre-deletion
binary).

## 1. Census (std d5 b20, 2HG d5 b20, d3 b10; single-thread, `MTG_TURN_CENSUS`)

Scratch: `build/scratch/kmsearch/census/` (d5a/d5b 60 games each, hga/hgb 35 each, d3 80).

- 68.9M units in all: the real game 9.0M (13%), the bottom-trial games 59.9M (87%). Trials are full games at play
  settings, so a cheaper play search cheapens them by the same factor.
- Units by site: `la_cand` 39.3%, `rollout_step` 23.4%, `greedy_fallback` (horizon-leaf Solve) 21.3%, `fs_pre` 7.2%,
  `la_bp_wave` 6.0%, the rest < 2% each.
- Real-game work beyond the decision's budget: 50% (std d5), 51% (2HG), 31% (d3), carried by 14-16% of decisions.
- Width (`MTG_BF_CENSUS`): mean 33 (std) / 41-55 (2HG) / 36 (d3); lists >= 513 wide hold 7% / 23-38% / 15% of
  candidate mass. An Ulamog cast appears in 13% (std) / 36-43% (2HG) / 29% (d3) of all candidates.

## 2. Ulamog's cast-trigger target fan (`Plan::cast_trigger_target_choice`): the biggest unreasonable branching

"Exile two target permanents" is searched as a rank over multisets of 2 identity classes, over EVERY permanent on both
sides. Each Ulamog plan fans into ~75-150 ranks on a mid-game 2HG board (dump: `kmsearch/dump/g941012.err`, 16 base
plans -> 1,246 candidates, Ulamog in 1,214).

### Probe: opponent-only targets (`MTG_PROBE_CTT_OPP_ONLY`, scratch; the BloodSunProvider shape, applied only when the
opponent has >= 2 legal targets). Not committed; patch `logs/keepmana/searchcost-probe-ctt.patch`.

Same binary, flag off vs on (off reproduces the census digest and units exactly, so the probe is inert when off):

| shape | arm | digest | avg win turn | units | real-game units | CTT clones scored |
|---|---|---|---|---|---|---|
| 2HG d5 b20, 35 g (hga) | off | 7be12ab1c4e5dee9 | 6.0000 | 14,784,297 | 1,866,519 | 4,970,506 (20% dup) |
| | **on** | 2924fa719150b05c | **5.9714** | **10,190,537 (-31.1%)** | **920,356 (-50.7%)** | 947,729 |
| std d5 b20, 60 g (d5b) | off | a75603f38251c4db | 5.9833 | 12,970,154 | 2,504,108 | (not counted) |
| | **on** | b1a56cd2a1cca823 | 5.9833 | **12,067,074 (-7.0%)** | 2,433,766 (-2.8%) | 133,581 |

Wall, hga, the two arms run side by side: 782 s -> 541 s (-31%); real game 98 s -> 49 s. The CTT clones are heavier
per unit than the average candidate (wall falls at least as fast as units).

### Facts the classification hinges on (game traces of d5b + hgb, 95 real games, `kmsearch/over/tr_*`)

- **The opponent holds permanents at Ulamog cast time.** The goldfish opponent plays a land every turn (and in some
  games has scheduled spawns, the "N/N Creature" bodies). 11 real-game Ulamog casts: opponent permanents before the cast
  median 4.5 (std) / 11 (2HG), max 7 / 13; 9 of 11 had >= 2. The 2 exceptions had 0: an Emrakul attack (annihilator
  6) had just cleared the opponent's board, so the trigger was forced onto our own permanents (two Breeding Pools; two
  Forests). The probe leaves that case alone (it applies only with >= 2 opposing legal targets).
- **What the search chose:** in all 9 casts with >= 2 opposing permanents, the committed play exiled two OPPONENT
  permanents (always lands, even when spawns were present). So restricting to opponent targets changes no real-game
  target choice in this sample.
- **No Keep Mana permanent gains from being exiled** (cards.json `parameters` + oracle, all 18 cards): no
  leaves-the-battlefield / dies trigger that pays us (Emrakul's and Kozilek's "put into a graveyard" shuffle does not
  fire on exile and would only refill the library), no upkeep cost, no drawback, no "sacrifice at end" clause. Lands
  (Forest, Breeding Pool, Myriad Landscape, Misty Rainforest, Simic Growth Chamber, Eye of Ugin, Boseiju), Horizon
  Stone, Wilderness Reclamation, Awakening, Exploration, Kruphix, Omnath, the Eldrazi: each only helps us while it is on
  the battlefield. Exiling an opponent permanent, in turn, can only help (fewer lands for the spawn condition and the
  lock, fewer bodies).
- Classification: for THIS card pool, own targets are weakly dominated whenever two opposing targets exist. It is still
  not a generic fold (DecisionProvider.h: exiling our own land is sometimes the line for other decks), so it would be a
  deck-specific provider prune (`KeepManaProvider::CastTriggerTargetsOpponentOnly` + the opponent-width narrowing, the
  Blood Sun precedent). **USER decision.** The sibling agent owns `KeepManaProvider`.

## 3. The real-game budget overruns (std 940140 T1-T3 ~12x)

`MTG_TRACE=search` + `MTG_P16_TRACE` (per-pass units) on the whole d5b and hgb blocks (`kmsearch/over/`, digests equal
to the census, so the traces are inert).

**No loop runs past `Exhausted()` / `Overrun()`.** Every overrun is one ladder pass that the start gate ADMITTED and
that then ran to completion under the proportional overrun ceiling (25 x budget, `kOverrunBudgetMult`). The pattern is
the same in every case:

```
940140 T1  H1:2  H2:2  H3:2  H4:173  H5:231,733 units   (limit 18,000; win 7 at H4 and at H5)
940140 T2  H1:2  H2:2  H3:2  H4:220,721
940140 T3  H1:42 H2:42 H3:213,716
940111 T3  H1:43 H2:143,359          (a game with no mulligan)
```

The warm-up passes are answered almost free from the game-persistent caches (game line cache, rollout game cache:
the previous decision of the same game, or the bottom trial that already played this exact position, searched the same
nodes). The start gate predicts the next pass as `c_prev * (c_prev / c_prev2)`, so two cache-answered passes predict
~0 units and the next pass is admitted; it is the first pass with no cached answer and costs 4-13x the budget, 98% of
it horizon rollouts.

How much it carries (real game only, root = the hybrid host):

| block | decisions | > budget | > 3x budget | units in the > 3x decisions | all with cache-cheap prior passes |
|---|---|---|---|---|---|
| std d5b, 60 g | 181 | 29 | 10 | 1,326,918 of 2,501,861 (53%) | 10 / 10 |
| 2HG hgb, 35 g | 128 | 16 | 3 | 308,232 of 1,068,194 (29%) | 3 / 3 |

In all 13 of those decisions the over-budget pass returned the SAME win turn as the cheap pass below it.

**Why no fix was built.** It is not a missing budget check; it is the gate's estimator reading cache-deflated pass
costs. That exact question was studied in the sparse-ladder research (`docs/design/sparse-heuristic-ladder.md` on
`wip/p18j-int`): pricing every game-cache hit at its stored cost (`_pabb`, D16) made the gate refuse pass 2 almost
everywhere and lost 41 games; `_pabc` / `_pck` narrowed it, and the conclusion there was that "exact depth parity is
not reachable by pricing". A gate change moves the committed depth of every deck, is a quality question (held-out A/B
on every deck plus the d8 b0 recovery), and belongs with that research rather than with a Keep Mana cost pass. Open for
the USER (see the report).

## 4. Other branching looked at

- Redundant legendary casts (4 Kruphix, 4 Omnath; legend rule bins one): BUILT as the redundant-legend fold (§5), with
  the soundness premises checked from card data and the whole pool.
- `legend_keep` between two identical copies (keep-old weakly dominates keep-new for behaviour-identical copies): x2 axis,
  generic soundness unclear (entered-this-turn watchers). Not built.
- Interchangeable Myriad Landscapes are not folded: `FinalizeFoldTags` CONDITION 2 drops a class whose source offers two
  tagged actions (tap for {C} and the sac-search). Sound in principle; the whole copy axis bounds the prize at 1.0-1.9%
  of candidates. DEFERRED: extending the interchangeable-source fold to multi-action sources (each action class tagged
  separately, members field-identical) is the shape; it needs the canonical-prefix twin verifier (`MTG_FOLD_VERIFY`) run
  on it.
- Subset funnel (dupSacSrc / wasteSacMana / overFodder all 0) and the mana side (1.07x collapse): nothing found.
- Post-apply duplicates 9-14.5% of candidates, 80-95% copy permutations; the TT already serves them (`MTG_CAND_DEDUP`
  measured tiny elsewhere).

## 5. Built and measured: the Ulamog fixed target pick + the redundant-legend fold (2026-12-05)

Commits on `keepmana-search` (local): `38d6dd58e` generic fixed-pick hook + param-driven ranking (no provider opts in:
byte-identical), `cc6602256` Keep Mana opts in (`MTG_KEEPMANA_ULAMOG_FIXED_TARGET`, USER-approved lossy prune, DEFAULT
ON), `dfc656a08` redundant-legend fold (`MTG_DUP_LEGEND_INERT`, sound, DEFAULT ON), `e986ecba6` unit cases.

- **Fixed pick** (USER: *"I don't believe we really care what it hits on the opponent's side so we should just choose 2
  permanents and call it a day."*). Ulamog's targets are the first N legal ones of
  `DecisionProvider::CastTriggerTargetFixedOrder`; the target axis has width 1. Ranking: (0) opponent permanents, power
  ascending; (1) for a destroy, our indestructibles; (2) our useless permanents: a mana bank another of ours covers
  (kept = Kruphix for no max hand size / creature body, else the oldest), then Exploration with no land in hand; (3) our
  lands: non-utility before utility (tutor / search / cost reduction), least mana per untap, fewest colours, tapped
  first; (4) forced only: other permanents, the kept bank, Omnath, the untappers, creatures by power. Autonomous play
  only (human play and the board-click chooser keep the full legal set).
- **Redundant-legend fold**: no cast of a second copy of a legend whose card data proves the tie (static abilities, an
  attack trigger, a removal-only cast trigger), and only when every card in the pool, every zone, is `watch_free`. Two
  halves: a copy on our battlefield, and two hand copies with none in play (only the first is offered). Reaches Kruphix,
  Omnath and Ulamog in Keep Mana; Emrakul and Kozilek stay offered. The no-second-Ulamog case was already pruned by
  `OfferDuplicateLegendCast`'s template whitelist (Ulamog CH is `vanilla_creature`); the fold adds the same-turn half.
- Validation: build clean; units 4591/4591 (`scripts/unit_par.sh`, 3 cores); scenarios 698/698.

### Held-out A/B (one pooled batch with the gate rows, 3 threads, `MTG_PGO=0`; both levers off vs on)

Paired avg win turn, unwon = 9. Seeds: std d5 b20 @731000, 2HG d5 b20 @732000, d3 b10 @733000 (`ignore_play_profile`).

| shape | games | off avg | on avg | delta | faster / slower | same digest | units off -> on | ms/game off -> on |
|---|---|---|---|---|---|---|---|---|
| std d5 b20 | 120 | 6.1083 | 6.1083 | 0.0000 | 1 / 1 | 97 | 24,838,530 -> 21,153,304 (**-14.8%**) | 16,077 -> 14,257 |
| 2HG d5 b20 | 60 | 6.1833 | 6.1833 | 0.0000 | 0 / 0 | 44 | 23,147,361 -> 18,510,450 (**-20.0%**) | 34,837 -> 28,913 |
| d3 b10 | 120 | 5.9667 | 5.9500 | **-0.0167** | 2 / 0 | 98 | 15,529,846 -> 13,439,077 (**-13.5%**) | 10,332 -> 9,170 |

Per-game changes: std gi 44 7 -> 6, **std gi 47 6 -> 7**, d3 gi 65 7 -> 6, d3 gi 76 unwon -> 8.

**The one slower game, std gi 47 (seed 731047), attributed.** Reproduced single-game at d5 b20 (6 vs 7). The arms first
differ on turn 2 main 1, before any Ulamog cast is possible and with one Kruphix in hand: the off arm taps Breeding Pool
for G, plays Simic Growth Chamber (bouncing the Pool) and suspends Search for Tomorrow; the on arm plays the Chamber and
holds Search, discarding a Myriad Landscape at cleanup. Neither lever is consulted at that decision; the change is the
d5 lookahead's budget landing on different nodes once the deeper Ulamog subtrees shrink. At `--depth 8 --budget-ms 0`
both arms win on turn 6 with the SAME digest (`73c1827faa8bca77`); the on arm costs 562,364 units vs 646,759. Recovers.

### Gate (same run; ms/game pooled over seeds, per shape; levers at their defaults = on)

| shape | ms/game | units/game |
|---|---|---|
| KM 2HG d5 (worst KM) | 19,882 | 216,714 |
| KM std d5 | 14,697 | 180,726 |
| KM d3 | 7,831 | 101,606 |
| Hinata std d5 (worst Hinata) | 10,411 | 68,839 |
| Hinata 2HG d5 | 9,479 | 60,269 |
| Hinata d3 | 5,160 | 45,156 |

**KM worst / Hinata worst = 19,882 / 10,411 = 1.91x** (gate4 base: 26,826 / 8,694 = 3.09x). Hinata's units are
identical to gate4 (9,398,684 + 11,253,139), so Hinata did not move; its ms/game is +20% vs gate4, which was run on 5
threads under a different box load. Units are not shape-neutral (the gate is wall), but for scale: KM 2HG d5 units/game
fell 375,928 -> 216,714 (-42%) since gate4, and the units ratio is 3.15x. The KM rows here also carry everything landed on
this branch since gate4; the main-2 tail and discard-bucket changes are not on this branch.

### Smoke (`MTG_PGO=0`, 3 threads, makespan 126 min)

266 passed, 5 failed: gods d0/d3/d5 s1001, gods2hg d5 s1001, cyclone d5 s1001. All five carry exactly the digests the
pre-change binary's smoke produced (`build/scratch/kmsearch/`), so they are the known pre-existing movers and nothing
moved from this work (Keep Mana is not in the suite; no other deck's pool is all `watch_free` and none opts in to the
fixed pick).
