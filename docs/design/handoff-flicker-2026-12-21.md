# Flicker analysis -- handoff to Codex (2026-12-21)

## Codex takeover (2026-12-22)

- Owner: Codex `/root`; objective: finish the Flicker analysis through the speed gate, all verification stages, and report. Active Codex goal created for this objective.
- Current stage: perf pass 16 validation, starting with `build/scratch/flicker/perf16/p1/run.sh`. The candidate binary `perf16/mtg.c1` is built from WIP commit `456894a95`; perf 16 remains unvalidated at takeover.
- Existing fetch batch: PID `3187940` (`flicker-panh` fetch A/B, 6 threads) was alive at takeover; `build/scratch/flicker/fetch/ab/DONE` was absent. Do not overlap another big batch with it. Next: follow `handoff-flicker-fetch.md` when DONE appears.
- Resource check: 47 GB RAM, 24 GB available and 6 GB swap in use; keep the perf 16 quick checks within the small lane until the fetch batch finishes.
- Ownership timer: active yielded Codex exec cell `6`, verified running; it sends a status notification every 30 minutes while this turn remains active. A long-process completion waiter must be added for each long run, with the separate two-hour status notification.
- Backup: initial standby `/root/flicker_standby` lacked tools, so a replacement `/root/flicker_standby_2` was spawned. The replacement confirmed repository, shell and collaboration access, and armed a 30-minute yielded status timer (its cell `4`, verified running). It will check owner status and take over only if this owner becomes inactive with work remaining. Neither its timer nor this owner's timers are verified to survive conversation closure; autonomous continuation after closure is **not guaranteed**. Keep the owner turn active through completion.
- Files owned elsewhere: `.claude/worktrees/flicker-panh` and its fetch code and scratch batch belong to the fetch stream; do not edit while the batch runs. Current owner edits `flicker-analysis` and this handoff.
- Next action: run perf 16 quick checks, inspect mismatch and certificate counters, then scenarios and the A/B once the fetch batch has finished. Continue with the main remaining order below.
- Perf 16 quick check launched as PID `3213627` (`bash build/scratch/flicker/perf16/p1/run.sh`; child PIDs `3213630` census and `3213631` mismatch verify), completion waiter yielded cell `12` verified running. Fetch PID `3187940` completion waiter yielded cell `13` verified running. Separate two-hour status timer yielded cell `11` verified running. The census single game completed: 690,447 units, `fsl_edge_no_reach=18226`, free-turn audit UNSOUND=0. No `[ko-winless]` line appeared; investigate why the deck-level audit may not qualify.
- Soundness review found that Aether Channeler's bounce can allow the same Acidic Slime or Venser to be cast repeatedly. The WIP perf 16 bound capped these by physical copies, an unsafe undercount. `TurnSolver.cpp` now counts every mana-affordable Venser recast in KO damage; `FreeTurns.h` now counts every mana-affordable Slime/Venser recast in the land-strip bound. `GoldFishRunner.cpp` has a one-line `[postcombat-audit]` diagnostic under `MTG_ROLLOUT_STATS` to identify why the KO certificate has not fired. These source edits are unbuilt; rebuild and rerun verification before using perf 16 measurements.
- Root cause of the missing `[ko-winless]` line: `KoWinlessCert` rejected every game with `opponent_library_dealt`, which is normal for Flicker (the passive opponent receives a real library). Changed it to decline only if that dealt library is already empty, since an audited Flicker deck cannot force opponent draws or mill and a single ordinary draw from a nonempty library is not deck-out. This edit is also unbuilt/unvalidated.
- Corrected Release rebuild launched with `MTG_BUILD_JOBS=1 ./build.sh`, PID `3223400`, exec session `22259`, completion waiter yielded cell `46` verified running. After rc 0, copy `build/Release/mtg` to `build/scratch/flicker/perf16/mtg.c2`, rerun the quick checks against c2, then scenarios. The original c1 verifier may still be running against the immutable c1 binary; its result is diagnostic only after the soundness fixes.
- Original c1 quick checks DONE: single-game census 690,447 units, `fsl_edge_no_reach=18226`, free-turn reach UNSOUND=0; d3 b0 mismatch harness on Flicker 6 games and Prevent Damage 2 games: KO MISMATCHES=0, free-turn UNSOUND=0. Its KO winless certificate never executed (the now-fixed dealt-library guard). These results validate c1's FSL cut, not the corrected KO certificate.
- Fetch ranking source in `flicker-panh` was changed while its immutable `mtg.u1` A/B remains running: comparator now puts shock ahead of colour slots after immediate castability (`tier, pip gain, shock, slots, name`), with a unit fixture for shock versus U1. Changes are unbuilt/unmeasured. Fetch branch owner is now this Codex turn; the A/B's original ranking remains its valid measured arm. See `handoff-flicker-fetch.md` takeover note.
- Fetch `mtg-test` build launched at one job from `flicker-panh`, PID `3228078`, exec session `44314`, yielded completion waiter cell `88` verified running. Combined active work is fetch A/B six threads, perf 16 build one, fetch unit build one. No other heavy job should start until a build finishes.
- WIP commits for durable takeover: `d5bef9119` on `flicker-analysis` (perf16 certificate fixes and this handoff; still unvalidated) and `018b6a494` on `flicker-fetch` (USER shock-before-colour ranking and unit fixture; still unvalidated). Neither was pushed or landed.
- 30-minute owner status timer fired once (2026-12-22 ~01:17 UTC): fetch A/B PID `3187940` alive (six threads, 16/44 jobs complete), corrected perf16 Release build PID `3223400` alive (one job, TurnSolver and DecisionProviders completed, now GameEngine), fetch `mtg-test` build PID `3228078` alive (one job, core compiled, unit sources compiling). RAM 47 GB total / 20 GB available. Owner remains active; no stage transition yet.
- Situational blink rule: created a separate `flicker-situational` branch/worktree at `.claude/worktrees/flicker-situational` from corrected `flicker-fetch` HEAD to avoid editing a compiling source tree. `git worktree add` checkout PID `3231467` is still running; completion waiter yielded cell `141` verified. Do not remove this worktree without `scripts/check_references_safe.py` and `scripts/safe_worktree_remove.sh`. Planned definition: Slime offered when this or one further equal blink completes the free-turn lock; Thragtusk always offered; walls offered when near-term hand resources are thin; Channeler Bird offered only without Thragtusk and when it shortens the attack clock. These are design candidates, not yet implemented or measured.
- Corrected perf16 `p2/run.sh` scratch script is prepared against `mtg.c2` and runs its census then its mismatch batch **sequentially** (one engine thread at a time) so the six-thread fetch A/B plus one-job fetch unit build remain within the eight-thread cap after the perf build exits.
- Corrected perf16 Release build PID `3223400` finished rc 0. Copied `build/Release/mtg` to immutable `build/scratch/flicker/perf16/mtg.c2`; launched corrected quick checks as exec session `34112` (`bash build/scratch/flicker/perf16/p2/run.sh`, one engine thread, census then mismatch). The census stderr confirms `[postcombat-audit] qualified=1`. Completion is pending. The fetch A/B PID `3187940` and fetch unit build PID `3228078` remain active. `flicker-situational` checkout finished cleanly and is ready for the provider change.
- Corrected perf16 c2 census completed: `[ko-winless] checks=12233 certified=10256`, `fsl_edge_no_reach=26535`, both free-turn reach audit UNSOUND counts 0. c2 mismatch verifier still running. Situational candidate committed as WIP `2323f9590` on `flicker-situational`: `FlickerProvider::EndStepBlinkOptions` preserves the normal tier filter, then ranks Thragtusk first, near-lock Slime, needed draw walls and clock-moving Channeler; prunes Slime outside a two-volley lock, walls when a land and affordable spell are in hand, and Channeler when Thragtusk is present or Bird does not move the visible clock. `MTG_FLICKER_SITUATIONAL_BLINK` is per-job and DEFAULT OFF pending A/B and d8 recovery. This candidate is not compiled or validated yet; review exact near-lock and wall definitions before landing. No other worktree owns these files.
- Fetch `mtg-test` build PID `3228078` was intentionally interrupted with SIGINT at `[35/417]` to free one build slot; existing compiled objects remain. It exited 130 and must resume after fetch A/B, preferably at 4 jobs. Launched situational Release build in `flicker-situational` as exec session `74749` with `MTG_BUILD_JOBS=1 ./build.sh`, completion waiter cell `186` verified running. Corrected perf16 verifier is still running as session `34112`, completion waiter cell `172` verified running. Active engine/build load remains fetch six threads + verifier one + situational build one.
- Corrected perf16 c2 census result: seed 2010 gi 8 d5 b20 win T7, digest `70921957d7749f34`, **616,865 units** (perf15 reference 706,724, ~12.7% cut). c2 verifier remains active at Flicker game index 3/6 around 01:29 UTC; no mismatch result yet. Fetch A/B 17/44 jobs, 940/2880 games complete around 01:26 UTC; `DONE` absent. The old U ranking looks slightly worse than G on the first completed seeds, so the corrected ranking needs its own pooled measurement.
- Corrected perf16 c2 quick verifier completed rc 0: Flicker 6 games and Prevent Damage 2 games at d3 b0, `[leaf-kill-only] verified=11551 MISMATCHES=0`, both `[ko-verify]` rows MISMATCHES=0, free-turn reach UNSOUND=0 and after-turn UNSOUND=0. Launched c2 scenarios `MTG_RSS_CAP_GB=4 bash build/scratch/flicker/perf16/scen.sh mtg.c2 1` as exec session `20733`, completion waiter cell `212` verified running. Next after scenario pass: perf16 A/B when fetch batch finishes.
- Corrected perf16 c2 scenarios completed rc 0: **843 passed, 0 failed, 0 error** (`build/scratch/flicker/perf16/scen_mtg.c2.log`). Targeted verifier and scenario gate both pass; perf16 A/B and d8 recovery still owed. Resumed fetch `mtg-test` build in `flicker-panh` with `MTG_BUILD_JOBS=1 ./build.sh release -- --target mtg-test`, exec session `18526`, completion waiter cell `237` verified running. Active load: fetch A/B six + situational build one + fetch unit build one.
- Owner status check ~01:49 UTC: owner active and standby `/root/flicker_standby_2` notified; fetch A/B PID `3187940` alive, 20/44 jobs complete; situational Release build session `74749` alive (completion waiter renewed as cell `246`); fetch unit build session `18526` alive (waiter cell `237`). The perf16 scenario session `20733` was reaped with rc 0. Next action remains to wait for the two builds and run the targeted tests, then pool the pending A/B measurements after fetch A/B finishes. No independent long batch was launched.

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

