# One applier, step 3 (second part): what the remaining items are, and two log fixes

Branch `wip/one-applier-20261221`, started at `0f4e527d4`. All runs: Release (`MTG_PGO=0`), `MTG_RSS_CAP_GB=30`, the
full `test/regression.sh --smoke` (311 configs + 796 scenarios). Scratch: `build/scratch/one-applier/`
(`smoke-s3g-off.log`, `smoke-s3g-on.log`, `s3g-on-pa.jsonl`, `s3g-on-batch.err`, `winsS3goff`, `winsS3gon`, repro
manifests under `r1/`). Design notes for the next agent: `logs/one-applier/step3-design-notes.md`.

## Commits

| commit | what |
|---|---|
| `7e1b35aeb` | A won-stop in the lever's real apply (`ApplyPlanLive`), the Whispers of the Muse buyback draw line (`ApplyResolveDrawLog::LateReturn`), and `escstats::t_gi` = the global game index (`BatchRunner`) |
| `2d50fb573` | Design notes for items 2 and 3 |
| `ad01ade16` | The won-stop removed again (it moved 11 EDF games); the Whispers line and the t_gi label kept. `step3c-moves-lever-on.txt` = the won-stop binary's lever-ON classification, kept as evidence |
| (this report) | report, `step3c-final-moves-lever-on.txt`, `step3c-pa-compare.txt` |

Net source change against `0f4e527d4`: 10 lines in `TurnSolver.cpp` (the buyback draw line) and 1 in `BatchRunner.cpp`.

## Item 1 (Combo Off route replay): not needed. The moves were something else, and they stay kind 1 log-only

- **The route is not re-derived on the lever path.** The "up to 92 s/phase" was the census COPY's cost:
  `CopyApplyIsolation` swaps out the route memos, so the copy's `aaroute::Trial` walks again. The lever applies on
  the real state with the memo intact, so `Trial` hits, as it does for the executor. EDF d5 lever ON 517 s against
  OFF 494 s, with the same units (1,375,646); the ON run also carries both oracles. No route tape needs feeding.
- **What the 75 "log only, both won" moves are.** Repro alchemist2hg d5 gi 1: both arms log the same route
  ("combo route: win"). The applier then plays Forest, Utopia Sprawl, 2 x Arbor Elf, Seedcradle Witch and Nourish.
  That is the site-10 hand-entry continuation that the route's Stroke of Genius draws arm, resolved by canon. The
  executor plays nothing there, because at depth > 0 its hand-entry twin only arms the d0 second pass. The opponent
  has already lost, so only the log moves.
- **A won-stop was tried and dropped.** Ending the real apply at a continuation point after `OpponentHasLost`
  removed the 54 alchemist moves (searched play-changed 146 -> 102, 0 slower). But it moved 11 EDF games that no
  census difference explains (`step3c-moves-lever-on.txt`, BUGS 11). Restricting the stop to the hand-entry site did
  not separate the decks: EDF also reaches site 10 after its win (T4). There the executor logs a run of
  `UNTAP_SOURCES` events that the applier's canon reproduces, while on alchemist the executor logs nothing. Unexplained
  moves are worse than explained log-only ones, so the stop was reverted. The class stays kind 1, log only, both won.
  The applier plays the canon the search scored.

## Item 4 (log mirrors): Whispers fixed; the step-1 leftovers move no game

- **Whispers of the Muse buyback** (buyback d5 gi 32): the executor's resolution hand diff runs after the whole
  resolution, so it lists the card returned by buyback after the drawn one. The applier flushed at the draw's
  breakpoint, before the return. `LateReturn` logs the returned card when the flush has already happened. Repro gi 32:
  lever ON = GT.
- **The step-1 leftovers** (Niv draw loop, hoisted equips, typecycling): none appears among the moved games of 3b or
  3c. They differ only in census phases that the lever does not apply, or in events the digest does not fold. They are
  still owed when those phases go to the applier (items 2 and 3).
- **`escstats::t_gi`**: set to `job.game_index + wi.game`, the logged global index, instead of the job-local index. In
  smoke the two agree (no chunked jobs), and 28 of 26,765 oracle records with a seed / gi mismatch remain in 3b. The
  census records are all consistent. The cause of the 28 is not chased; `pa_compare.py` keys on the seed anyway.

## Items 2 and 3: not implemented; findings and design in `step3-design-notes.md`

- **Item 2 (recorded continuations).** In the lever-OFF census, 230 of 4,711 searched first-entry phases are
  fingerprint-different (4.9%), and another 72 differ only in the digest log. By deck: cyclone 48, hinata 38, niv 31,
  donate 27, mirrorwing 13, buyback 12, th 11, cyclone2hg 8. Mostly the executor casts MORE: the record holds casts
  at a NESTED occurrence that the plan's choice fields do not encode. Example: donate2hg gi 7, where Brainstorm sits in
  Gitaxian Probe's `breakpoint_casts`. So the applier needs the records as input. Re-derivation alone would move about
  5% of these phases off the scored line. The record format already follows the applier's own sink structure
  (`bp_sink_push` / `main_bp_ord` / `my_bp_sink`), so playback can map each occurrence to its source list with no
  struct change. Design, miss rule and the risk to check first are in the notes.
