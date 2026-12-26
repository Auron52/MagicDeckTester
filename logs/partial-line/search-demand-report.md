# Search-informed demand: prototype measurements (step 3, 2026-12-26)

Design: `docs/design/search-informed-demand-2026-12-26.md`. Branch `wip/search-informed-demand-20261226` (not landed).
Flags (heurarm slots, default OFF): `MTG_SEARCH_DEMAND` (the demand), `MTG_SEARCH_DEMAND_RETIRE` (measurement arm:
the rungs stand down under the NC guard too), `MTG_SEARCH_DEMAND_TRACE` (census lines).

## Identity (flags off)

| Check | Games | Result |
|---|---|---|
| Non-NC autonomous play, 12 decks x 40 games (Angels, Boars, Elves, Five Colour, Fungus, Goblins, Maze's End, Mirrorwing, Niv, Snow, Cyclone, Wellwisher), seed 7310001, head `5066130b0` vs prototype | 480 | **12/12 job digests identical** |
| NC play (`MTG_NC_SEARCH=1`) flag off, bruna / elves / selesnya_lifegain / stompy_surprise x 8, seed 7320001, head vs prototype | 32 | **4/4 identical** (p1); re-checked on p2 inside the A/B batch (below) |

Non-NC autonomous play cannot reach the code: the collection is inside `ReshuffleAvgChoosePlan` (NC only) and the
viewer path needs a `rest=search` token.

## Census (pilot: 30 decks x 3 NC games, seed 9700001, prototype p1, 425 real NC decisions)

One `[sdemand]` line per real NC decision (`MTG_SEARCH_DEMAND_TRACE=1`), counting what the K=8 worlds' re-solved
continuation of the CHOSEN plan contains (`build/scratch/search-demand/pilot2.err`; Landfall and Snow were cut short
in their tail, so they have 3 and 6 decisions).

| What | Count |
|---|---|
| Real NC decisions | 425 |
| Chosen plan contains a hidden event (opener) | 19 (4.5%) |
| Worlds' continuation non-empty (any world) | 13 |
| Continuation names a KNOWN object (items bound) | **3** (Mirrorwing T3 `cast Elvish Mystic`, Storage Lands T6 `land Stomping Ground`, Merfolk T3 `cast Tide Shaper`) |
| World records: known casts / known land plays / known graveyard casts | 8 / 8 / 0 |
| World records: drawn (unknown) casts / drawn lands | 31 / 20 |
| World records: `DigDraw` (cycle or sac-draw) / Vial / sacrifice for mana | 32 / 8 / 5 |
| Treasure makers or uses / untap effects / rituals in the continuation | **0 / 0 / 0** |
| Activations the segment itself pays before its opener (summed over decisions) | 12 |

The three bound applies: Mirrorwing T3 walked twice, stranded once (the backtracker restarted); Storage Lands walked
once, no strand; Merfolk never reached the walk.

Reading: in autonomous NC play the payment before a hidden event almost never has a known continuation to protect.
Most NC decisions contain no hidden event at all (the plan's later casts are part of the same known line, which the
line payer already sees), and when one does, the worlds' continuation is mostly the drawn cards. Of the three step-2
prerequisites, Treasures and untaps did not occur at all; in-segment activations before the opener occurred (12)
decisions (the walk does not price them: an owed prerequisite only if the demand is to be exact there). Cycles and
activations of known permanents do occur in continuations, and the prototype states them (p2 onward).

## (a) NC A/B and (b) rungs retired

One pooled batch (`build/scratch/search-demand/ab1.*`, prototype p2 `86aabb5b5`, `MTG_NC_SEARCH=1`, 32 workers),
20 decks x 50 games x 4 arms, seed 9800001: the dork decks (Elves, Wellwisher, Mirrorwing, Bruna, Selesnya Lifegain,
Stompy Surprise, Five Colour, Green Stompy, Galadriel) plus the decks whose pilot continuations held known items or
NC strands (Merfolk, Storage Lands, Treasure Hunt, Goblins, Dragons, Boars, Critter Lifegain, Fungus, Kithkin,
Spirits, Treefolk). Arms: `base` (rungs kept, no demand), `d` (demand), `r` (rungs retired under the guard), `rd`
(both: the proposal). Status at the time of writing: 4,020 of 4,032 games done; the last 12 (Green Stompy gi15 and
Treefolk gi6/gi31, in all four arms) are a long NC tail. Paired by (deck, game index), loss-penalized win turn:

| Arm vs base | Paired games | Faster | Slower | Net turns | Decks whose digest moved |
|---|---|---|---|---|---|
| d (demand, rungs kept) | 997 | 0 | 0 | 0 | **none** (all 20 byte-identical) |
| r (rungs retired, no demand) | 997 | 0 | 0 | 0 | Elves, Galadriel, Mirrorwing, Treasure Hunt |
| rd (rungs retired + demand) | 997 | 0 | 0 | 0 | Elves, Galadriel, Mirrorwing, Treasure Hunt |

* **(a) No deck faster or slower in any arm; net 0.** No slower game, so there is no d8 b0 / NC slower-game check to
  run. (Finish: the last 12 games; re-run `arms_compare.py build/scratch/search-demand/ab1` when `ab1.DONE` exists.)
* **(b) Retiring the rungs under NC costs nothing measurable here**: 4 decks' play moves (payments differ), but not
  one game's win turn changes in 997, with or without the demand. The demand itself changes no game in 1,000 (the
  census says why: it binds items in under 1% of NC decisions).