## USER questions at handoff (all answered 2026-12-21/22)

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
   Interim order: none (USER, item 4 below); build the situational prune.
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

3. **Fetch targets: prune, not just order -- ANSWERED (USER 2026-12-21).** Earlier, verbatim: "We should be pruning
   fetch targets not just ordering the,." Answer on width 1 vs 2, verbatim: "I wouldn't bother with 2. We should keep 1
   and prefer a shock rather than the triome if we are concerned about needing the mana. If we are drawing and don't
   need the mana to pay now we could even wait until after the draw to play the land so that we know what we need.
   (Noting here that we need to be careful to avoid this adding costs)"
   So: fetch width stays 1 (as built). When mana may be needed this turn, prefer an untapped shock over Spara's
   Headquarters (the tapped triome). New idea for Codex: when a draw is coming this turn (Channeler / wall ETB draw,
   cycling) and the land's mana is not needed to pay for it, the land drop / fetch can wait until after the draw, so
   the pick is made knowing the new card. Must not add search cost (no extra branching on land-drop timing): measure
   units with the gate before adopting, and bring the design to the USER if it cannot be made cost-neutral.

4. **Interim item 8 order -- ANSWERED (USER 2026-12-22), verbatim:** "My answer is that we shouldn't waste time on a
   stopgap solution. We should just spend our time building the situational order."
   So no interim `mv`: the committed order stays until the situational end-step blink prune (item 1) replaces it, and
   building that prune is the priority. No open USER questions remain at the handoff.

## Constraints carried

- CPU: 8 threads normal / 12 for landing (another container shares the 24-core box). Memory: every engine run carries
  `MTG_RSS_CAP_GB` (12 batch / 4 single); the box has ~47 GB shared with the other container.
- Subagent context handoff at ~250K tokens; subagents never push.
- Session close: `python3 scripts/check_references_safe.py`.