- **Item 3 (stop-at-breakpoint + re-solve).** A resolver callback that TakeTurn installs for the live apply, called in
  `bp_searched_plan` where the executor re-solves: not targeted, and not `ExecMirrorsUnreplayedBp`. The executor's
  exact settings are listed in the notes.
- **Item 5 (d0 breakpoint phases)**: not started.

## Smoke, both ways (final binary, `ad01ade16`)

| run | lever | extra | result |
|---|---|---|---|
| OFF-3c | OFF | none | **ALL PASS 311/311, 0 configs changed, 0 play-changed (searched and d0), scenarios 796/796** (makespan 10m55s). Byte-identical to GT. (Also ALL PASS on the won-stop binary `7e1b35aeb`.) |
| ON-3c | ON | post-apply oracle + `MTG_FD_ORACLE` | 51 configs changed; **searched 145 play-changed, 0 slower, 1 faster**; d0 1,107 (390 slower / 57 faster, the step-2 classes, unchanged); scenarios 796/796 |

ON-3c moves (`step3c-final-moves-lever-on.txt`, census = the 3a lever-OFF census relabelled `--step3b`): 1,700
moved games, **0 unexplained**. Searched moves by class:

| class | games | win-turn effect | kind |
|---|---:|---|---|
| log only, both won (alchemist post-win hand-entry canon; cmcburn Krosan Verge order; ...) | 75 | none | 1 |
| hidden state (graveyard / hand / staged order) | 48 | none | 1 |
| which identical copy (card number only) | 14 | none | 1 |
| bp_choice re-derived outside the solve context (boars, bruna) | 4 | none | 4 (item 3) |
| executor re-solved at a breakpoint (snow) | 3 | none | 1 |
| different card discarded / milled (th) | 2 | none | 1 |

The Whispers class (1) is gone. The 1 faster game is shades d3 gi 42, as in 3b: the applier realises the FD oracle's
predicted T5. FD oracle: 1 `[fd-diverge]` (niv d5 gi 81), on the executor path and present in every run since 3a.

## Post-apply oracle and payment findings

ON-3c: `payments=741,541 unpayable=3,762 foreign_tap=0 dominated=964`, the same as ON-3b. **Applier-introduced
findings in games that did not move: 0.** In moved games (`step3c-pa-compare.txt`): UNPAYABLE 14 (moved alchemist
Combo Off games: the known Arbor Elf untapper gap of the ORACLE), DOMINATED 1 (extraturns d0 seed 1283, the d0
second-pass class), END-FLOAT in moved d0 / alchemist games. These are the same findings as 3b, and no new payment
difference appears. The executor's own 3,762 UNPAYABLE (oracle untapper gap) and 964 DOMINATED (shared payer) are
unchanged and outside this refactor; they are listed in step3-report.md A.

## Estimate

Still **14-20 days** for the whole refactor, the upper half now more likely. Item 1 cost nothing to keep: there is no
route to replay. But items 2 and 3 are each a real port, not a mirror. Item 2 is a record playback inside
`bp_searched_plan`, with a miss rule and a round-trip check of the Plan fields: about 1.5-2 days with validation.
Item 3 is a resolver callback with the executor's exact re-solve settings: about 1-1.5 days. Item 5 follows item 3.

## What remains, in order

1. **Item 2, recorded continuations as applier input**, per `step3-design-notes.md` (playback keyed on
   `main_bp_ord` / the sink tree; MISS rule; census `apply-rec`). Target: the 230 + 72 census-different phases
   become executor-replay drift only.
2. **Item 3, the resolver hook** for fresh / tail / unverified plans and the probe's `cont` phases (266 + 3,140),
   with the executor's re-solve settings. The 4 kind-4 "bp_choice re-derived outside the solve context" moves
   belong here.
3. The step-1 log leftovers (Niv draw loop, hoisted equips, typecycling), as their phases reach the lever.
4. d0 breakpoint phases, after item 3.
5. Not started, as instructed (for a later agent): the d0 second-pass replacement (834 d0 games, the largest kind-4
   item) and the Cyclone / Fluctuator / Treefolk cycling ports.
6. Optional: the alchemist / EDF post-win continuation log class (75 searched, both won). It needs the source of
   EDF's post-win `UNTAP_SOURCES` events in the executor; see the notes.
7. Payment follow-ups outside the one applier (USER call, unchanged): the oracle's untapper gap and the shared payer's
   DOMINATED payments.
