# Duel colour NEED vs life DANGER: handoff (2026-12-22 10:16 UTC, Claude agent -> Codex session)

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/duel-lifedanger`, branch `wip/duel-lifedanger` (pushed to
origin; rebased onto `wip/duel-int` 44e12994f, which fixed a duplicate `b_flags` declaration in BatchRunner.cpp).
Design doc (the spec, the as-built record and the defaults table): `docs/design/duel-colour-need-life-danger.md`
(sections 2d and 7 were written by this agent). Never push the shared branches (`feature/control-mode`,
`phase-1-2-deck-analyzer`); only `wip/duel-lifedanger`. Commit with `git commit -- <paths>`, never `-a`.

## 1. Done (commits on wip/duel-lifedanger)

| Commit | What |
|---|---|
| 290a15f20 | everything below, WIP, default OFF: starting-life settings (goldfish `target_life`, duel `a_start_life`/`b_start_life`), `LifeDanger` curve + loader + defaults (`src/ai/duel/LifeDanger.{h,cpp}`), `ColourNeedRank`/`ColourNeedFetch` in the duel provider (`src/ai/duel/ColourNeed.{h,cpp}`, wired in `DuelBase.h`, lever `MTG_DUEL_COLOUR_NEED`), own-life DANGER term in the duel root ranking (`TurnSolver.cpp`, lever `MTG_DUEL_LIFE_LEAF`), the side-agnostic **`ColourNeedView` API (USER Q5)**, `scripts/duel_life_danger.py` (manifest / fit / abmanifest), unit tests `test/unit/test_duel_life_danger.cpp`, design doc section 7 |
| 9e82ef1f3 | a shock whose untapped mana casts nothing more now is valued in its TAPPED mode (USER 2b); NOW/NEXT castability leaders only when they add over the no-target baseline; tapped-vs-untapped dominance among value leaders |
| e0436c2c9 | dig-aware weight for unseen cards (`NeedHooks::ColourNeedExtraDraws`, Cyclone 3): Cyclone fetches black for an unseen Deluge when life is unimportant and no colour is short (USER 2026-12-22, second half of the Q13 FETCH ruling); doc section 2d |

**The Q5 API commit for the threat-order agent is 290a15f20** (`duelprov::ColourNeedView`, `LandHate::{Remove,Islandize}`,
documented in the design doc 7.4).

**NOT YET BUILT OR UNIT-TESTED.** Only `c++ -fsyntax-only` passed (every `src/ai/duel/*.cpp`, BatchRunner, GoldFishRunner,
DuelRunner, ColourNeed.cpp, CycloneDuel.cpp and the unit test). `TurnSolver.cpp` has NOT been syntax-checked. The unit
tests' expected outcomes are hypotheses written before any run; adjust them (or the code) once they run.

Also prepared (gitignored, not committed): `logs/duel/life-danger/ab_manifest.json` (800 jobs: 10 pairings x 2 seats x
10 deals x arms DEF / FD (`MTG_DUEL_FETCH_DEFER`) / NEED / NEEDL (NEED + `MTG_DUEL_LIFE_LEAF`), levers on both sides via
`flags` + `duel.b_flags`, `same_seed_inflight: 0`, seeds 9640001+/9650001+, gi 7800+). Regenerate it AFTER the curves
exist so `a_danger`/`b_danger` point at them: `python3 scripts/duel_life_danger.py abmanifest <out> --deals 10
[--with-five] --curves-dir logs/duel/life-danger/curves`. The final A/B is run by the DPE agent (`wip/duel-dpe`), not
by this work.

## 2. Running jobs (all detached; NONE are harness-tracked except as noted)

| PID | What | Output / marker | Next action when the marker appears |
|---|---|---|---|
| 1397123 | `scripts/box_lane.sh --slots 2 -- bash build/scratch/duel/life-danger/build1.sh` (lane build of the worktree, `./build.sh` Release). Still waiting for lane admission at 10:16 UTC (queued 04:19, ~6 h; the 4-slot lane is jammed by 2-slot jobs ahead) | `build/scratch/duel/life-danger/build1.log`, marker `build1.DONE` (`rc=N`), lane admission line in `lane1.log` | rc=0: run the unit tests in the lane (`bash scripts/box_lane.sh --slots 2 -- env -C <wt> build/Release/mtg-test -tc="*life*,*colour need*"`) and fix failures; rc!=0: read build1.log, fix, rebuild in the lane |
| 1404171 | `build/scratch/duel/life-danger/queue_ld.sh` (big-box chain stage, marker-only waits) | `queue.log`; waits for `build/scratch/duel/castorder/vtab/VTAB.DONE` or `vtab/VT.NOGO`, then for `life-danger/LD.GO` (or `LD.NOGO` = exit). Under BOTH locks (`build/scratch/claude_box.lock`, `build/scratch/control-mode/BOX.lock`): smoke (`env -C <wt> MTG_PGO=0 bash test/regression.sh --smoke` -> `smoke.out`, `smoke.DONE`), then the danger batch (`bin/mtg.ld --batch run/manifest.json --threads $(nproc)`, `MTG_PGO=0 MTG_RSS_CAP_GB=20 --resume` -> `run/{logs,trace,batch.out,batch.err}`, `run/batch.DONE`), then fit -> `<wt>/logs/duel/life-danger/{curves/,danger_summary.md}`, `LD.DONE` | It does nothing until YOU write `LD.GO` (see section 3, step 3). Do not edit the running script in place (write `.new` + `mv` only if it has not reached the edited part; safer: write `LD.NOGO`, wait for it to exit, launch a new script) |

Harness-tracked waiters (Claude `run_in_background`; they die with this Claude session and do NOT carry over to Codex):
`bddvyzpd6` (waits for `build1.DONE` or PID 1397123 exit). An earlier waiter `bkq5z24tt` expired at its 2 h cap. The
syntax-check task `bq8ibozt8` finished clean. The Codex session must arm its own waiter (PID-based `kill -0 1397123`
or the `build1.DONE` marker; never `pgrep -f`).

## 3. Remaining, in order

1. **Build + unit tests** (above). Fix compile errors (TurnSolver.cpp unchecked) and test expectations.
2. **Probe** (lane, 2 slots): `build/scratch/duel/life-danger/probe/probe.json` (4 duels: Stompy-Merfolk and
   MBurn-Cyclone, base and A at 8 life; 4 goldfish jobs x 10 games: Stompy and MBurn at L20 / L02). Run it with the built
   binary, `--threads 2`, scratch under `build/scratch/duel/life-danger/probe/`. Check that a08 games really start A at
   8 (log), that the goldfish `target_life` takes effect, and that `fit` parses the output. Project the full run from
   per-duel CPU (`a_cpu_ms`/`b_cpu_ms` in batch.err). Pre-probe estimate: ~800 CPU-s per duel, so `--deals 3` (420
   duels + goldfish) is ~4 h on 24 cores, `--deals 4` (560) ~5 h. Recommendation: `--deals 3`. Report the projection.
3. **Freeze and release the big job:** copy the validated binary to `build/scratch/duel/life-danger/bin/mtg.ld`
   (record `git -C <wt> rev-parse HEAD:src` beside it), write the full manifest
   `python3 scripts/duel_life_danger.py manifest build/scratch/duel/life-danger/run/manifest.json --deals 3`, check
   `free -g`, then `touch build/scratch/duel/life-danger/LD.GO`. The queue script runs smoke (the default-off
   byte-identity proof: compare against `wip/duel-int`'s own smoke result, since this branch's GT is wip/duel-int's) and
   the danger batch, then the fit. Check the batch heartbeat in the first 10 minutes.
4. **Curves:** read `logs/duel/life-danger/danger_summary.md` and the per-opponent `curves/<Deck>.lifedanger.json`.
   Do NOT commit them to `decks/` until the parent says so (they are presence-read beside the opponent's profile).
5. **The NEED/DANGER A/B:** regenerate the A/B manifest with the curves (section 1) and hand it to the DPE agent; do
   not run it here.
6. **Q13 FETCH refinement (routed to this work by the parent):**
   * "take black when life is unimportant": DONE in e0436c2c9 (NEED side, unit test "life unimportant and no colour
     short"); needs the build/tests to confirm.
   * "known Deluge in the top cards": the coordinator first routed this to a separate agent (`wip/duel-deluge2`, on
     `MTG_DUEL_DELUGE_FETCH`); the parent's handoff message lists it here. Check with the parent which branch owns it
     before building it twice. If here: in `CycloneDuel::FetchSearchCandidates` (src/ai/duel/CycloneDuel.cpp ~192), let
     a Toxic Deluge KNOWN in the top N cards of the library (`Library::KnownAt(i)`, never a hidden order) count like one
     in hand; in NEED, give a known-top Deluge weight 1 (as hand) instead of its draw probability.
7. Design doc: record the build/test outcome, the curves, and any changed defaults; keep the defaults table (doc 7.5)
   current. Open USER questions below.

## 4. USER rulings, VERBATIM

* **Q2** (duel-open-questions-2026-12-22.md, Answered): *"Q2. That option could be better than what we have, but it
  isn't necessarily correct. What about cards that aren't in hand yet? For example in Cyclone we might not have
  Unpredictable Cyclone in hand, but still want to ensure we get 2 Red for Cyclone so that when we successfully dig into
  it we are able to cast it. The opponent is also important for this decision. For example when playing AGAINST EE your
  life total only matters in the most extreme of cases. Taking 9 damage from lands shouldn't be an issue. On the other
  hand vs burn taking just 3 might be a problem for you. We could even have a number that we set for how dangerous
  taking damage is vs a particular deck that we generate from playing goldfish and/or 1v1 games at different life
  totals. Essentially the question is how much it speeds them up or makes it impractical to stabilize if you take
  damage. On the other side, the "need" side we should be a bit more aggressive about defining how helpful it is to have
  that extra colour. Once you can cast and activate everything in the deck more colours are probably only a nice to have
  and would only be worth it when life truly does not matter."*
* **2b:** *"A good chunk of the time getting shocks is about castability and that is usually the top priority, but we
  do need to move toward a goal of casting future spells and sometimes this means getting 1-3 shocks that we don't need
  immediately."*
* **2b follow-up:** *"Well for point 1, if it is that dangerous then the lookahead will see that casting the spell
  itself is dangerous and not do so. Also, we should typically take advantage of cases where we don't need the mana
  this turn to get Triomes and tapped shocks."* (So: no lethal exception; when the mana is not used this turn, Triomes
  and tapped shocks rank first whenever they cover at least as much of the plan; NEED only orders, the search decides.)
* **Q5:** *"Q5. That sounds good to me. Beyond that, you should aim to mess up their colours. Taking away a single
  source for example or removing an extra colour they need for a key spell. Colour needs is another thing that should
  be a defined rule visible to the opponent."*
* **Q13 / Deluge fetch (2026-12-22):** *"For Fetch I don't think that rule is quite enough. Having a known Deluge in
  the top few cards should be enough. Arguably we could be even more aggressive when life is unimportant and just get
  black when we aren't starved for other colours and can afford to do so."*
* Standing: goldfish doctrine is unchanged (USER). Every judgement-call weight is the USER's (doc 7.5 lists them).
  Prunes may remove lines only with data (A/B + DPE/d8 b0) AND the USER's agreement (CLAUDE.md, USER 2026-12-22).

## 5. Findings to report

* **Triomes (2b check):** Cyclone runs Xander's Lounge (Scalding Tarn reaches it); Five Colour runs Jetmir's Garden
  and Zagoth Triome; EE, Stompy, Merfolk, Midrange Burn run none. All Triomes carry basic subtypes in cards.json
  (fetchable by type). **Gap:** the existing ruled prune keeps the most-colours target on our turn when the opponent
  does not pressure life, i.e. the tapped Triome even for a line that needs the mana now (Cyclone, Five Colour). NEED
  fixes it when on.
* **Pain lands** (Waterlogged Grove, Fiery Islet) have no colourless option; mana payment already pays the least
  damage, so tapping one is the search's choice, priced by the life leaf. No provider site.

## 6. Open USER questions (agent defaults taken, work not blocked)

1. The NEED/DANGER constants in doc 7.5 (H = 4, 0.05 win prob per unit of demand, future-shock share 0.5, activation
   weight 0.5, Cyclone importance 4 for Unpredictable Cyclone, Cyclone dig 3, default danger curves, life-leaf threshold
   0.01, goldfish-only KAPPA 0.1). Defaults taken; numbers come with the A/B.
2. Danger-curve run size: `--deals 3` recommended (~4 h projected; confirm after the probe).