* NC flag-off identity on p2: the `identnc` jobs (bruna / elves / selesnya_lifegain / stompy_surprise x 8, seed 7320001)
  ride in the same batch; compare their digests with `identnc.head.dig` once the batch finishes (p1 was identical).

## (c) Viewer strands with the search-stated rest and no human rest

The five step-2 strands, measured with `measure_rest.py` in arm PS (`PS_SEARCH=1`: every commit that carried a human
rest, or a "**" list, instead carries only `rest=search///engine`; `MTG_SEARCH_DEMAND=1`), prototype p3 `38e6b259a`:

| Strand | Search-stated rest at the strand commit (K=4, depth 1, 40 vms) | With K=8, depth 2, 400 vms | PS |
|---|---|---|---|
| Maze's End `s6_gi5` T5 | `act Maze's End#43`, `cast Archdruid's Charm` | `act #43`, `cast Archdruid's Charm`, `act #46` | strand |
| Mirrorwing `s6_gi5` T4 | `cast Fists of Flame`, `atk Soldier Token` | same | strand |
| Cyclone `s8_gi7` T4 | `atk Street Wraith`, `atk Emrakul`, `cycle Unpredictable Cyclone` | same | strand |
| Boars `s8_gi7` T3 | `atk Raggadragga` | same | strand |
| Wellwisher `s4_gi3` T4 | `act Imperious Perfect`, `atk Llanowar Elves` | same | (not a P strand in this run) |

**0 of the 5 strands are fixed with no human rest** (the human-stated rest fixes all 5). The search states a
plausible continuation every time, but not the human's: Gold Rush (Mirrorwing), the Zhur-Taa Druid attack (Boars),
the Curator of Mysteries cycle (Cyclone), and the tutored Gruul Guildgate whose entry paid for both Maze's End
activations are each absent. A strand is defined against what the human went on to do, so a search guess fixes it
only when it predicts the human. 0 turns got worse on these 5 references; 0 identically paid turns changed.

Full run (all 1,159 references): an earlier p2 run (search worlds unbounded) was stopped at 1,955 judged turns:
1 turn worse (Buyback `s1_gi0` T5, same -> strand: a convoke body the engine tapped is not the reference's), 6
identically paid turns paid differently, 0 strands fixed. A p3 rerun (`ps_full3`) stalls at task 2,400 of 5,071 on
Blood Sun, Coin Flip and Kitty Equipment references (tasks running 7+ minutes; a profile shows the time inside
`ApplyHumanMenuProof` / `ApplyPlanDirect` payment and `LinePayDemandWalk`, so bounding the world solves did not
bound it). Diagnosing that is open (handoff).

## (d) CPU

* **NC autonomous:** arm d's CPU vs base over 1,000 games is -0.26% (per deck -4.2% .. +13.6%, all of it noise: every
  arm-d job's digest equals base's, so the work done is the same). The collection copies a few Actions per world
  only for the real decision; no measurable cost.
* **Arm r / rd:** -3.15% / -2.99% CPU vs base (rungs no longer run under NC; the 4 moved decks included).
* **Viewer:** the five strand references, 26 tasks, ran in 16 s (2 workers) at K=4/40 vms and 93 s at K=8/depth 2/
  400 vms. On the expensive references (Blood Sun, Coin Flip, Kitty Equipment) a PS replay currently runs minutes
  (above); not acceptable for an interactive viewer until diagnosed.

## Questions

1. **Retire the rungs under NC?** On this evidence (997 paired NC games, 0 faster / 0 slower, 4 decks' payments moved,
   -3% CPU) the rungs are not earning anything under NC, and the demand is not what makes retiring safe (arm r alone
   is just as clean). Default taken: nothing changed; the prototype keeps `MTG_SEARCH_DEMAND_RETIRE` default OFF. A
   larger held-out sample on the moved decks (Elves, Galadriel, Mirrorwing, Treasure Hunt) is the next step if you
   want to adopt arm r.
2. **Keep the search-informed demand at all?** In autonomous NC play it almost never has anything to state (3 of 425
   decisions), and in the viewer it fixed 0 of 5 strands because the search's line is not the human's. Default
   taken: keep it as a default-off prototype; the viewer's channel stays the human-stated rest.
3. **NC worlds are a seeded scramble of the REAL library order** (`Library::ShuffleUnseen` permutes the existing
   order), so they are not order-independent by construction. The viewer worlds sort the unknown cards first. Making
   `ShuffleUnseenFuture` canonical would change NC play (a play change with its own A/B). Default: unchanged.
4. Single-plan NC decisions return before the world loop, so they get no demand. Default: unchanged (a demand there
   would need world applies that the decision does not run).
