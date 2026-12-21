# Flicker analysis -- handoff to Codex (2026-12-21)

Start here, then read `docs/design/checkpoint-flicker-analysis.md` (last lines) and the ledger
`docs/design/analysis-Flicker.md` (every USER ruling is there verbatim: "Approved deferrals" and the per-item sections).

## Where the work is

| branch | worktree | pushed as | contents |
|---|---|---|---|
| `flicker-analysis` | `.claude/worktrees/flicker` | `wip/flicker-analysis-2026-12-21` | the analysis: rules fixes, perf passes 9-16, ledger, checkpoint |
| `flicker-fetch` | `.claude/worktrees/flicker-panh` | `wip/flicker-fetch-2026-12-21` | flicker-analysis @ `12d73f207` + `cdf51c9f8` (FlickerProvider on the DeckProvider base + the USER fetch ranking, WIP) + `2af277785` (its handoff, `docs/design/handoff-flicker-fetch.md`) |

Neither is on `phase-1-2-deck-analyzer`. Landing goes through the push queue (`scripts/push_queue.py`) as ONE batch once
the work below is done; Prevent Damage's GT moves under `5f9746b83` (accept as a play change).

## Stage status (analyze-deck skill)

1-3 (coverage, implementation, re-check): done; every rules defect the USER ruled must be fixed is fixed (Panharmonicon
items, Group D/E, human end-step order, Pyrohemia/Ocelot intervening-if snapshot `6a22026aa`).
4: blocked on the 3x suite-cost gate. 5 (verification) and 6 (report) not started.

## The gate (the first goal)

Units per game vs Hinata d5 b30 on its profile (71,142 units/game), seeds 2002+3003 pooled, Flicker profile absent:

| pass | d5 b20 | d3 b10 |
|---|---|---|
| perf 13 | 5.98x | 2.97x |
| perf 14 (held-drop fold `17836d82a`) | 5.79x | 2.86x |
| perf 15 (after-turn free-turn cert `5f9746b83`) | **4.41x** | **2.18x** |
| + hold-fetch fold (pending, ~-4%) | ~4.2x (est.) | |

USER (verbatim): "To be clear, I don't want to make an exception for the suite entry without a lot more effort.
Exceptions should be very rare as my goal is to have almost all decks notably faster than Hinata after the keep table is
active." / "And getting just close to Hinata in normal play is not great because Hinata is extremely slow. ... I don't
want a whole lot of decks as slow as Hinata is." / "Search cuts cut the cost of mulligan trials so I reject that
premise." (never touch mulligan/keep policy to pass the gate). ms ratios are useless on this shared box; use units.

## Running at handoff

- **Fetch A/B** (flicker-fetch): `mtg.u1 --batch ab.json --threads 6`, PID 3187940 (relaunched at 6 threads ~22:50 UTC; the
  2-thread first attempt is in `ab.2thr-killed`, ignore it; the PID in `handoff-flicker-fetch.md` is stale).
  Dir `/workspaces/MagicDeckTester2/.claude/worktrees/flicker-panh/build/scratch/flicker/fetch/ab/`, DONE marker
  `ab/DONE`; 2,880 games, ~160 done at 23:26 UTC -> expect ~10-12 h. Arms: AL (old base), G (generic + pip rank),
  U (USER ranking), UF (U + `MTG_FLICKER_HOLD_FETCH_FOLD`), incl. the USER-requested larger play-settings test (U vs UF,
  d5 b20, seeds 11011/12012/13013/14014 x 100). Analysis: `ana.py` in the same dir. Remaining steps: `handoff-flicker-fetch.md`.
- **Perf 16** (flicker-analysis): see `docs/design/handoff-flicker-perf16.md` (written by the stopping agent).

## Remaining, in order

1. Fetch: when `ab/DONE`: build + run `mtg-test` (flicker fetch tests) and scenarios on flicker-fetch; `ana.py`; replay
   every slower U / UF game at `--depth 8 --budget-ms 0`; if UF net <= 0 on the large test and every slower game
   recovers, `MTG_FLICKER_HOLD_FETCH_FOLD` default ON (USER: adopt after "a larger test at play settings"); make U the
   default, delete the temporary levers (`MTG_FLICKER_AL_BASE`, `MTG_FLICKER_FETCH_RANK`); ledger section; then bring
   flicker-fetch's commits onto flicker-analysis (cherry-pick one at a time in flicker-panh: its sequencer is stale).
   If the USER ranking measures worse than G: root-cause, propose an amendment to the USER (never fall back silently).
2. Perf 16 onward: keep cutting units (perf16 handoff). Target: well under Hinata; at minimum <= 3x at d5 b20.
3. Once <= 3x: Stage 4 (profile/baseline, `suite_gate.py --cost`, suite entry with the small overnight entry set, GT),
   then Stage 5 (`verify_deck.py`, nonconv/fd, depth sweep, `leaf_tiebreak`, claude/codex-play sweep fan-out, viewer
   audit, discard buckets, fetch-hold review), Stage 6 report with the 6a disclosure. Mulligan profile only after
   suite entry (and the USER wants USER references first, then generation only where threads can be maxed).

## Open USER questions (repeat until answered)

1. **Item 8 end-step blink order:** adopt `mv` (USER tiers first, mana value descending within a tier;
   `MTG_FLICKER_TIER_MV`)? Recommended yes: vs the committed tier order 0 slower / 23 faster; vs the old MV order
   identical except one d3 game that recovers at d8 b0. Committed tier order stays until answered. Ledger "Perf pass 10".
2. **Fetch ranking interpretation:** colour slots (first G/W/U, then second G/W/U) ranked BEFORE the shock preference (a
   basic only when it fills an earlier slot no remaining shock can fill), as built -- or always a shock while one is
   left? Recommended: as built.

3. **Fetch targets: prune, not just order.** USER 2026-12-21, verbatim: "We should be pruning fetch targets not just
   ordering the,." State on flicker-fetch `cdf51c9f8`: every autonomous fetch path already offers ONE target
   (`FlickerProvider::FetchSearchCandidates` = `FetchTopPickOnly`; `LandSearchFetchPickWidth` via
   `FetchPicksWidthByProvider`; land drop `OnPlayFetchWidth` = 1), the ranking choosing which. Open: should the prune
   instead be an explicit dominance prune that keeps 2 targets where neither dominates (e.g. Spara's Headquarters vs an
   untapped shock when "need this turn" is borderline), in line with "usually 1 option and sometimes 2"? Default until
   answered: width 1 as built. Record the answer in the ledger.

## Constraints carried

- CPU: 8 threads normal / 12 for landing (another container shares the 24-core box). Memory: every engine run carries
  `MTG_RSS_CAP_GB` (12 batch / 4 single); the box has ~47 GB shared with the other container.
- Subagent context handoff at ~250K tokens; subagents never push.
- Session close: `python3 scripts/check_references_safe.py`.
