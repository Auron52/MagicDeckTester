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
- **Perf 16** (flicker-analysis `456894a95`, WIP): two cuts BUILT but UNVALIDATED, both default ON (post-combat no-kill audit `MTG_POSTCOMBAT_NOKILL_AUDIT`, KO winless certificate `MTG_KO_WINLESS_CERT`). Validation steps in `docs/design/handoff-flicker-perf16.md`. Its Release build (ninja -j1) was still running at handoff: marker `build/scratch/flicker/perf16/BUILD3_DONE`, rc `build3.rc`.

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

1. **Item 8 end-step blink order -- ANSWERED (USER 2026-12-21), verbatim:** "My take here is that we should evaluate
   the situation and make a call on the order. If the lock is near completion then we should include a target that
   advances it and if it is far off we should drop that route. Thragtusk should probably always be one of the options
   if it is out, but for the walls it depends a bit on how much we need cards. If we have land drops and cards to drop
   it may be relatively low value to flicker. Similarily the bird token is worth considering when we have no Thragtusk
   and it increases our clock. Otherwise it is dropped."
   So neither fixed order (`mv` nor the committed tiers): a SITUATIONAL provider prune of the end-step blink targets,
   still searched over what is admitted (usually 1, sometimes 2 options):
   - Lock (Acidic Slime on an opponent land): offered when the lock is near completion, dropped when it is far off.
   - Thragtusk: always offered when on the battlefield.
   - Walls (draw): offered only when cards are needed; with land drops and castable cards in hand they are low value
     and may be dropped.
   - Aether Channeler Bird: offered only when there is no Thragtusk out and the Bird adds to the clock; else dropped.
   Codex to define "near completion" / "need cards" / "adds to the clock" concretely, show the definitions to the USER,
   build it in `FlickerProvider` (in-window order AND the beyond-horizon playout front), and measure vs `mv` and the
   committed order on the Perf pass 10 shapes (+ d8 b0 recovery of every slower game).
   Still open (user-owned): until the situational prune lands, should `mv` (measured 0 slower / 23 faster vs the
   committed order) be the interim default? Default until answered: committed tier order stays.
2. **Fetch ranking interpretation -- ANSWERED (USER 2026-12-21), verbatim:** "If we have no shock that works for a
   colour then it means we have them in hand. We don't particularly need more than 2 of each colour so I don't think
   there is much of a concern there. My take here would be to priortize castability first, shocks second and next
   colour in the list third."
   So the order CHANGES from as built (`cdf51c9f8` ranks the G/W/U colour slots BEFORE the shock preference). New key:
   (1) castability: what this turn needs (N1/N2/N3: M+1 total, a colour unlock, a drawing card castable; Spara's
   Headquarters when nothing is needed this turn); (2) a shock; (3) the next colour in the G, W, U list (first copy of
   each, then the second). Codex: re-order `FlickerFetchOrder` (src/ai/DecisionProviders.cpp on flicker-fetch), update
   `test/unit/test_flicker_fetch_rank.cpp`, and measure it in place of the as-built ranking (the running fetch A/B
   measured the as-built one).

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
