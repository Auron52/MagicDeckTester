# EE land-drop prune (P1 / P2): findings, 2026-12-20

Branch `wip/duel-landdrop` (code commit 2773ecc30, base origin/feature/control-mode 6cda3bc06). Scratch
`build/scratch/duel/landdrop/` (`$S`). Arms are per-job heurarm flags in ONE pooled manifest per run:
* **ctl**: both off.
* **p1** (`MTG_EE_LANDDROP_P1`): at a premise root (EE has a land in hand, no land played this turn, opponent has no
  hand disruption, EE's land census < 6) the no-land-drop plan family is removed. The pure idle pass is still appended
  by every host, so "do nothing more" stays available. Which land to play stays searched.
* **p2** (`MTG_EE_LANDDROP_P2`): P1, plus the idle pass is NOT appended while the list holds a land-drop plan. This
  conflicts with the hard rule "DO NOTHING MORE IS ALWAYS AN OPTION" as worded, so it is measured only.

The template is k16_extension's E315B jobs: EE K8 against 21 opponents, both sides K8, with each opponent's own budget.
Build b1 rc=0, units pass, smoke 0 changed (MTG_PGO=0, nothing accepted).

## Results

| sample | deals | ctl wins | p1 wins | p2 wins | p1 vs ctl (flips +/-, 95% CI) | p2 vs ctl (flips +/-, 95% CI) |
|---|---|---|---|---|---|---|
| census: 5 opponents x deals 00-03 | 20 | 8 | 8 | 8 | +0.0pp (0/0) | +0.0pp (1/1) [-14.2,+14.2] |
| A/B: 21 opponents x deals 04-06, held out | 63 | 30 | 29 | 31 | -1.6pp (1/2) [-7.0,+3.8] | +1.6pp (2/1) [-3.8,+7.0] |
| **pooled** | 83 | 38 | 37 | 39 | **-1.2pp (1/2) [-5.3,+2.9]** | **+1.2pp (3/2) [-4.1,+6.5]** |

The A/B is held out from the census: it uses deals 04-06 where the census used 00-03 (I added a `deal_offset` argument
to `mkman.py`). Seven EE deal seeds recur under different opponents in the template, but those are different matchups.

**CPU, duel total (both sides), arm/ctl:**

| | census | A/B | pooled | byte-identical EE games only | divergent games only |
|---|---|---|---|---|---|
| p1 | 0.781x | 0.830x | **0.821x** | 0.860x (52 games) | 0.772x (31) |
| p2 | 0.810x | 0.825x | 0.822x | 0.844x (46) | 0.799x (37) |

EE-side CPU: p1 0.776x (census) and 0.810x (A/B); p2 0.782x and 0.797x. On the 52 games whose EE play is
byte-identical to ctl, P1 still removes 14% of the work, so that part is pure waste removed with no change to play.
P2 saves nothing measurable beyond P1 (0.822x vs 0.821x pooled).

**Fire counts (`[landdrop]` rows at real EE main-phase roots; reason 0 = n/a, 1 = premise, 3 = enough-mana exception):**

* A/B: ctl had 427 roots {0: 174, 1: 226, 3: 27}. The premise held in all 63 deals, at T1 63, T2 58, T3 41, T4 30, T5 14,
  and 21 later. p1 fired at 225 roots and p2 at 220. The discard exception (2) never fired, because none of the 21
  opponents has hand disruption. Only the unit test covers it.
* Census (full: each job's rows taken from the run it completed in, `$S/census_full/`): ctl had 140 roots
  {0: 52, 1: 75, 3: 13}. p1 fired at 72 and p2 at 70. The `census_merged/` report the parent saw held census rows
  from the resumed run only (38 of 60 jobs), so use `census_full/`.
* **How often ctl voluntarily skipped a land drop** (a premise root whose searched line played no land): 2 roots in
  2 census deals (dragons__01 T2, dragons__02 T5) and 6 roots in 5 A/B deals. Most premise roots whose chosen line
  played no land had no searched line at all (5 of 7 in the census, 22 of 28 in the A/B).
  * Of the real skips, critter_lifegain__06 T2, hydras__04 T4 and boars__06 T3 kept a land in hand for the turn. In
    each, p1 played the land with the same casts, and every one of these games is an EE win in both arms.
  * In giants__04 T5 and dragons__02 T5 the executor played the land later in the same main anyway. The cast order
    differed; the land drop was not skipped.
  * None of the deals with a ctl skip flipped under p1.

## Flips, root-caused (first divergent decision, `$S/firstdiff.py`)

**No flip in either sample comes from the root prune removing the line ctl chose.** In every flip, the first
divergence is a decision whose evaluation searches EE's next turn(s), and the prune is active inside those searches.

| deal | arm(s) | result (arm vs ctl) | first divergence | mechanism |
|---|---|---|---|---|
| A/B landfall__05 | p1 | lost r7 vs won r8 | B's r2 end step: p1 cracks Windswept Heath at the end of the opponent's turn, ctl holds it (cracks a round later) | `SearchFetchCrack` (hold vs crack) searches EE's next turn, where P1 removed the no-drop plans. The shuffle then dealt p1 Opalescence where ctl drew Plains. Draw-luck downstream of a timing choice; nothing was pruned at a real root. |
| A/B merfolk_turns__04 | p1 and p2 (same digest) | lost r7 vs won r9 | **the opponent's** r1 main 2: Merfolk Turns casts Tidal Warrior in p1/p2, not in ctl | B's forecast of EE runs on A-config scratch threads, which carry the arm, so B's model of EE changed and B played differently. EE made no different decision before this. p1 and p2 produced the identical digest independently, so this is deterministic and caused by the flag, not noise. |
| A/B prevent_damage__05 | p1 and p2 (same digest) | won r7 vs lost r6 | EE's T3 upkeep: ctl sacrificed Sterling Grove (Forest tapped) to put Enchantress's Presence on top, p1/p2 kept Grove and drew Windswept Heath | Same class: an upkeep decision evaluated by searching the turn, with the prune inside. The activation is **not logged as a duel step**; it shows only in the board delta at the T3 DRAW step. |
| A/B landfall_elementals__04 | p2 | won r8 vs lost r4 | EE's mulligan bottom: p2 bottoms EE + Calming Verse, ctl bottoms EE + Force of Vigor | The bottom is chosen by playing each candidate out. Under p2 those playouts run with the prune, so their values moved. (p1 matched ctl byte for byte here.) |
| census dragons__00 | p2 | lost r9 vs won r11 | EE T1 main: ctl plays Temple Garden untapped (2 life) + Wild Growth, p2 plays Temple Garden only | NC-K table, 8 worlds. ctl: {TG + WG} sums to 62, {TG} 62, `<pass>` 70 (worst in every world). ctl kept sample 0 on the tie. Under p2, world 3 scored both candidates worse (13, 12), so {TG} won by 1. The pruned `<pass>` was dominated everywhere; P2's in-search effect broke a tie. |
| census stompy_surprise__00 | p2 | won r8 vs lost r4 | EE T2 main: ctl plays Wooded Foothills, cracks it and casts Presence; p2 plays Temple Garden and keeps Foothills (1 life more) | Candidate values differ in several worlds (e.g. world 2 {TG + Presence}: 9 in ctl, 7 in p2). ctl's `<pass>` scored nw 8 nw nw nw nw nw nw and was never best. Same mechanism as dragons__00. |

The p1 census divergences (7 of 20 games, no flips) are the same class. For example, in dragons__01 p1 cracked the
fetch at the opponent's end step and ctl in its own main, and the shuffle then changed the draw.

So the measured flips are noise from the prune acting *inside* the search, on decisions near a land drop:
* end-step fetch cracks,
* upkeep tutors,
* mulligan bottoms,
* the opponent's forecast of EE.

None of them is a case where the skipped land drop was the better play. The win deltas are about +-1 game in 83,
inside their CIs.

## Recommendation

* **P1: adopt default ON, as an EE provider prune, with USER approval.** The results:
  * win effect: -1.2pp pooled, CI [-5.3,+2.9], 1 flip to EE and 2 to the opponent, none attributable to a pruned
    better line;
  * duel CPU: 0.82x, and 0.86x even on games where EE's play is byte-identical;
  * ctl skipped a land drop voluntarily in 8 of 83 deals, and none of those skips changed a result.

  P1 matches the USER's rule ("little to no benefit except perhaps against discard decks and when we already have a
  good set of lands out"). It is rule-compliant: the pure idle pass stays, and the land choice stays searched. Two
  exceptions are untested in games:
  * the discard exception has no k16 opponent with discard;
  * the mana threshold (6) was not swept.

  A 3-deal x 21-opponent sample cannot rule out a small negative. The 95% CI floor is -5.3pp.
* **P2: do not adopt (USER's call).** It conflicts with the hard rule "DO NOTHING MORE IS ALWAYS AN OPTION". It is
  win-neutral (+1.2pp, CI [-4.1,+6.5]) and buys no CPU over P1 (0.822x vs 0.821x). Its extra flips come from moving
  tied decisions, not from a better line.

## Notes / defects found on the way

* The census run died at 22/60 on its own `MTG_RSS_CAP_GB=10` (rc=137). `run_batch.sh` now uses 20; the A/B ran clean.
* `compare.py` reads only `out/batch.err`. After a resume, merge the crashed run's `[duel]` and `[landdrop]` rows for
  the jobs that completed there (done in `$S/census_full`).
* `firstdiff.py` must strip `job=LD_<arm>__` from step text. Otherwise every `[duel-resp]` step reads as a divergence.
* **Logging gap:** an EE upkeep activation (Sterling Grove, prevent_damage__05) produces no duel step and no
  `[duel-resp]` line. It shows only in the board delta. Worth a step for viewer and reference fidelity.
* Side B carries no flags block, but B's model of EE (scratch threads with A's config) carries the arm. So an arm
  also changes the opponent's play (merfolk_turns__04).

Artifacts: `$S/ab/report.txt`, `$S/ab/pairs.csv`, `$S/census_full/report.txt`; copies sit beside this file.
